#pragma once

#include <cstdint>

namespace services::weather {

/** Snapshot of the latest weather reading. Copied under a mutex so the renderer
 *  never sees a half-written struct while the fetch task is writing one. */
struct WeatherData {
  float temp_f = 0.0f;       // current temperature, °F
  int humidity = 0;          // relative humidity, %
  float high_f = 0.0f;       // today's max, °F
  float low_f = 0.0f;        // today's min, °F
  int weather_code = 0;      // WMO weather interpretation code
  bool valid = false;        // true once a successful fetch has landed
};

/** Fetch current + daily weather for config::kLatitude/kLongitude from
 *  Open-Meteo (HTTPS, no API key). Stream-parses with a field filter and
 *  atomically publishes the result. Returns true on a successful update. */
bool fetchUpdate();

/** Thread-safe copy of the latest reading. Returns true if it holds real data
 *  (valid). Safe to call from the render loop while fetchUpdate runs elsewhere. */
bool copySnapshot(WeatherData* out);

/** True once at least one successful fetch has completed. */
bool hasData();

}  // namespace services::weather
