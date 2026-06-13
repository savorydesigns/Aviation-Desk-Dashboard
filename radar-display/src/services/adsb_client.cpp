#include "services/adsb_client.h"

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <ArduinoJson.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdlib>
#include <cstring>

#include "config.h"

namespace services::adsb {

namespace {

constexpr char kApiBase[] = "https://opendata.adsb.fi/api/v3/lat/";
constexpr float kKmPerNm = 1.852f;

Aircraft s_aircraft[kMaxAircraft];  // active set (read by the renderer)
size_t s_aircraft_count = 0;
Aircraft s_staging[kMaxAircraft];   // built by the fetcher before the swap
SemaphoreHandle_t s_mutex = nullptr;

void ensureMutex() {
  if (s_mutex == nullptr) {
    s_mutex = xSemaphoreCreateMutex();
  }
}

// Atomically swap the first n staged aircraft into the active set. The fetcher
// builds s_staging without holding the lock (the network/parse is slow); only
// this short copy is locked, so the renderer never blocks on the fetch.
void commitStaging(size_t n) {
  if (n > kMaxAircraft) {
    n = kMaxAircraft;
  }
  ensureMutex();
  if (s_mutex != nullptr) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
  }
  memcpy(s_aircraft, s_staging, n * sizeof(Aircraft));
  s_aircraft_count = n;
  if (s_mutex != nullptr) {
    xSemaphoreGive(s_mutex);
  }
}

float kmToNauticalMiles(float km) { return km / kKmPerNm; }

bool readJsonFloat(const JsonObject& obj, const char* key, float* out) {
  if (obj[key].is<float>() || obj[key].is<double>() || obj[key].is<int>()) {
    *out = obj[key].as<float>();
    return true;
  }
  return false;
}

float pickNoseHeading(const JsonObject& plane) {
  float v = 0.0f;
  if (readJsonFloat(plane, "true_heading", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "mag_heading", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "track", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "dir", &v)) {
    return v;
  }
  return 0.0f;
}

float pickTrackHeading(const JsonObject& plane) {
  float v = 0.0f;
  if (readJsonFloat(plane, "track", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "true_heading", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "mag_heading", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "dir", &v)) {
    return v;
  }
  return 0.0f;
}

float pickGroundSpeed(const JsonObject& plane) {
  float v = 0.0f;
  if (readJsonFloat(plane, "gs", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "tas", &v)) {
    return v;
  }
  if (readJsonFloat(plane, "ias", &v)) {
    return v;
  }
  return 0.0f;
}

bool isOnGround(const JsonObject& plane) {
  if (!plane["alt_baro"].is<const char*>()) {
    return false;
  }
  return strcmp(plane["alt_baro"].as<const char*>(), "ground") == 0;
}

void copyJsonStringTrimmed(const JsonObject& obj, const char* key, char* out,
                           size_t out_len) {
  out[0] = '\0';
  if (out_len == 0 || !obj[key].is<const char*>()) {
    return;
  }
  const char* s = obj[key].as<const char*>();
  size_t n = strnlen(s, out_len - 1);
  while (n > 0 && s[n - 1] == ' ') {
    --n;
  }
  memcpy(out, s, n);
  out[n] = '\0';
}

void formatAltitudeTag(const JsonObject& plane, char* out, size_t out_len) {
  out[0] = '\0';
  if (out_len == 0) {
    return;
  }

  if (plane["alt_baro"].is<const char*>()) {
    const char* s = plane["alt_baro"].as<const char*>();
    if (strcmp(s, "ground") == 0) {
      strncpy(out, "GND", out_len - 1);
      out[out_len - 1] = '\0';
      return;
    }
  }

  float alt = 0.0f;
  if (readJsonFloat(plane, "alt_baro", &alt) ||
      readJsonFloat(plane, "alt_geom", &alt)) {
    snprintf(out, out_len, "%d ft", static_cast<int>(lroundf(alt)));
  }
}

void fillTagFields(Aircraft* ac, const JsonObject& plane) {
  copyJsonStringTrimmed(plane, "flight", ac->callsign, sizeof(ac->callsign));
  if (ac->callsign[0] == '\0') {
    copyJsonStringTrimmed(plane, "hex", ac->callsign, sizeof(ac->callsign));
  }

  copyJsonStringTrimmed(plane, "t", ac->type, sizeof(ac->type));
  formatAltitudeTag(plane, ac->alt, sizeof(ac->alt));
}

}  // namespace

size_t aircraftCount() { return s_aircraft_count; }

const Aircraft* aircraftList() { return s_aircraft; }

size_t copyAircraft(Aircraft* dst, size_t max_n) {
  ensureMutex();
  if (s_mutex != nullptr) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
  }
  size_t n = s_aircraft_count;
  if (n > max_n) {
    n = max_n;
  }
  memcpy(dst, s_aircraft, n * sizeof(Aircraft));
  if (s_mutex != nullptr) {
    xSemaphoreGive(s_mutex);
  }
  return n;
}

bool fetchUpdate(double center_lat, double center_lon, float fetch_radius_km) {
  const float dist_nm = kmToNauticalMiles(fetch_radius_km);

  String url = kApiBase;
  url += String(center_lat, 6);
  url += "/lon/";
  url += String(center_lon, 6);
  url += "/dist/";
  url += String(dist_nm, 1);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  if (!http.begin(client, url)) {
    Serial.println("adsb: http.begin failed");
    return false;
  }

  http.setTimeout(10000);
  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("adsb: HTTP %d\n", code);
    http.end();
    return false;
  }

  // Stream-parse with a field filter: never buffers the whole response and only
  // allocates the handful of fields we use. Essential on the C3's limited heap —
  // buffering the full payload + parse tree otherwise exhausts RAM (NoMemory).
  JsonDocument filter;
  filter["ac"][0]["lat"] = true;
  filter["ac"][0]["lon"] = true;
  filter["ac"][0]["true_heading"] = true;
  filter["ac"][0]["mag_heading"] = true;
  filter["ac"][0]["track"] = true;
  filter["ac"][0]["dir"] = true;
  filter["ac"][0]["gs"] = true;
  filter["ac"][0]["tas"] = true;
  filter["ac"][0]["ias"] = true;
  filter["ac"][0]["alt_baro"] = true;
  filter["ac"][0]["alt_geom"] = true;
  filter["ac"][0]["flight"] = true;
  filter["ac"][0]["hex"] = true;
  filter["ac"][0]["t"] = true;

  JsonDocument doc;
  const DeserializationError err = deserializeJson(
      doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (err) {
    Serial.printf("adsb: JSON parse error: %s\n", err.c_str());
    return false;
  }

  JsonArray ac = doc["ac"].as<JsonArray>();
  if (ac.isNull()) {
    commitStaging(0);
    return true;
  }

  size_t n = 0;
  for (JsonObject plane : ac) {
    if (n >= kMaxAircraft) {
      break;
    }
    if (!plane["lat"].is<float>() || !plane["lon"].is<float>()) {
      continue;
    }
    if (isOnGround(plane) && !config::kAdsbShowGroundAircraft) {
      continue;
    }

    s_staging[n].lat = plane["lat"].as<float>();
    s_staging[n].lon = plane["lon"].as<float>();
    s_staging[n].nose_deg = pickNoseHeading(plane);
    s_staging[n].track_deg = pickTrackHeading(plane);
    s_staging[n].gs_knots = pickGroundSpeed(plane);
    fillTagFields(&s_staging[n], plane);
    ++n;
  }

  commitStaging(n);
  Serial.printf("adsb: %u aircraft\n", static_cast<unsigned>(n));
  return true;
}

namespace {

// Split s in place on sep; store field pointers in out (up to max_out). Empty
// fields are preserved. Returns the number of fields found.
int splitInPlace(char* s, char sep, char** out, int max_out) {
  if (max_out <= 0) {
    return 0;
  }
  int n = 0;
  out[n++] = s;
  for (char* p = s; *p != '\0' && n < max_out; ++p) {
    if (*p == sep) {
      *p = '\0';
      out[n++] = p + 1;
    }
  }
  return n;
}

}  // namespace

void ingestSerialFrame(char* line) {
  char* records[kMaxAircraft];
  const int rec_count = splitInPlace(line, ';', records, kMaxAircraft);

  size_t n = 0;
  for (int i = 0; i < rec_count && n < kMaxAircraft; ++i) {
    if (records[i][0] == '\0') {
      continue;
    }
    char* f[7] = {nullptr};
    const int fc = splitInPlace(records[i], ',', f, 7);
    if (fc < 2 || f[0][0] == '\0' || f[1][0] == '\0') {
      continue;
    }

    Aircraft& a = s_staging[n];
    a.lat = static_cast<float>(atof(f[0]));
    a.lon = static_cast<float>(atof(f[1]));
    a.nose_deg = (fc > 2) ? static_cast<float>(atof(f[2])) : 0.0f;
    a.track_deg = (fc > 3) ? static_cast<float>(atof(f[3])) : 0.0f;
    a.gs_knots = (fc > 4) ? static_cast<float>(atof(f[4])) : 0.0f;
    a.callsign[0] = '\0';
    a.type[0] = '\0';
    if (fc > 5) {
      strncpy(a.type, f[5], sizeof(a.type) - 1);
      a.type[sizeof(a.type) - 1] = '\0';
    }
    a.alt[0] = '\0';
    if (fc > 6) {
      strncpy(a.alt, f[6], sizeof(a.alt) - 1);
      a.alt[sizeof(a.alt) - 1] = '\0';
    }
    ++n;
  }

  commitStaging(n);
}

}  // namespace services::adsb
