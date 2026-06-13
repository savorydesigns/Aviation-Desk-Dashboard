#pragma once

#include <cstddef>
#include <cstdint>

namespace ui::radar {

/**
 * Range presets. The labeled number shown on screen is the radar's outer-ring
 * radius in miles: 5, 10, 25 mi. Aircraft inside the outer ring draw as icons;
 * aircraft out to +5 mi beyond it (see fetchRadiusKm) appear as rim dots.
 * Values are stored in km internally; both fields equal the labeled range so the
 * outer ring and the scale label match.
 */
struct RangePreset {
  /** On-screen label distance (= outer-ring distance), stored in km. */
  float ring3_km;
  float outer_km;
};

constexpr float kMiToKm = 1.609344f;

constexpr RangePreset kRangePresets[] = {
    {5.0f * kMiToKm, 5.0f * kMiToKm},
    {10.0f * kMiToKm, 10.0f * kMiToKm},
    {25.0f * kMiToKm, 25.0f * kMiToKm},
};

constexpr size_t kRangePresetCount =
    sizeof(kRangePresets) / sizeof(kRangePresets[0]);

/** Load saved range and distance units from flash. Call once after boot. */
void rangeInit();
/** Cycle preset and save to flash. */
void rangeNext();
const RangePreset& rangeCurrent();
uint8_t rangeIndex();
/** ADSB fetch radius (km): scaled to screen edge so beyond-ring dots have data. */
float fetchRadiusKm();

bool useMiles();
bool showRunways();
/** WiFi portal checkbox: "T" = miles, otherwise km. */
void saveMilesFromPortal(const char* checkbox_value);
void saveRunwaysFromPortal(const char* checkbox_value);
void formatRing3Label(char* buf, size_t len, float ring3_km, bool use_miles);
void formatCurrentRing3Label(char* buf, size_t len);
/** Reset distance units to km (e.g. with WiFi credential wipe). */
void unitsReset();

}  // namespace ui::radar
