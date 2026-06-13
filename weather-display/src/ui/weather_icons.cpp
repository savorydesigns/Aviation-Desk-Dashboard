#include "ui/weather_icons.h"

#include <cmath>

namespace ui::weather {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;

// Standard-math point: 0° = East, 90° = up (screen y grows downward, so we
// subtract the sine).
void polar(float cx, float cy, float r, float deg, float* x, float* y) {
  *x = cx + r * cosf(deg * kDeg);
  *y = cy - r * sinf(deg * kDeg);
}

// Stroke an arc as a short chain of wide-line segments — full control over the
// sweep, used for every mouth and eyelid so expressions read cleanly.
void strokeArc(lgfx::LGFXBase& g, float cx, float cy, float r, float a0,
               float a1, float w, uint16_t color) {
  const float span = fabsf(a1 - a0);
  int seg = static_cast<int>(span / 11.0f) + 2;
  float px = 0, py = 0;
  for (int i = 0; i <= seg; ++i) {
    const float a = a0 + (a1 - a0) * i / seg;
    float x, y;
    polar(cx, cy, r, a, &x, &y);
    if (i > 0) {
      g.drawWideLine(px, py, x, y, w, color);
    }
    px = x;
    py = y;
  }
}

// --- Cloud silhouette (outline via fill-then-erase) -------------------------
// Fill the cloud blob shrunk by `inset` px in `color`. Drawing it once solid in
// the line color, then again shrunk in the background color, leaves a clean
// constant-width outline with a black interior to host the face.
void fillCloudShape(lgfx::LGFXBase& g, float cx, float cy, float hw,
                    float inset, uint16_t color) {
  const float lr = 0.46f * hw - inset;  // left puff
  const float mr = 0.64f * hw - inset;  // middle (tallest) puff
  const float rr = 0.50f * hw - inset;  // right puff
  g.fillCircle(cx - 0.55f * hw, cy + 0.10f * hw, lr, color);
  g.fillCircle(cx - 0.02f * hw, cy - 0.18f * hw, mr, color);
  g.fillCircle(cx + 0.55f * hw, cy + 0.04f * hw, rr, color);
  // Flat base: from the puff centers down to the cloud bottom.
  const float left = cx - 1.00f * hw + inset;
  const float right = cx + 1.00f * hw - inset;
  const float top = cy + 0.04f * hw;
  const float bot = cy + 0.40f * hw - inset;
  g.fillRect(left, top, right - left, bot - top, color);
}

void drawCloud(lgfx::LGFXBase& g, float cx, float cy, float hw, float w,
               uint16_t line, uint16_t bg) {
  fillCloudShape(g, cx, cy, hw, 0.0f, line);
  fillCloudShape(g, cx, cy, hw, w, bg);
}

// --- Faces ------------------------------------------------------------------
// All face features are sized by `s` (≈ half the face width) and centered on
// (fx, fy). Personality lives in eyes + mouth.

void roundEyes(lgfx::LGFXBase& g, float fx, float fy, float s, uint16_t c) {
  const float r = 0.12f * s;
  g.fillCircle(fx - 0.42f * s, fy - 0.10f * s, r, c);
  g.fillCircle(fx + 0.42f * s, fy - 0.10f * s, r, c);
}

void wideEyes(lgfx::LGFXBase& g, float fx, float fy, float s, uint16_t c,
              uint16_t bg) {
  const float r = 0.16f * s;
  g.fillCircle(fx - 0.42f * s, fy - 0.10f * s, r, c);
  g.fillCircle(fx + 0.42f * s, fy - 0.10f * s, r, c);
  g.fillCircle(fx - 0.42f * s, fy - 0.10f * s, r * 0.45f, bg);
  g.fillCircle(fx + 0.42f * s, fy - 0.10f * s, r * 0.45f, bg);
}

// Half-closed sleepy lids: a flat line with a tiny downward droop.
void sleepyEyes(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
                uint16_t c) {
  const float ey = fy - 0.10f * s;
  strokeArc(g, fx - 0.42f * s, ey + 0.10f * s, 0.18f * s, 200, 340, w, c);
  strokeArc(g, fx + 0.42f * s, ey + 0.10f * s, 0.18f * s, 200, 340, w, c);
}

// Angled brows slanting down toward the nose — the universal "angry".
void angryBrows(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
                uint16_t c) {
  const float ey = fy - 0.30f * s;
  g.drawWideLine(fx - 0.58f * s, ey, fx - 0.20f * s, ey + 0.22f * s, w, c);
  g.drawWideLine(fx + 0.58f * s, ey, fx + 0.20f * s, ey + 0.22f * s, w, c);
}

void smile(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
           uint16_t c) {
  strokeArc(g, fx, fy + 0.18f * s, 0.42f * s, 210, 330, w, c);
}

void bigGrin(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
             uint16_t c) {
  strokeArc(g, fx, fy + 0.14f * s, 0.52f * s, 200, 340, w, c);
}

void frown(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
           uint16_t c) {
  strokeArc(g, fx, fy + 0.46f * s, 0.40f * s, 35, 145, w, c);
}

void flatMouth(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
               uint16_t c) {
  g.drawWideLine(fx - 0.30f * s, fy + 0.28f * s, fx + 0.30f * s,
                 fy + 0.28f * s, w, c);
}

void openMouth(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
               uint16_t c) {
  g.drawCircle(fx, fy + 0.26f * s, 0.16f * s, c);
}

// Cool shades: two filled lenses joined by a bridge, with little temple arms.
void sunglasses(lgfx::LGFXBase& g, float fx, float fy, float s, float w,
                uint16_t line, uint16_t accent) {
  const float ey = fy - 0.08f * s;
  const float lw = 0.34f * s, lh = 0.26f * s;
  const float lx = 0.40f * s;
  // Lens fills (dim green) with a bright outline.
  g.fillEllipse(fx - lx, ey, lw, lh, accent);
  g.fillEllipse(fx + lx, ey, lw, lh, accent);
  g.drawEllipse(fx - lx, ey, lw, lh, line);
  g.drawEllipse(fx + lx, ey, lw, lh, line);
  // Bridge over the nose + temple arms toward the ears.
  g.drawWideLine(fx - lx + lw, ey, fx + lx - lw, ey, w, line);
  g.drawWideLine(fx - lx - lw, ey, fx - 0.95f * s, ey - 0.06f * s, w, line);
  g.drawWideLine(fx + lx + lw, ey, fx + 0.95f * s, ey - 0.06f * s, w, line);
}

// --- Sun --------------------------------------------------------------------
// Rays slowly rotate and shimmer (length breathes) for a lively but calm sun.
void drawRays(lgfx::LGFXBase& g, float cx, float cy, float discR, float t,
              int n, float w, uint16_t c) {
  const float rot = t * 7.0f;  // slow rotation, deg/s
  const float gap = 0.18f * discR;
  for (int i = 0; i < n; ++i) {
    const float a = i * (360.0f / n) + rot;
    const float shimmer = 1.0f + 0.18f * sinf(t * 3.0f + i * 1.3f);
    const float r0 = discR + gap;
    const float r1 = r0 + 0.42f * discR * shimmer;
    float x0, y0, x1, y1;
    polar(cx, cy, r0, a, &x0, &y0);
    polar(cx, cy, r1, a, &x1, &y1);
    g.drawWideLine(x0, y0, x1, y1, w, c);
  }
}

void drawSunDisc(lgfx::LGFXBase& g, float cx, float cy, float discR, float w,
                 uint16_t c) {
  g.fillCircle(cx, cy, discR, c);
}

// --- Precipitation ----------------------------------------------------------
void drawRain(lgfx::LGFXBase& g, float cx, float topY, float hw, float t,
              int drops, float speed, float w, uint16_t c) {
  const float band = 0.95f * hw;        // vertical fall distance
  const float len = 0.20f * hw;         // streak length
  for (int i = 0; i < drops; ++i) {
    const float frac = (i + 0.5f) / drops;
    const float x = cx + (frac - 0.5f) * 1.7f * hw;
    const float phase = i * 0.37f;
    float yoff = fmodf(t * speed + phase, 1.0f) * band;
    const float y0 = topY + yoff;
    g.drawWideLine(x, y0, x - 0.10f * hw, y0 + len, w, c);
  }
}

void drawSnow(lgfx::LGFXBase& g, float cx, float topY, float hw, float t,
              int flakes, uint16_t c) {
  const float band = 0.95f * hw;
  const float fr = 0.07f * hw;  // flake arm length
  for (int i = 0; i < flakes; ++i) {
    const float frac = (i + 0.5f) / flakes;
    const float phase = i * 0.53f;
    const float baseX = cx + (frac - 0.5f) * 1.7f * hw;
    const float x = baseX + 0.18f * hw * sinf(t * 1.6f + phase);
    const float y = topY + fmodf(t * 0.35f + phase, 1.0f) * band;
    g.drawFastHLine(x - fr, y, 2 * fr, c);
    g.drawFastVLine(x, y - fr, 2 * fr, c);
    g.drawLine(x - fr * 0.7f, y - fr * 0.7f, x + fr * 0.7f, y + fr * 0.7f, c);
    g.drawLine(x - fr * 0.7f, y + fr * 0.7f, x + fr * 0.7f, y - fr * 0.7f, c);
  }
}

// Lightning bolt that periodically flashes brighter.
void drawBolt(lgfx::LGFXBase& g, float cx, float topY, float hw, float t,
              uint16_t dim, uint16_t bright) {
  const float flash = fmodf(t, 2.4f);
  const bool lit = flash < 0.18f || (flash > 0.30f && flash < 0.42f);
  const uint16_t c = lit ? bright : dim;
  const float s = 0.5f * hw;
  // Zig-zag bolt as a filled quad chain.
  float x = cx, y = topY;
  g.fillTriangle(x - 0.2f * s, y, x + 0.5f * s, y, x - 0.1f * s, y + 0.9f * s, c);
  g.fillTriangle(x + 0.5f * s, y, x - 0.1f * s, y + 0.9f * s,
                 x + 0.35f * s, y + 0.75f * s, c);
  g.fillTriangle(x + 0.35f * s, y + 0.6f * s, x - 0.45f * s, y + 1.7f * s,
                 x + 0.1f * s, y + 0.8f * s, c);
}

// Drifting horizontal fog streaks.
void drawFogLines(lgfx::LGFXBase& g, float cx, float cy, float hw, float t,
                  float w, uint16_t c) {
  for (int i = 0; i < 3; ++i) {
    const float y = cy + (0.30f + i * 0.32f) * hw;
    const float drift = 0.22f * hw * sinf(t * 1.1f + i * 1.7f);
    const float half = (0.85f - i * 0.12f) * hw;
    g.drawWideLine(cx - half + drift, y, cx + half + drift, y, w, c);
  }
}

}  // namespace

IconKind iconForCode(int code) {
  switch (code) {
    case 0:
      return IconKind::Clear;
    case 1:
    case 2:
      return IconKind::PartlyCloudy;
    case 3:
      return IconKind::Cloudy;
    case 45:
    case 48:
      return IconKind::Fog;
    case 51:
    case 53:
    case 55:
    case 56:
    case 57:
      return IconKind::Drizzle;
    case 61:
    case 63:
    case 65:
    case 66:
    case 67:
    case 80:
    case 81:
    case 82:
      return IconKind::Rain;
    case 71:
    case 73:
    case 75:
    case 77:
    case 85:
    case 86:
      return IconKind::Snow;
    case 95:
    case 96:
    case 99:
      return IconKind::Thunder;
    default:
      return IconKind::Cloudy;
  }
}

void drawIcon(lgfx::LGFXBase& g, IconKind kind, int cx, int cy, int r, float t,
              uint16_t line, uint16_t accent, uint16_t bg) {
  const float R = static_cast<float>(r);
  const float w = fmaxf(2.0f, 0.07f * R);  // stroke width scales with size

  switch (kind) {
    case IconKind::Clear: {
      const float discR = 0.52f * R;
      drawRays(g, cx, cy, discR, t, 12, w, line);
      drawSunDisc(g, cx, cy, discR, w, line);
      // Black interior so the shades + grin read on the disc.
      g.fillCircle(cx, cy, discR - w, bg);
      sunglasses(g, cx, cy, discR, w, line, accent);
      bigGrin(g, cx, cy, discR, w, line);
      break;
    }
    case IconKind::PartlyCloudy: {
      // Cool little sun peeking from upper-left, content cloud in front.
      const float sunR = 0.34f * R;
      const float sx = cx - 0.42f * R, sy = cy - 0.42f * R;
      drawRays(g, sx, sy, sunR, t, 9, w * 0.85f, line);
      drawSunDisc(g, sx, sy, sunR, w, line);
      g.fillCircle(sx, sy, sunR - w, bg);
      smile(g, sx, sy + 0.05f * sunR, sunR, w * 0.85f, line);
      const float chw = 0.78f * R;
      const float ccx = cx + 0.18f * R, ccy = cy + 0.28f * R;
      drawCloud(g, ccx, ccy, chw, w, line, bg);
      roundEyes(g, ccx, ccy + 0.02f * chw, 0.7f * chw, line);
      smile(g, ccx, ccy + 0.02f * chw, 0.7f * chw, w, line);
      break;
    }
    case IconKind::Cloudy: {
      const float chw = 0.92f * R;
      drawCloud(g, cx, cy, chw, w, line, bg);
      const float s = 0.75f * chw;
      roundEyes(g, cx, cy, s, line);
      flatMouth(g, cx, cy, s, w, line);  // "meh"
      break;
    }
    case IconKind::Fog: {
      const float chw = 0.80f * R;
      const float ccy = cy - 0.30f * R;
      drawCloud(g, cx, ccy, chw, w, line, bg);
      const float s = 0.75f * chw;
      sleepyEyes(g, cx, ccy, s, w, line);
      flatMouth(g, cx, ccy, s, w, line);
      drawFogLines(g, cx, ccy, chw, t, w, accent);
      break;
    }
    case IconKind::Drizzle: {
      const float chw = 0.82f * R;
      const float ccy = cy - 0.34f * R;
      drawCloud(g, cx, ccy, chw, w, line, bg);
      const float s = 0.75f * chw;
      roundEyes(g, cx, ccy, s, line);
      frown(g, cx, ccy, s, w, line);
      drawRain(g, cx, ccy + 0.55f * chw, chw, t, 4, 0.6f, w * 0.9f, accent);
      break;
    }
    case IconKind::Rain: {
      const float chw = 0.82f * R;
      const float ccy = cy - 0.34f * R;
      drawCloud(g, cx, ccy, chw, w, line, bg);
      const float s = 0.75f * chw;
      // Droopy sad eyes (upper lids) + frown.
      strokeArc(g, cx - 0.42f * s, ccy - 0.10f * s, 0.16f * s, 200, 340, w, line);
      strokeArc(g, cx + 0.42f * s, ccy - 0.10f * s, 0.16f * s, 200, 340, w, line);
      roundEyes(g, cx, ccy + 0.04f * s, s, line);
      frown(g, cx, ccy, s, w, line);
      drawRain(g, cx, ccy + 0.55f * chw, chw, t, 7, 1.1f, w, accent);
      break;
    }
    case IconKind::Snow: {
      const float chw = 0.80f * R;
      // Shiver: tiny horizontal jitter of the whole character.
      const float jit = 0.05f * R * sinf(t * 22.0f);
      const float ccx = cx + jit;
      const float ccy = cy - 0.34f * R;
      drawCloud(g, ccx, ccy, chw, w, line, bg);
      const float s = 0.75f * chw;
      wideEyes(g, ccx, ccy, s, line, bg);
      openMouth(g, ccx, ccy, s, w, line);  // "brrr"
      drawSnow(g, cx, ccy + 0.55f * chw, chw, t, 6, line);
      break;
    }
    case IconKind::Thunder: {
      const float chw = 0.84f * R;
      const float ccy = cy - 0.40f * R;
      drawCloud(g, cx, ccy, chw, w, line, bg);
      const float s = 0.75f * chw;
      roundEyes(g, cx, ccy, s, line);
      angryBrows(g, cx, ccy, s, w, line);
      frown(g, cx, ccy, s, w, line);
      drawBolt(g, cx, ccy + 0.55f * chw, chw, t, accent, line);
      break;
    }
  }
}

}  // namespace ui::weather
