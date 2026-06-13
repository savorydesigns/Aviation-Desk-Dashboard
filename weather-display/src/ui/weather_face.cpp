#include "ui/weather_face.h"

#include <Arduino.h>

#include <cmath>
#include <cstdio>

#include "hardware/display.h"
#include "hardware/display_font.h"
#include "services/weather_client.h"
#include "ui/weather_icons.h"
#include "ui/weather_theme.h"

namespace ui {

namespace weather {

// Runtime palette (color565 depends on the panel) — declared in weather_theme.h.
uint16_t kColorBackground = 0x0000;
uint16_t kColorBezel = 0x0320;
uint16_t kColorDim = 0x0420;
uint16_t kColorText = 0x0640;
uint16_t kColorBright = 0x07E0;
uint16_t kColorAccent = 0x0560;

void initPalette() {
  kColorBackground = tft.color565(kBgR, kBgG, kBgB);
  kColorBezel = tft.color565(kBezelR, kBezelG, kBezelB);
  kColorDim = tft.color565(kDimR, kDimG, kDimB);
  kColorText = tft.color565(kTextR, kTextG, kTextB);
  kColorBright = tft.color565(kBrightR, kBrightG, kBrightB);
  kColorAccent = tft.color565(kAccentR, kAccentG, kAccentB);
}

}  // namespace weather

namespace {

namespace wx = ui::weather;

LGFX_Sprite s_frame(&tft);
bool s_frame_ready = false;

// --- Layout (240×240 round face) ---
constexpr int kIconCx = 74;    // middle-left, prominent
constexpr int kIconCy = 120;
constexpr int kIconR = 46;
constexpr int kTempCx = 166;   // middle-right, prominent
constexpr int kTempCy = 116;
constexpr int kHumidCy = 40;   // top-middle, secondary
constexpr int kHiCx = 78;      // bottom-left, secondary
constexpr int kLoCx = 162;     // bottom-right, secondary
constexpr int kBottomCy = 198;

// Target text heights (px) → VLW scale factors resolved at init.
constexpr int kTempTargetH = 58;
constexpr int kSecondaryTargetH = 22;

bool s_metrics_ready = false;
bool s_use_vlw = false;
float s_temp_size = 3.0f;
float s_secondary_size = 1.0f;

float sizeForHeight(int target_px) {
  tft.setTextSize(1.0f);
  const int h1 = tft.fontHeight();
  if (h1 <= 0) return 1.0f;
  return static_cast<float>(target_px) / h1;
}

void initMetrics() {
  if (s_metrics_ready) return;
  s_use_vlw = displayFontIsSmooth();
  if (s_use_vlw) {
    displayFontEnsureLoaded(tft);
    s_temp_size = sizeForHeight(kTempTargetH);
    s_secondary_size = sizeForHeight(kSecondaryTargetH);
  }
  s_metrics_ready = true;
}

bool ensureFrameSprite() {
  if (s_frame_ready) return true;
  s_frame.setColorDepth(16);
  if (!s_frame.createSprite(wx::kSize, wx::kSize)) {
    Serial.println("weather: frame sprite alloc failed");
    return false;
  }
  s_frame_ready = true;
  return true;
}

// A small degree ring (no reliance on a ° glyph in the embedded font).
void drawDegree(lgfx::LGFXBase& g, int x, int y, int r, uint16_t c) {
  g.drawCircle(x, y, r, c);
  g.drawCircle(x, y, r - 1, c);
}

// Big current temperature: "NN" + degree ring, centered on (cx, cy).
void drawTemp(lgfx::LGFXBase& g, int value, int cx, int cy) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", value);
  if (s_use_vlw) g.setTextSize(s_temp_size);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(wx::kColorBright, wx::kColorBackground);

  const int tw = g.textWidth(buf);
  const int th = g.fontHeight();
  // Nudge left to leave room for the degree ring so the pair stays centered.
  const int ringR = static_cast<int>(th * 0.13f) + 1;
  const int shift = ringR + 3;
  g.drawString(buf, cx - shift, cy);
  drawDegree(g, cx - shift + tw / 2 + ringR + 4, cy - th / 3, ringR,
             wx::kColorBright);
}

// Secondary readout like "H 80°" / "L 60°", centered on (cx, cy). The prefix is
// dimmer than the value so the number stands out.
void drawLabeledTemp(lgfx::LGFXBase& g, const char* prefix, int value, int cx,
                     int cy) {
  char num[8];
  snprintf(num, sizeof(num), "%d", value);
  if (s_use_vlw) g.setTextSize(s_secondary_size);
  const int th = g.fontHeight();
  const int ringR = static_cast<int>(th * 0.15f) + 1;
  const int gap = 4;

  g.setTextDatum(textdatum_t::middle_left);
  const int pw = g.textWidth(prefix);
  const int nw = g.textWidth(num);
  const int total = pw + gap + nw + gap + ringR * 2;
  int x = cx - total / 2;

  g.setTextColor(wx::kColorDim, wx::kColorBackground);
  g.drawString(prefix, x, cy);
  x += pw + gap;
  g.setTextColor(wx::kColorText, wx::kColorBackground);
  g.drawString(num, x, cy);
  x += nw + gap;
  drawDegree(g, x + ringR, cy - th / 4, ringR, wx::kColorText);
}

void drawHumidity(lgfx::LGFXBase& g, int humidity, int cy) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", humidity);
  if (s_use_vlw) g.setTextSize(s_secondary_size);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(wx::kColorText, wx::kColorBackground);
  g.drawString(buf, wx::kCenterX, cy);
}

void drawBezel(lgfx::LGFXBase& g) {
  g.drawCircle(wx::kCenterX, wx::kCenterY, wx::kBezelRadius, wx::kColorBezel);
}

}  // namespace

void weatherFaceInit() {
  wx::initPalette();
  initMetrics();
}

void weatherRenderFrame() {
  wx::initPalette();
  initMetrics();
  if (!ensureFrameSprite()) {
    return;  // out of memory — nothing sensible to draw
  }

  services::weather::WeatherData d;
  const bool have = services::weather::copySnapshot(&d) && d.valid;

  const float t = millis() / 1000.0f;

  displayFontEnsureLoaded(s_frame);
  s_frame.fillScreen(wx::kColorBackground);
  drawBezel(s_frame);

  if (!have) {
    // Pre-first-fetch placeholder (main usually shows status screens instead).
    s_frame.setTextDatum(textdatum_t::middle_center);
    if (s_use_vlw) s_frame.setTextSize(s_secondary_size);
    s_frame.setTextColor(wx::kColorDim, wx::kColorBackground);
    s_frame.drawString("--", wx::kCenterX, wx::kCenterY);
    s_frame.pushSprite(0, 0);
    tft.setTextDatum(textdatum_t::top_left);
    return;
  }

  const wx::IconKind kind = wx::iconForCode(d.weather_code);
  wx::drawIcon(s_frame, kind, kIconCx, kIconCy, kIconR, t, wx::kColorBright,
               wx::kColorAccent, wx::kColorBackground);

  drawTemp(s_frame, static_cast<int>(lroundf(d.temp_f)), kTempCx, kTempCy);
  drawHumidity(s_frame, d.humidity, kHumidCy);
  drawLabeledTemp(s_frame, "H", static_cast<int>(lroundf(d.high_f)), kHiCx,
                  kBottomCy);
  drawLabeledTemp(s_frame, "L", static_cast<int>(lroundf(d.low_f)), kLoCx,
                  kBottomCy);

  s_frame.pushSprite(0, 0);
  tft.setTextDatum(textdatum_t::top_left);
}

}  // namespace ui
