#include "services/weather_client.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <ArduinoJson.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"

namespace services::weather {

namespace {

WeatherData s_data;                  // active reading (read by the renderer)
SemaphoreHandle_t s_mutex = nullptr;
bool s_has_data = false;

void ensureMutex() {
  if (s_mutex == nullptr) {
    s_mutex = xSemaphoreCreateMutex();
  }
}

// Atomically publish a freshly-parsed reading. Only this short copy is locked;
// the slow network/parse work happens outside the lock so the renderer never
// blocks on the fetch.
void publish(const WeatherData& fresh) {
  ensureMutex();
  if (s_mutex != nullptr) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
  }
  s_data = fresh;
  s_has_data = true;
  if (s_mutex != nullptr) {
    xSemaphoreGive(s_mutex);
  }
}

// Open-Meteo daily fields arrive as one-element arrays (forecast_days=1).
// Accept either an array or a bare scalar defensively.
bool readDailyFirst(JsonVariantConst v, float* out) {
  if (v.is<JsonArrayConst>()) {
    JsonArrayConst a = v.as<JsonArrayConst>();
    if (a.size() == 0) {
      return false;
    }
    *out = a[0].as<float>();
    return true;
  }
  if (v.is<float>() || v.is<int>()) {
    *out = v.as<float>();
    return true;
  }
  return false;
}

}  // namespace

bool copySnapshot(WeatherData* out) {
  if (out == nullptr) {
    return false;
  }
  ensureMutex();
  if (s_mutex != nullptr) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
  }
  *out = s_data;
  const bool ok = s_has_data;
  if (s_mutex != nullptr) {
    xSemaphoreGive(s_mutex);
  }
  return ok;
}

bool hasData() { return s_has_data; }

bool fetchUpdate() {
  // One request returns current temp/humidity/code AND today's max/min.
  String url = "https://api.open-meteo.com/v1/forecast?latitude=";
  url += String(config::kLatitude, 4);
  url += "&longitude=";
  url += String(config::kLongitude, 4);
  url += "&current=temperature_2m,relative_humidity_2m,weather_code";
  url += "&daily=temperature_2m_max,temperature_2m_min";
  url += "&temperature_unit=fahrenheit&timezone=";
  url += config::kTimezone;
  url += "&forecast_days=1";

  WiFiClientSecure client;
  client.setInsecure();  // skip the cert bundle — saves heap on the C3

  HTTPClient http;
  if (!http.begin(client, url)) {
    Serial.println("weather: http.begin failed");
    return false;
  }

  http.setTimeout(config::kWeatherHttpTimeoutMs);
  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("weather: HTTP %d\n", code);
    http.end();
    return false;
  }

  // Open-Meteo replies with Transfer-Encoding: chunked, so we let HTTPClient
  // de-chunk the body via getString() rather than feeding the raw stream (whose
  // leading chunk-size hex would derail the JSON parser). The current+daily
  // payload is tiny and bounded (~half a KB), so this is cheap on heap.
  const String body = http.getString();
  http.end();
  if (body.isEmpty()) {
    Serial.println("weather: empty body");
    return false;
  }

  // Parse with a field filter so the document only holds the fields we use.
  JsonDocument filter;
  filter["current"]["temperature_2m"] = true;
  filter["current"]["relative_humidity_2m"] = true;
  filter["current"]["weather_code"] = true;
  filter["daily"]["temperature_2m_max"] = true;
  filter["daily"]["temperature_2m_min"] = true;

  JsonDocument doc;
  const DeserializationError err =
      deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) {
    Serial.printf("weather: JSON parse error: %s\n", err.c_str());
    return false;
  }

  JsonObjectConst cur = doc["current"].as<JsonObjectConst>();
  JsonObjectConst daily = doc["daily"].as<JsonObjectConst>();
  if (cur.isNull() || daily.isNull()) {
    Serial.println("weather: missing current/daily object");
    return false;
  }

  WeatherData fresh;
  fresh.temp_f = cur["temperature_2m"].as<float>();
  fresh.humidity = cur["relative_humidity_2m"].as<int>();
  fresh.weather_code = cur["weather_code"].as<int>();
  if (!readDailyFirst(daily["temperature_2m_max"], &fresh.high_f) ||
      !readDailyFirst(daily["temperature_2m_min"], &fresh.low_f)) {
    Serial.println("weather: missing daily max/min");
    return false;
  }
  fresh.valid = true;

  publish(fresh);
  Serial.printf("weather: %.0f°F  RH %d%%  hi %.0f  lo %.0f  code %d\n",
                fresh.temp_f, fresh.humidity, fresh.high_f, fresh.low_f,
                fresh.weather_code);
  return true;
}

}  // namespace services::weather
