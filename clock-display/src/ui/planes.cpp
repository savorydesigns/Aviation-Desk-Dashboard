#include "ui/planes.h"

#include <cmath>
#include <cstdint>

namespace ui::planes {

namespace {

constexpr float kDegToRad = 0.01745329252f;

// Rotate a body-frame point (bx = right wing, by = forward/nose) to screen
// coords for a heading given by its sin/cos. Heading 0 = nose up (north).
void bodyToScreen(int cx, int cy, float sin_h, float cos_h, float bx, float by,
                  int* sx, int* sy) {
  *sx = cx + static_cast<int>(lroundf(bx * cos_h + by * sin_h));
  *sy = cy + static_cast<int>(lroundf(bx * sin_h - by * cos_h));
}

// Fill a body-frame polygon by fanning triangles from the body origin (0,0),
// which must lie inside the shape. Concave notches (twin tails, the B-2
// sawtooth) render as long as the origin can "see" each edge.
void fillBodyPolygon(lgfx::LovyanGFX& gfx, int cx, int cy, float sin_h,
                     float cos_h, const float pts[][2], int n, uint16_t color) {
  int ox = 0, oy = 0;
  bodyToScreen(cx, cy, sin_h, cos_h, 0.0f, 0.0f, &ox, &oy);
  int px = 0, py = 0;
  bodyToScreen(cx, cy, sin_h, cos_h, pts[0][0], pts[0][1], &px, &py);
  for (int i = 1; i <= n; ++i) {
    const int idx = (i == n) ? 0 : i;
    int qx = 0, qy = 0;
    bodyToScreen(cx, cy, sin_h, cos_h, pts[idx][0], pts[idx][1], &qx, &qy);
    gfx.fillTriangle(ox, oy, px, py, qx, qy, color);
    px = qx;
    py = qy;
  }
}

}  // namespace

uint16_t scaleColor(uint16_t color, float brightness) {
  if (brightness <= 0.0f) return 0x0000;
  if (brightness >= 1.0f) return color;
  const auto r = static_cast<uint16_t>(((color >> 11) & 0x1Fu) * brightness);
  const auto g = static_cast<uint16_t>(((color >> 5) & 0x3Fu) * brightness);
  const auto b = static_cast<uint16_t>((color & 0x1Fu) * brightness);
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// F-22 (seconds, innermost) — pointed nose, swept diamond wings, twin canted
// tails (the rear V-notch). Ported from the radar's fighter symbol.
void drawF22(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg,
             uint16_t color) {
  const float r = heading_deg * kDegToRad;
  const float s = sinf(r);
  const float c = cosf(r);
  static const float kPts[][2] = {
      {0.0f, 14.0f},    // nose
      {2.0f, 7.0f},     // right forward fuselage
      {9.0f, -3.0f},    // right wingtip (swept back)
      {3.0f, -5.0f},    // right wing trailing edge
      {5.0f, -10.0f},   // right tail tip
      {0.0f, -7.5f},    // tail V-notch
      {-5.0f, -10.0f},  // left tail tip
      {-3.0f, -5.0f},   // left wing trailing edge
      {-9.0f, -3.0f},   // left wingtip
      {-2.0f, 7.0f},    // left forward fuselage
  };
  fillBodyPolygon(gfx, cx, cy, s, c, kPts, 10, color);
}

// B-1 Lancer (minutes, middle) — long blended fuselage, sharp nose, mid-mounted
// aft-swept wings, twin horizontal tailplanes. A touch larger than the F-22.
void drawB1(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg,
            uint16_t color) {
  const float r = heading_deg * kDegToRad;
  const float s = sinf(r);
  const float c = cosf(r);
  static const float kPts[][2] = {
      {0.0f, 13.0f},    // nose
      {2.0f, 6.5f},     // right forward chine
      {2.2f, 1.5f},     // right wing root LE
      {11.0f, -5.5f},   // right wingtip (swept back)
      {2.8f, -4.5f},    // right wing trailing edge
      {5.0f, -9.5f},    // right tailplane tip
      {0.0f, -8.0f},    // tail center notch
      {-5.0f, -9.5f},   // left tailplane tip
      {-2.8f, -4.5f},   // left wing trailing edge
      {-11.0f, -5.5f},  // left wingtip
      {-2.2f, 1.5f},    // left wing root LE
      {-2.0f, 6.5f},    // left forward chine
  };
  fillBodyPolygon(gfx, cx, cy, s, c, kPts, 12, color);
}

// B-2 Spirit (hours, outermost) — flying wing: a wide shallow chevron with a
// forward nose apex and the trademark double-W sawtooth trailing edge. Largest
// of the three, no fuselage or tail.
void drawB2(lgfx::LovyanGFX& gfx, int cx, int cy, float heading_deg,
            uint16_t color) {
  const float r = heading_deg * kDegToRad;
  const float s = sinf(r);
  const float c = cosf(r);
  static const float kPts[][2] = {
      {0.0f, 6.0f},     // nose apex
      {13.0f, -2.0f},   // right wingtip
      {9.0f, -5.0f},    // TE sawtooth aft (right outer)
      {6.0f, -2.5f},    // TE notch forward
      {3.0f, -6.0f},    // TE sawtooth aft (right inner)
      {0.0f, -2.0f},    // center beak (forward)
      {-3.0f, -6.0f},   // TE sawtooth aft (left inner)
      {-6.0f, -2.5f},   // TE notch forward
      {-9.0f, -5.0f},   // TE sawtooth aft (left outer)
      {-13.0f, -2.0f},  // left wingtip
  };
  fillBodyPolygon(gfx, cx, cy, s, c, kPts, 10, color);
}

}  // namespace ui::planes
