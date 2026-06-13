#pragma once

#include <cstddef>

namespace services::adsb {

struct Aircraft {
  float lat;
  float lon;
  float nose_deg;
  float track_deg;
  float gs_knots;
  char callsign[9];
  char type[5];
  char alt[12];
};

constexpr size_t kMaxAircraft = 64;

size_t aircraftCount();
const Aircraft* aircraftList();

/** Thread-safe snapshot of the current aircraft into dst (up to max_n). Returns
 *  the count copied. Use this from the renderer when fetchUpdate runs on another
 *  task, so reads never see a half-written list. */
size_t copyAircraft(Aircraft* dst, size_t max_n);

/** Fetch aircraft within fetch_radius_km of center_lat/lon from adsb.fi. */
bool fetchUpdate(double center_lat, double center_lon, float fetch_radius_km);

/** Replace the aircraft list from one CSV frame received over the USB serial
 *  bridge (mutated in place). Records separated by ';', fields by ',':
 *  lat,lon,nose_deg,track_deg,gs_knots,type,alt */
void ingestSerialFrame(char* line);

}  // namespace services::adsb
