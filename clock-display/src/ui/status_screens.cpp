#include "ui/status_screens.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"

namespace fonts = lgfx::v1::fonts;

namespace {

constexpr int kCenterX = config::kDisplayWidth / 2;
constexpr int kCenterY = config::kDisplayHeight / 2;
constexpr int kLineGap = 6;

// --- Green spinner (matches the radar status look, recolored) ---
constexpr int kSpinnerDotCount = 10;
constexpr int kSpinnerRadius = 113;
constexpr int kSpinnerDotRadius = 2;
constexpr int kSpinnerEraseRadius = 4;
constexpr float kSpinnerStepDeg = 6.0f;
constexpr int kConnectingTextMaxWidthPx = 220;
constexpr float kDetailVlw = 0.92f;

constexpr auto& kGfxDetail = fonts::FreeSans9pt7b;
constexpr auto& kGfxTitle = fonts::FreeSans18pt7b;
constexpr auto& kGfxBody = fonts::FreeSans12pt7b;

struct SpinnerDot { int x = 0; int y = 0; bool drawn = false; };

char s_connecting_ssid[33];
char s_ssid_line[33];
float s_spinner_angle_deg = -90.0f;
SpinnerDot s_spinner_dots[kSpinnerDotCount];
bool s_connecting_text_drawn = false;

void applyDetailStyle() {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(tft, kDetailVlw);
  } else {
    displayFontSetBitmap(tft, &kGfxDetail);
  }
}

void fitSsidLine() {
  strncpy(s_ssid_line, s_connecting_ssid, sizeof(s_ssid_line) - 1);
  s_ssid_line[sizeof(s_ssid_line) - 1] = '\0';
  applyDetailStyle();
  if (tft.textWidth(s_ssid_line) <= kConnectingTextMaxWidthPx) return;
  const size_t len = strlen(s_connecting_ssid);
  for (size_t n = len; n > 0; --n) {
    snprintf(s_ssid_line, sizeof(s_ssid_line), "%.*s…", static_cast<int>(n),
             s_connecting_ssid);
    if (tft.textWidth(s_ssid_line) <= kConnectingTextMaxWidthPx) return;
  }
  strncpy(s_ssid_line, "…", sizeof(s_ssid_line) - 1);
  s_ssid_line[sizeof(s_ssid_line) - 1] = '\0';
}

void drawTwoLine(const char* top, const char* bottom) {
  tft.fillScreen(config::kColorBlack);
  tft.setTextDatum(textdatum_t::middle_center);
  tft.setTextColor(tft.color565(0, 255, 0), config::kColorBlack);
  applyDetailStyle();
  const int detail_h = tft.fontHeight();
  const int total_h = detail_h * 2 + kLineGap;
  int y = (config::kDisplayHeight - total_h) / 2;
  tft.drawString(top, kCenterX, y + detail_h / 2);
  y += detail_h + kLineGap;
  tft.drawString(bottom, kCenterX, y + detail_h / 2);
}

void drawConnectingText() {
  drawTwoLine("Connecting to", s_ssid_line);
  s_connecting_text_drawn = true;
}

void eraseSpinnerDots() {
  for (auto& d : s_spinner_dots) {
    if (!d.drawn) continue;
    tft.fillCircle(d.x, d.y, kSpinnerEraseRadius, config::kColorBlack);
    d.drawn = false;
  }
}

void drawSpinnerDots() {
  constexpr float kDegToRad = 0.01745329252f;
  const float head_rad = s_spinner_angle_deg * kDegToRad;
  for (int i = 0; i < kSpinnerDotCount; ++i) {
    const float a = head_rad - i * (6.283185307f / kSpinnerDotCount);
    const int x = kCenterX + static_cast<int>(std::lround(std::cos(a) * kSpinnerRadius));
    const int y = kCenterY + static_cast<int>(std::lround(std::sin(a) * kSpinnerRadius));
    const int fade = 255 - i * 22;
    tft.fillSmoothCircle(x, y, kSpinnerDotRadius, tft.color565(0, fade, 0));
    s_spinner_dots[i].x = x;
    s_spinner_dots[i].y = y;
    s_spinner_dots[i].drawn = true;
  }
}

}  // namespace

void statusScreenConnectingBegin(const char* ssid) {
  const char* name = (ssid != nullptr && ssid[0] != '\0') ? ssid : "network";
  strncpy(s_connecting_ssid, name, sizeof(s_connecting_ssid) - 1);
  s_connecting_ssid[sizeof(s_connecting_ssid) - 1] = '\0';
  fitSsidLine();
  s_spinner_angle_deg = -90.0f;
  for (auto& dot : s_spinner_dots) dot.drawn = false;
  s_connecting_text_drawn = false;
  drawConnectingText();
  drawSpinnerDots();
}

void statusScreenConnectingTick() {
  if (!s_connecting_text_drawn) drawConnectingText();
  eraseSpinnerDots();
  s_spinner_angle_deg += kSpinnerStepDeg;
  if (s_spinner_angle_deg >= 270.0f) s_spinner_angle_deg -= 360.0f;
  drawSpinnerDots();
}

void statusScreenSyncing() {
  s_connecting_text_drawn = false;
  drawTwoLine("Syncing time", "via NTP…");
}

void statusScreenConnectFailed() {
  tft.fillScreen(config::kColorBlack);
  tft.setTextDatum(textdatum_t::middle_center);
  tft.setTextColor(tft.color565(0, 255, 0), config::kColorBlack);
  const float title_vlw = 1.15f, body_vlw = 0.95f;
  const char* lines[] = {"Could not", "connect to WiFi", "Check 2.4GHz SSID"};
  const float sizes[] = {title_vlw, body_vlw, body_vlw};
  const lgfx::GFXfont* gfx[] = {&kGfxTitle, &kGfxBody, &kGfxBody};
  int total = 0, hs[3];
  for (int i = 0; i < 3; ++i) {
    if (displayFontIsSmooth()) displayFontSetSmoothSize(tft, sizes[i]);
    else displayFontSetBitmap(tft, gfx[i]);
    hs[i] = tft.fontHeight();
    total += hs[i] + (i < 2 ? kLineGap : 0);
  }
  int y = (config::kDisplayHeight - total) / 2;
  for (int i = 0; i < 3; ++i) {
    if (displayFontIsSmooth()) displayFontSetSmoothSize(tft, sizes[i]);
    else displayFontSetBitmap(tft, gfx[i]);
    tft.drawString(lines[i], kCenterX, y + hs[i] / 2);
    y += hs[i] + kLineGap;
  }
}
