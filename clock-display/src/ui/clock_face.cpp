#include "ui/clock_face.h"

#include <sys/time.h>
#include <time.h>

#include <cmath>
#include <cstdio>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"
#include "ui/clock_theme.h"
#include "ui/planes.h"

namespace ui {

namespace clock {

// Runtime palette (color565 depends on the panel) — declared in clock_theme.h.
uint16_t kColorBackground = 0x0000;
uint16_t kColorRing = 0x0320;
uint16_t kColorMinorTick = 0x0320;
uint16_t kColorMajorTick = 0x0640;
uint16_t kColorNumeral = 0x0640;
uint16_t kColorHub = 0x07E0;
uint16_t kColorPlane = 0x07E0;

void initPalette() {
  kColorBackground = tft.color565(kBgR, kBgG, kBgB);
  kColorRing = tft.color565(kRingR, kRingG, kRingB);
  kColorMinorTick = tft.color565(kMinorTickR, kMinorTickG, kMinorTickB);
  kColorMajorTick = tft.color565(kMajorTickR, kMajorTickG, kMajorTickB);
  kColorNumeral = tft.color565(kNumeralR, kNumeralG, kNumeralB);
  kColorHub = tft.color565(kHubR, kHubG, kHubB);
  kColorPlane = tft.color565(kPlaneR, kPlaneG, kPlaneB);
}

}  // namespace clock

namespace {

namespace cl = ui::clock;

constexpr float kDegToRad = 0.01745329252f;

LGFX_Sprite s_frame(&tft);
bool s_frame_ready = false;

// --- Numeral font sizing ---
bool s_metrics_ready = false;
bool s_numeral_use_vlw = false;
float s_numeral_vlw_size = 0.7f;

int measureVlwHeight(float size) {
  tft.setTextSize(size);
  return tft.fontHeight();
}

float findVlwSizeForHeight(int target_px) {
  float lo = 0.25f, hi = 1.5f;
  for (int i = 0; i < 16; ++i) {
    const float mid = (lo + hi) * 0.5f;
    if (measureVlwHeight(mid) < target_px) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return hi;
}

void initMetrics() {
  if (s_metrics_ready) return;
  if (displayFontIsSmooth()) {
    s_numeral_use_vlw = true;
    s_numeral_vlw_size = findVlwSizeForHeight(cl::kNumeralHeightPx);
  } else {
    s_numeral_use_vlw = false;
  }
  s_metrics_ready = true;
}

void applyNumeralStyle(lgfx::LovyanGFX& gfx) {
  if (s_numeral_use_vlw) {
    displayFontSetSmoothSize(gfx, s_numeral_vlw_size);
  }
}

bool ensureFrameSprite() {
  if (s_frame_ready) return true;
  s_frame.setColorDepth(16);
  if (!s_frame.createSprite(cl::kSize, cl::kSize)) {
    Serial.println("clock: frame sprite alloc failed");
    return false;
  }
  s_frame_ready = true;
  return true;
}

// Position on the dial for a clock angle (deg clockwise from 12 o'clock).
void dialPoint(float angle_deg, int radius, int* x, int* y) {
  const float a = angle_deg * kDegToRad;
  *x = cl::kCenterX + static_cast<int>(lroundf(sinf(a) * radius));
  *y = cl::kCenterY - static_cast<int>(lroundf(cosf(a) * radius));
}

// --- Static dial ---

void drawGuideRings(lgfx::LovyanGFX& gfx) {
  for (int i = 1; i <= cl::kGuideRingCount; ++i) {
    const int r = (cl::kGuideRingOuterRadius * i) / cl::kGuideRingCount;
    gfx.drawCircle(cl::kCenterX, cl::kCenterY, r, cl::kColorRing);
  }
}

void drawTicks(lgfx::LovyanGFX& gfx) {
  for (int i = 0; i < 60; ++i) {
    const float angle = i * 6.0f;  // 6° per minute
    const bool major = (i % 5) == 0;
    const int len = major ? cl::kMajorTickLenPx : cl::kMinorTickLenPx;
    const uint16_t color = major ? cl::kColorMajorTick : cl::kColorMinorTick;
    int x0, y0, x1, y1;
    dialPoint(angle, cl::kDialOuterRadius, &x0, &y0);
    dialPoint(angle, cl::kDialOuterRadius - len, &x1, &y1);
    if (major) {
      gfx.drawWideLine(x0, y0, x1, y1, 1.4f, color);
    } else {
      gfx.drawLine(x0, y0, x1, y1, color);
    }
  }
}

void drawNumerals(lgfx::LovyanGFX& gfx) {
  applyNumeralStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(cl::kColorNumeral, cl::kColorBackground);
  struct Num { const char* s; float angle; };
  static const Num nums[] = {
      {"12", 0.0f}, {"3", 90.0f}, {"6", 180.0f}, {"9", 270.0f}};
  for (const auto& n : nums) {
    int x, y;
    dialPoint(n.angle, cl::kNumeralRadius, &x, &y);
    gfx.drawString(n.s, x, y);
  }
}

void drawHub(lgfx::LovyanGFX& gfx) {
  gfx.fillSmoothCircle(cl::kCenterX, cl::kCenterY, cl::kHubRadiusPx, cl::kColorHub);
}

void drawDial(lgfx::LovyanGFX& gfx) {
  gfx.fillScreen(cl::kColorBackground);
  drawGuideRings(gfx);
  drawTicks(gfx);
  drawNumerals(gfx);
  drawHub(gfx);
  gfx.setTextDatum(textdatum_t::top_left);
}

// --- Planes ---

using PlaneFn = void (*)(lgfx::LovyanGFX&, int, int, float, uint16_t);

// Draw one orbiting plane at a clock angle, nose tangential (clockwise flight),
// with a faint motion-trail glow arc behind it.
void drawOrbitPlane(lgfx::LovyanGFX& gfx, PlaneFn fn, float angle_deg,
                    int orbit_r) {
  // Trailing glow: dim copies behind the plane (decreasing angle = behind).
  if (cl::kTrailArcDeg > 0.0f && cl::kTrailSteps > 0) {
    const float step = cl::kTrailArcDeg / cl::kTrailSteps;
    for (int i = cl::kTrailSteps; i >= 1; --i) {
      const float a = angle_deg - step * i;
      const float brightness = 0.22f * (cl::kTrailSteps - i + 1) / cl::kTrailSteps;
      int tx, ty;
      dialPoint(a, orbit_r, &tx, &ty);
      fn(gfx, tx, ty, a + 90.0f, ui::planes::scaleColor(cl::kColorPlane, brightness));
    }
  }
  int x, y;
  dialPoint(angle_deg, orbit_r, &x, &y);
  fn(gfx, x, y, angle_deg + 90.0f, cl::kColorPlane);
}

}  // namespace

void clockFaceInit() {
  cl::initPalette();
  initMetrics();
}

void clockRenderFrame() {
  cl::initPalette();
  initMetrics();
  if (!ensureFrameSprite()) {
    return;  // out of memory — nothing sensible to draw
  }

  struct timeval tv;
  gettimeofday(&tv, nullptr);
  struct tm lt;
  localtime_r(&tv.tv_sec, &lt);
  const float ms = tv.tv_usec / 1000000.0f;  // sub-second fraction

  const float sec = lt.tm_sec + ms;
  const float minute = lt.tm_min + sec / 60.0f;
  int hour12 = lt.tm_hour % 12;
  const float hour = hour12 + minute / 60.0f;

  // Clock angles, clockwise from 12 o'clock.
  const float sec_angle = sec * 6.0f;            // 360°/60s
  const float min_angle = minute * 6.0f;         // 360°/60m
  const float hour_angle = hour * 30.0f;         // 360°/12h

  displayFontEnsureLoaded(s_frame);
  drawDial(s_frame);

  // Outer→inner so the fast seconds plane lands on top.
  drawOrbitPlane(s_frame, ui::planes::drawB2, hour_angle, cl::kHourOrbitR);
  drawOrbitPlane(s_frame, ui::planes::drawB1, min_angle, cl::kMinOrbitR);
  drawOrbitPlane(s_frame, ui::planes::drawF22, sec_angle, cl::kSecOrbitR);

  s_frame.pushSprite(0, 0);
  tft.setTextDatum(textdatum_t::top_left);
}

}  // namespace ui
