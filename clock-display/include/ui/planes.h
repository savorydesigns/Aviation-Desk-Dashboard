#pragma once

#include <cstdint>

#include <LovyanGFX.hpp>

namespace ui::planes {

/** Scale an RGB565 color toward black by a [0..1] brightness factor. */
uint16_t scaleColor(uint16_t color, float brightness);

// Each silhouette is drawn centered at (cx,cy) with its nose pointing along
// heading_deg (0 = up/north, clockwise positive), filled in `color`.
// Inner→outer the dial uses F-22 (seconds), B-1 (minutes), B-2 (hours).
void drawF22(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg, uint16_t color);
void drawB1(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg, uint16_t color);
void drawB2(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg, uint16_t color);

}  // namespace ui::planes
