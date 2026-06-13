#include "ui/radar_display.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"
#include "services/adsb_client.h"
#include "services/radar_location.h"
#include "ui/radar_range.h"
#include "ui/radar_theme.h"
#include "ui/runway_overlay.h"

namespace fonts = lgfx::v1::fonts;

namespace ui {
namespace radar {

uint16_t kColorBackground = 0x0000;
uint16_t kColorGrid = 0x0320;
uint16_t kColorLabel = 0xFFFF;
uint16_t kColorCenter = 0xFFFF;
uint16_t kColorAircraft = 0x001F;
uint16_t kColorTrackVector = 0xFFFF;
uint16_t kColorTagType = 0x5DFF;
uint16_t kColorTagAltitude = 0xFFE0;
uint16_t kColorRunway = 0x4D5F;
uint16_t kColorRunwayLabel = 0x7DFF;

}  // namespace radar

namespace {

// --- Sweep arm state ---
float s_sweep_angle_deg = 0.0f;
// Full revolution period (ms). The angle is derived from millis() so the
// rotation rate stays constant regardless of frame rate.
constexpr float kSweepPeriodMs = 6000.0f;
// Aircraft stay visible (fading) for this many degrees behind the sweep arm.
// Large arc => slow fade, so tags remain readable for most of a revolution.
constexpr float kFadeArcDeg = 270.0f;

// --- Label metric state ---
bool s_label_metrics_ready = false;
bool s_cardinal_use_vlw = false;
bool s_scale_use_vlw = false;
float s_cardinal_vlw_size = 0.56f;
float s_scale_vlw_size = 0.50f;
float s_tag_vlw_size = 0.56f;
const lgfx::GFXfont* s_cardinal_gfx = &fonts::FreeSansBold12pt7b;
const lgfx::GFXfont* s_scale_gfx = &fonts::FreeSansBold9pt7b;
const lgfx::GFXfont* s_tag_gfx = &fonts::FreeSansBold12pt7b;

bool s_tag_label_metrics_ready = false;
bool s_tag_use_vlw = false;

int s_scale_label_max_w = 0;
int s_scale_label_h = 0;

lgfx::LovyanGFX* s_draw = &tft;
LGFX_Sprite s_frame(&tft);
bool s_frame_ready = false;

class DrawScope {
 public:
  explicit DrawScope(lgfx::LovyanGFX& gfx) : prev_(s_draw) { s_draw = &gfx; }
  ~DrawScope() { s_draw = prev_; }

 private:
  lgfx::LovyanGFX* prev_;
};

// --- Color helpers ---

// Scale an RGB565 color toward black by a [0..1] brightness factor.
uint16_t scaleColor(uint16_t color, float brightness) {
  if (brightness <= 0.0f) return 0x0000;
  if (brightness >= 1.0f) return color;
  const auto r = static_cast<uint16_t>(((color >> 11) & 0x1Fu) * brightness);
  const auto g = static_cast<uint16_t>(((color >> 5) & 0x3Fu) * brightness);
  const auto b = static_cast<uint16_t>((color & 0x1Fu) * brightness);
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// --- Aircraft type classification ---

enum class AircraftCategory { CIVILIAN, FIGHTER, CARGO };

AircraftCategory classifyAircraft(const char* t) {
  if (!t || !t[0]) return AircraftCategory::CIVILIAN;
  // Military fighters: Fxx (F16, F22, F35), FA18, A-10, EA/EF jets, drones
  if (t[0] == 'F' && t[1] >= '1' && t[1] <= '9') return AircraftCategory::FIGHTER;
  if (strncmp(t, "FA", 2) == 0 && t[2] >= '1' && t[2] <= '9') return AircraftCategory::FIGHTER;
  if (strncmp(t, "A10", 3) == 0 || strncmp(t, "A29", 3) == 0) return AircraftCategory::FIGHTER;
  if (strncmp(t, "EA6", 3) == 0 || strncmp(t, "EA18", 4) == 0) return AircraftCategory::FIGHTER;
  if (strncmp(t, "EF1", 3) == 0) return AircraftCategory::FIGHTER;
  if (strncmp(t, "MQ", 2) == 0 || strncmp(t, "RQ", 2) == 0) return AircraftCategory::FIGHTER;
  // Military cargo / tankers / bombers / AWACS
  if (strncmp(t, "C130", 4) == 0) return AircraftCategory::CARGO;
  if (strncmp(t, "C17", 3) == 0) return AircraftCategory::CARGO;
  if (strcmp(t, "C5") == 0 || strncmp(t, "C5A", 3) == 0 || strncmp(t, "C5B", 3) == 0) return AircraftCategory::CARGO;
  if (strncmp(t, "KC", 2) == 0) return AircraftCategory::CARGO;
  if (strncmp(t, "C141", 4) == 0) return AircraftCategory::CARGO;
  if (strncmp(t, "B52", 3) == 0) return AircraftCategory::CARGO;
  if (strcmp(t, "B1") == 0 || strcmp(t, "B2") == 0) return AircraftCategory::CARGO;
  if (strcmp(t, "E3") == 0 || strncmp(t, "E3A", 3) == 0) return AircraftCategory::CARGO;
  if (strncmp(t, "E8", 2) == 0 || strncmp(t, "RC1", 3) == 0) return AircraftCategory::CARGO;
  return AircraftCategory::CIVILIAN;
}

// --- Font helpers ---

int absDiff(int a, int b) { return std::abs(a - b); }

int measureGfxHeight(const lgfx::GFXfont& font) {
  tft.setFont(&font);
  tft.setTextSize(1);
  return tft.fontHeight();
}

int measureVlwHeight(float size) {
  tft.setTextSize(size);
  return tft.fontHeight();
}

float findVlwSizeForHeight(int target_px) {
  float lo = 0.25f;
  float hi = 1.2f;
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

void applyScaleStyle();

const lgfx::GFXfont* pickGfxFontClosest(
    int target_px, const lgfx::GFXfont* const* candidates, size_t count) {
  const lgfx::GFXfont* best = candidates[0];
  int best_diff = absDiff(measureGfxHeight(*best), target_px);

  for (size_t i = 1; i < count; ++i) {
    const int diff = absDiff(measureGfxHeight(*candidates[i]), target_px);
    if (diff < best_diff) {
      best_diff = diff;
      best = candidates[i];
    }
  }
  return best;
}

void initLabelMetrics() {
  if (s_label_metrics_ready) {
    return;
  }

  const int cardinal_target = radar::kCardinalLabelHeightPx;

  if (displayFontIsSmooth()) {
    s_cardinal_use_vlw = true;
    s_cardinal_vlw_size = findVlwSizeForHeight(cardinal_target);
    const int cardinal_h = measureVlwHeight(s_cardinal_vlw_size);
    const int scale_target = cardinal_h - radar::kScaleBelowCardinalPx;
    s_scale_use_vlw = true;
    s_scale_vlw_size = findVlwSizeForHeight(scale_target);
  } else {
    const lgfx::GFXfont* cardinal_candidates[] = {&fonts::FreeSansBold12pt7b,
                                                  &fonts::FreeSansBold9pt7b};
    s_cardinal_gfx =
        pickGfxFontClosest(cardinal_target, cardinal_candidates, 2);
    s_cardinal_use_vlw = false;

    const int cardinal_h = measureGfxHeight(*s_cardinal_gfx);
    const int scale_target = cardinal_h - radar::kScaleBelowCardinalPx;
    const lgfx::GFXfont* scale_candidates[] = {&fonts::FreeSansBold9pt7b,
                                               &fonts::FreeSansBold12pt7b};
    s_scale_gfx = pickGfxFontClosest(scale_target, scale_candidates, 2);
    s_scale_use_vlw = false;
  }

  applyScaleStyle();
  s_scale_label_h = tft.fontHeight();
  s_scale_label_max_w = 0;
  char label[12];
  for (size_t i = 0; i < radar::kRangePresetCount; ++i) {
    for (bool miles : {false, true}) {
      radar::formatRing3Label(label, sizeof(label), radar::kRangePresets[i].ring3_km,
                              miles);
      const int w = tft.textWidth(label);
      if (w > s_scale_label_max_w) {
        s_scale_label_max_w = w;
      }
    }
  }

  s_label_metrics_ready = true;
}

void initTagLabelMetrics() {
  if (s_tag_label_metrics_ready) {
    return;
  }

  const int target = radar::kAircraftTagLabelHeightPx;
  if (displayFontIsSmooth()) {
    s_tag_use_vlw = true;
    s_tag_vlw_size = findVlwSizeForHeight(target);
  } else {
    const lgfx::GFXfont* tag_candidates[] = {&fonts::FreeSansBold12pt7b,
                                               &fonts::FreeSansBold9pt7b};
    s_tag_gfx = pickGfxFontClosest(target, tag_candidates, 2);
    s_tag_use_vlw = false;
  }

  s_tag_label_metrics_ready = true;
}

void initPalette() {
  radar::kColorBackground = tft.color565(radar::kBgR, radar::kBgG, radar::kBgB);
  radar::kColorGrid = tft.color565(radar::kGridR, radar::kGridG, radar::kGridB);
  // Labels and center dot are bright green on a black background
  radar::kColorLabel = tft.color565(0, 210, 0);
  radar::kColorCenter = tft.color565(0, 255, 0);
  // For BGR panel, green (0,255,0) is unchanged under R/B swap
  radar::kColorAircraft =
      tft.color565(radar::kAircraftR, radar::kAircraftG, radar::kAircraftB);
  radar::kColorTrackVector =
      tft.color565(radar::kTrackR, radar::kTrackG, radar::kTrackB);
  radar::kColorTagType =
      tft.color565(radar::kTagTypeR, radar::kTagTypeG, radar::kTagTypeB);
  radar::kColorTagAltitude =
      tft.color565(radar::kTagAltR, radar::kTagAltG, radar::kTagAltB);
  radar::kColorRunway =
      tft.color565(radar::kRunwayR, radar::kRunwayG, radar::kRunwayB);
  radar::kColorRunwayLabel = tft.color565(radar::kRunwayLabelR, radar::kRunwayLabelG,
                                          radar::kRunwayLabelB);
}

// --- Coordinate helpers ---

constexpr float kKmPerDeg = 111.0f;

void offsetKmFromCenter(float lat, float lon, float* dx_km, float* dy_km,
                        float* dist_km) {
  *dx_km =
      static_cast<float>(lon - services::location::lon()) * kKmPerDeg;
  *dy_km =
      static_cast<float>(lat - services::location::lat()) * kKmPerDeg;
  *dist_km = sqrtf((*dx_km) * (*dx_km) + (*dy_km) * (*dy_km));
}

float innerRingMaxKm() {
  const float outer_km = radar::rangeCurrent().outer_km;
  return outer_km * (static_cast<float>(radar::kGridOuterRadius -
                                       radar::kAircraftInsideRingInsetPx) /
                     static_cast<float>(radar::kGridOuterRadius));
}

void latLonToScreen(float lat, float lon, int* out_x, int* out_y) {
  const float outer_km = radar::rangeCurrent().outer_km;
  const float px_per_km = static_cast<float>(radar::kGridOuterRadius) / outer_km;

  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);

  *out_x = radar::kCenterX + static_cast<int>(lroundf(dx_km * px_per_km));
  *out_y = radar::kCenterY - static_cast<int>(lroundf(dy_km * px_per_km));
}

bool isInsideOuterRingKm(float dist_km) { return dist_km <= innerRingMaxKm(); }

int distSqFromCenter(int x, int y) {
  const int dx = x - radar::kCenterX;
  const int dy = y - radar::kCenterY;
  return dx * dx + dy * dy;
}

bool beyondRingEdgeDotFromLatLon(float lat, float lon, int* out_x, int* out_y) {
  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);
  if (dist_km < 0.01f) {
    return false;
  }
  if (isInsideOuterRingKm(dist_km)) {
    return false;
  }

  const int cx = radar::kCenterX;
  const int cy = radar::kCenterY;
  const int rim_r = radar::kCenterX - radar::kBeyondRingScreenMarginPx;
  const float angle_rad = atan2f(dx_km, dy_km);

  *out_x = cx + static_cast<int>(lroundf(sinf(angle_rad) * rim_r));
  *out_y = cy - static_cast<int>(lroundf(cosf(angle_rad) * rim_r));
  return true;
}

// --- Sweep brightness ---

// Returns [0..1]: 1.0 = just swept, fading to 0 over kFadeArcDeg.
float aircraftSweepBrightness(float lat, float lon) {
  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);
  if (dist_km < 0.01f) {
    return 1.0f;
  }
  // bearing from north clockwise, matching screen heading convention
  constexpr float kRadToDeg = 57.29577951f;
  float bearing_deg = atan2f(dx_km, dy_km) * kRadToDeg;
  if (bearing_deg < 0.0f) bearing_deg += 360.0f;
  const float lag = fmodf(s_sweep_angle_deg - bearing_deg + 360.0f, 360.0f);
  if (lag > kFadeArcDeg) return 0.0f;
  return (kFadeArcDeg - lag) / kFadeArcDeg;
}

// --- Aircraft drawing ---

constexpr float kDegToRadSym = 0.01745329252f;

// Rotate a body-frame point (bx = right wing, by = forward/nose) to screen
// coords for a heading given by its sin/cos. Heading 0 = nose up (north).
void bodyToScreen(int cx, int cy, float sin_h, float cos_h, float bx, float by,
                  int* sx, int* sy) {
  *sx = cx + static_cast<int>(lroundf(bx * cos_h + by * sin_h));
  *sy = cy + static_cast<int>(lroundf(bx * sin_h - by * cos_h));
}

// Fill a body-frame polygon by fanning triangles from the body origin (0,0),
// which must lie inside the shape. Concave notches (e.g. twin tails) render as
// long as the origin can "see" each edge.
void fillBodyPolygon(int cx, int cy, float sin_h, float cos_h,
                     const float pts[][2], int n, uint16_t color) {
  int ox = 0;
  int oy = 0;
  bodyToScreen(cx, cy, sin_h, cos_h, 0.0f, 0.0f, &ox, &oy);
  int px = 0;
  int py = 0;
  bodyToScreen(cx, cy, sin_h, cos_h, pts[0][0], pts[0][1], &px, &py);
  for (int i = 1; i <= n; ++i) {
    const int idx = (i == n) ? 0 : i;
    int qx = 0;
    int qy = 0;
    bodyToScreen(cx, cy, sin_h, cos_h, pts[idx][0], pts[idx][1], &qx, &qy);
    s_draw->fillTriangle(ox, oy, px, py, qx, qy, color);
    px = qx;
    py = qy;
  }
}

// Fill a body-frame rectangle [x0,x1]x[y0,y1] (two triangles).
void fillBodyRect(int cx, int cy, float sin_h, float cos_h, float x0, float y0,
                  float x1, float y1, uint16_t color) {
  int ax, ay, bx, by, cxp, cyp, dx, dy;
  bodyToScreen(cx, cy, sin_h, cos_h, x0, y0, &ax, &ay);
  bodyToScreen(cx, cy, sin_h, cos_h, x1, y0, &bx, &by);
  bodyToScreen(cx, cy, sin_h, cos_h, x1, y1, &cxp, &cyp);
  bodyToScreen(cx, cy, sin_h, cos_h, x0, y1, &dx, &dy);
  s_draw->fillTriangle(ax, ay, bx, by, cxp, cyp, color);
  s_draw->fillTriangle(ax, ay, cxp, cyp, dx, dy, color);
}

void drawHeadingTriangle(int cx, int cy, float heading_deg, uint16_t color) {
  constexpr float kDegToRad = 0.01745329252f;
  const float rad = heading_deg * kDegToRad;
  const float sin_h = sinf(rad);
  const float cos_h = cosf(rad);

  const int tip_x = cx + static_cast<int>(lroundf(sin_h * radar::kAircraftNoseLenPx));
  const int tip_y = cy - static_cast<int>(lroundf(cos_h * radar::kAircraftNoseLenPx));
  const int base_x = cx - static_cast<int>(lroundf(sin_h * radar::kAircraftTailLenPx));
  const int base_y = cy + static_cast<int>(lroundf(cos_h * radar::kAircraftTailLenPx));
  const int wing_x = static_cast<int>(lroundf(cos_h * radar::kAircraftTailHalfPx));
  const int wing_y = static_cast<int>(lroundf(sin_h * radar::kAircraftTailHalfPx));

  s_draw->fillTriangle(tip_x, tip_y, base_x + wing_x, base_y + wing_y,
                       base_x - wing_x, base_y - wing_y, color);
}

// Fighter: top-down F-22 silhouette — pointed nose, swept diamond wings,
// twin canted tails (the rear V-notch).
void drawFighterSymbol(int cx, int cy, float heading_deg, uint16_t color) {
  const float r = heading_deg * kDegToRadSym;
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
  fillBodyPolygon(cx, cy, s, c, kPts, 10, color);
}

// Cargo: top-down C-130 silhouette — long straight high-aspect wings, long
// fuselage, and a horizontal tailplane.
void drawCargoSymbol(int cx, int cy, float heading_deg, uint16_t color) {
  const float r = heading_deg * kDegToRadSym;
  const float s = sinf(r);
  const float c = cosf(r);
  fillBodyRect(cx, cy, s, c, -1.6f, -11.0f, 1.6f, 11.0f, color);  // fuselage
  fillBodyRect(cx, cy, s, c, -15.0f, 0.5f, 15.0f, 3.5f, color);   // wings
  fillBodyRect(cx, cy, s, c, -6.0f, -11.0f, 6.0f, -8.5f, color);  // tailplane
}

void drawAircraftSymbol(int cx, int cy, float heading_deg,
                        AircraftCategory cat, uint16_t color) {
  switch (cat) {
    case AircraftCategory::FIGHTER:
      drawFighterSymbol(cx, cy, heading_deg, color);
      break;
    case AircraftCategory::CARGO:
      drawCargoSymbol(cx, cy, heading_deg, color);
      break;
    default:
      drawHeadingTriangle(cx, cy, heading_deg, color);
      break;
  }
}

void drawBeyondRingDot(int x, int y, uint16_t color) {
  s_draw->fillSmoothCircle(x, y, radar::kBeyondRingDotRadiusPx, color);
}

// --- Sweep arm ---

void drawSweepArm() {
  constexpr float kDegToRad = 0.01745329252f;
  const int cx = radar::kCenterX;
  const int cy = radar::kCenterY;
  const float r = static_cast<float>(radar::kGridOuterRadius);

  // Trailing glow at -15°, -10°, -5° with decreasing brightness
  const float glow_offsets[] = {-15.0f, -10.0f, -5.0f};
  const uint8_t glow_g[]     = {18,      45,     90};
  for (int i = 0; i < 3; ++i) {
    const float a = (s_sweep_angle_deg + glow_offsets[i]) * kDegToRad;
    const int ex = cx + static_cast<int>(lroundf(sinf(a) * r));
    const int ey = cy - static_cast<int>(lroundf(cosf(a) * r));
    s_draw->drawLine(cx, cy, ex, ey, tft.color565(0, glow_g[i], 0));
  }
  // Main arm — same green as grid
  const float a = s_sweep_angle_deg * kDegToRad;
  const int ex = cx + static_cast<int>(lroundf(sinf(a) * r));
  const int ey = cy - static_cast<int>(lroundf(cosf(a) * r));
  s_draw->drawWideLine(static_cast<float>(cx), static_cast<float>(cy),
                       static_cast<float>(ex), static_cast<float>(ey),
                       1.5f, radar::kColorGrid);
}

// --- Tag (altitude only) ---

void applyTagStyle() {
  if (s_tag_use_vlw) {
    displayFontSetSmoothSize(*s_draw, s_tag_vlw_size);
  } else {
    displayFontSetBitmap(*s_draw, s_tag_gfx);
  }
}

// Three-line tag: aircraft type, ground speed (kt), altitude. Each line is
// scaled by the sweep brightness so it fades with the symbol.
void drawAircraftTag(int x, int y, const services::adsb::Aircraft& plane,
                     float brightness) {
  initTagLabelMetrics();
  applyTagStyle();

  char speed_buf[12];
  speed_buf[0] = '\0';
  if (plane.gs_knots > 0.5f) {
    const int mph = static_cast<int>(lroundf(plane.gs_knots * 1.15078f));
    snprintf(speed_buf, sizeof(speed_buf), "%dmph", mph);
  }

  const char* texts[3];
  uint16_t colors[3];
  int n = 0;
  if (plane.type[0] != '\0') {
    texts[n] = plane.type;
    colors[n] = scaleColor(radar::kColorTagType, brightness);
    ++n;
  }
  if (speed_buf[0] != '\0') {
    texts[n] = speed_buf;
    colors[n] = scaleColor(radar::kColorTagType, brightness);
    ++n;
  }
  if (plane.alt[0] != '\0') {
    texts[n] = plane.alt;
    colors[n] = scaleColor(radar::kColorTagAltitude, brightness);
    ++n;
  }
  if (n == 0) return;

  const int line_h = s_draw->fontHeight();
  int block_w = 0;
  for (int k = 0; k < n; ++k) {
    const int w = s_draw->textWidth(texts[k]);
    if (w > block_w) block_w = w;
  }
  const int block_h = line_h * n;

  const int symbol_half = radar::kAircraftNoseLenPx + radar::kAircraftTailHalfPx;
  // West (left): tag toward center on the right; east (right): tag on the left.
  const bool tag_on_right = x < radar::kCenterX;
  int anchor_x = 0;
  if (tag_on_right) {
    anchor_x = std::min(x + symbol_half + radar::kAircraftLabelGapPx,
                        radar::kSize - block_w - 1);
    s_draw->setTextDatum(textdatum_t::top_left);
  } else {
    anchor_x = std::max(x - symbol_half - radar::kAircraftLabelGapPx,
                        block_w + 1);
    s_draw->setTextDatum(textdatum_t::top_right);
  }

  int ly = y - block_h / 2;
  ly = std::max(1, std::min(ly, radar::kSize - block_h - 1));
  for (int k = 0; k < n; ++k) {
    s_draw->setTextColor(colors[k], radar::kColorBackground);
    s_draw->drawString(texts[k], anchor_x, ly);
    ly += line_h;
  }
}

// --- Draw items ---

struct AircraftDrawItem {
  size_t index = 0;
  int x = 0;
  int y = 0;
  int dist_sq = 0;
  float brightness = 1.0f;
};

struct BeyondDotDrawItem {
  int x = 0;
  int y = 0;
  int dist_sq = 0;
  float brightness = 1.0f;
};

void sortDrawItemsFarFirst(AircraftDrawItem* items, size_t count) {
  for (size_t i = 1; i < count; ++i) {
    const AircraftDrawItem key = items[i];
    size_t j = i;
    while (j > 0 && items[j - 1].dist_sq < key.dist_sq) {
      items[j] = items[j - 1];
      --j;
    }
    items[j] = key;
  }
}

void sortBeyondDotsFarFirst(BeyondDotDrawItem* items, size_t count) {
  for (size_t i = 1; i < count; ++i) {
    const BeyondDotDrawItem key = items[i];
    size_t j = i;
    while (j > 0 && items[j - 1].dist_sq < key.dist_sq) {
      items[j] = items[j - 1];
      --j;
    }
    items[j] = key;
  }
}

void drawAircraft() {
  initLabelMetrics();

  // Snapshot the list (the fetch runs on another task). Static to keep it off
  // the small render-task stack.
  static services::adsb::Aircraft s_snapshot[services::adsb::kMaxAircraft];
  const size_t n =
      services::adsb::copyAircraft(s_snapshot, services::adsb::kMaxAircraft);
  const services::adsb::Aircraft* planes = s_snapshot;

  AircraftDrawItem items[services::adsb::kMaxAircraft];
  BeyondDotDrawItem dots[services::adsb::kMaxAircraft];
  size_t draw_count = 0;
  size_t dot_count = 0;

  for (size_t i = 0; i < n; ++i) {
    float dx_km = 0.0f;
    float dy_km = 0.0f;
    float dist_km = 0.0f;
    offsetKmFromCenter(planes[i].lat, planes[i].lon, &dx_km, &dy_km, &dist_km);

    const float b = aircraftSweepBrightness(planes[i].lat, planes[i].lon);
    if (b <= 0.0f) continue;  // not yet illuminated by sweep

    if (isInsideOuterRingKm(dist_km)) {
      int x = 0;
      int y = 0;
      latLonToScreen(planes[i].lat, planes[i].lon, &x, &y);
      items[draw_count].index = i;
      items[draw_count].x = x;
      items[draw_count].y = y;
      items[draw_count].dist_sq = distSqFromCenter(x, y);
      items[draw_count].brightness = b;
      ++draw_count;
      continue;
    }

    int dot_x = 0;
    int dot_y = 0;
    if (!beyondRingEdgeDotFromLatLon(planes[i].lat, planes[i].lon, &dot_x, &dot_y)) {
      continue;
    }
    dots[dot_count].x = dot_x;
    dots[dot_count].y = dot_y;
    dots[dot_count].dist_sq = distSqFromCenter(dot_x, dot_y);
    dots[dot_count].brightness = b;
    ++dot_count;
  }

  sortBeyondDotsFarFirst(dots, dot_count);
  for (size_t d = 0; d < dot_count; ++d) {
    const uint16_t c = scaleColor(radar::kColorAircraft, dots[d].brightness);
    drawBeyondRingDot(dots[d].x, dots[d].y, c);
  }

  sortDrawItemsFarFirst(items, draw_count);
  for (size_t d = 0; d < draw_count; ++d) {
    const size_t i = items[d].index;
    const uint16_t c = scaleColor(radar::kColorAircraft, items[d].brightness);
    const AircraftCategory cat = classifyAircraft(planes[i].type);
    drawAircraftSymbol(items[d].x, items[d].y, planes[i].nose_deg, cat, c);
  }
  for (size_t d = 0; d < draw_count; ++d) {
    const size_t i = items[d].index;
    drawAircraftTag(items[d].x, items[d].y, planes[i], items[d].brightness);
  }
}

// --- Grid drawing ---

void applyCardinalStyle() {
  if (s_cardinal_use_vlw) {
    displayFontSetSmoothSize(*s_draw, s_cardinal_vlw_size);
  } else {
    displayFontSetBitmap(*s_draw, s_cardinal_gfx);
  }
}

void applyScaleStyle() {
  if (s_scale_use_vlw) {
    displayFontSetSmoothSize(*s_draw, s_scale_vlw_size);
  } else {
    displayFontSetBitmap(*s_draw, s_scale_gfx);
  }
}

void drawCardinalLabel(const char* text, int x, int y, textdatum_t datum) {
  applyCardinalStyle();
  s_draw->setTextDatum(datum);
  s_draw->setTextColor(radar::kColorLabel, radar::kColorBackground);
  s_draw->drawString(text, x, y);
}

void drawScaleLabelWithBackground(const char* text, int x, int y) {
  applyScaleStyle();
  s_draw->setTextDatum(textdatum_t::middle_right);

  const int tw = s_draw->textWidth(text);
  const int th = s_draw->fontHeight();
  constexpr int kPadX = 3;
  constexpr int kPadY = 2;

  const int left = x - tw - kPadX;
  const int top = y - th / 2 - kPadY;

  s_draw->fillRect(left, top, tw + kPadX * 2, th + kPadY * 2,
                   radar::kColorBackground);
  s_draw->setTextColor(radar::kColorGrid, radar::kColorBackground);
  s_draw->drawString(text, x, y);
}

void drawGridRing(int cx, int cy, int r, uint16_t color) {
  if (r <= 0) {
    return;
  }
  const int thickness =
      std::max(1, static_cast<int>(radar::kGridStrokeHalfWidth * 2.0f));
  for (int i = 0; i < thickness && r - i > 0; ++i) {
    s_draw->drawCircle(cx, cy, r - i, color);
  }
}

void drawRings(int cx, int cy, int outer_radius) {
  for (int i = 1; i <= radar::kRingCount; ++i) {
    const int r = (outer_radius * i) / radar::kRingCount;
    drawGridRing(cx, cy, r, radar::kColorGrid);
  }
}

void drawCrosshairs(int cx, int cy, int radius, uint16_t color) {
  s_draw->drawWideLine(cx, cy - radius, cx, cy + radius,
                       radar::kGridStrokeHalfWidth, color);
  s_draw->drawWideLine(cx - radius, cy, cx + radius, cy,
                       radar::kGridStrokeHalfWidth, color);
}

void drawCenterDot(int cx, int cy) {
  s_draw->fillSmoothCircle(cx, cy, radar::kCenterDotRadius, radar::kColorCenter);
}

void drawCardinalLabels() {
  const int cx = radar::kCenterX;
  const int cy = radar::kCenterY;
  const int edge = radar::kSize - 1;

  drawCardinalLabel("N", cx, radar::kCardinalNorthOffsetY, textdatum_t::top_center);
  drawCardinalLabel("S", cx, edge + radar::kCardinalSouthOffsetY,
                    textdatum_t::bottom_center);
  drawCardinalLabel("W", 0, cy, textdatum_t::middle_left);
  drawCardinalLabel("E", edge, cy, textdatum_t::middle_right);
}

int scaleLabelAnchorX(int cx, int outer_radius) {
  return cx + outer_radius - radar::kScaleGapFromOuterRing;
}

void drawScaleLabel(int cx, int cy, int outer_radius) {
  char scale_label[12];
  radar::formatCurrentRing3Label(scale_label, sizeof(scale_label));
  drawScaleLabelWithBackground(scale_label,
                               scaleLabelAnchorX(cx, outer_radius), cy);
}

template <typename Gfx>
void drawStaticGrid(Gfx& gfx) {
  initLabelMetrics();
  const DrawScope scope(gfx);
  displayFontEnsureLoaded(gfx);
  const int cx = radar::kCenterX;
  const int cy = radar::kCenterY;
  const int grid_r = radar::kGridOuterRadius;

  gfx.fillScreen(radar::kColorBackground);
  drawRings(cx, cy, grid_r);
  drawCrosshairs(cx, cy, grid_r, radar::kColorGrid);
  initPalette();
  runway::drawLargeAirportRunways(gfx);
  drawCenterDot(cx, cy);
  drawCardinalLabels();
  drawScaleLabel(cx, cy, grid_r);
  gfx.setTextDatum(textdatum_t::top_left);
}

bool ensureFrameSprite() {
  if (s_frame_ready) {
    return true;
  }
  s_frame.setColorDepth(16);
  if (!s_frame.createSprite(radar::kSize, radar::kSize)) {
    Serial.println("radar: frame sprite alloc failed");
    return false;
  }
  s_frame_ready = true;
  return true;
}

void renderFrame() {
  drawStaticGrid(s_frame);
  {
    const DrawScope scope(s_frame);
    drawSweepArm();
    drawAircraft();
  }
  s_frame.pushSprite(0, 0);
  tft.setTextDatum(textdatum_t::top_left);
}

}  // namespace

void radarDisplayDraw() {
  initPalette();
  initLabelMetrics();

  if (ensureFrameSprite()) {
    renderFrame();
    return;
  }

  // Fallback: draw straight to the panel.
  drawStaticGrid(tft);
  drawSweepArm();
  drawAircraft();
  tft.setTextDatum(textdatum_t::top_left);
}

void radarDisplayRefreshAircraft() {
  initPalette();

  if (ensureFrameSprite()) {
    renderFrame();
    return;
  }

  radarDisplayDraw();
}

void radarSweepTick() {
  s_sweep_angle_deg =
      fmodf(static_cast<float>(millis()) / kSweepPeriodMs * 360.0f, 360.0f);

  if (ensureFrameSprite()) {
    renderFrame();
    return;
  }

  drawStaticGrid(tft);
  drawSweepArm();
  drawAircraft();
  tft.setTextDatum(textdatum_t::top_left);
}

}  // namespace ui
