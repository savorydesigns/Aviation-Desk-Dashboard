#pragma once

#include <cstdint>

#include <LovyanGFX.hpp>

namespace ui::weather {

/** The distinct weather characters, each with its own personality. */
enum class IconKind {
  Clear,         // sun in shades, big grin
  PartlyCloudy,  // cool sun peeking past a content cloud
  Cloudy,        // overcast cloud, "meh"
  Fog,           // sleepy cloud, drifting fog lines
  Drizzle,       // mildly sad cloud, light sprinkle
  Rain,          // sad cloud, steady downpour
  Snow,          // chilly shivering cloud, drifting flakes
  Thunder,       // angry cloud, flashing bolt
};

/** Map a WMO weather interpretation code to an icon character. */
IconKind iconForCode(int wmo_code);

/** Draw the animated weather character into sprite g, centered at (cx, cy),
 *  sized to roughly fit a box of half-extent r. `t` is an animation clock in
 *  seconds (e.g. millis()/1000.0). Colors are the resolved panel palette. */
void drawIcon(lgfx::LGFXBase& g, IconKind kind, int cx, int cy, int r, float t,
              uint16_t line, uint16_t accent, uint16_t bg);

}  // namespace ui::weather
