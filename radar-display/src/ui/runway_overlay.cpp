#include "ui/runway_overlay.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <cmath>
#include <cstdlib>

#include "data/large_airports.h"
#include "hardware/display_font.h"
#include "services/radar_location.h"
#include "ui/radar_range.h"
#include "ui/radar_theme.h"

namespace fonts = lgfx::v1::fonts;

namespace ui::runway {
namespace {

constexpr float kKmPerDeg = 111.0f;
constexpr size_t kMaxAirports = 32;  // cap markers to avoid clutter
constexpr int kAirportSquareHalf = 3;  // 7x7 px square marker

bool s_runway_label_ready = false;
bool s_runway_label_use_vlw = false;
float s_runway_label_vlw_size = 0.38f;
const lgfx::GFXfont* s_runway_label_gfx = &fonts::FreeSansBold12pt7b;

int measureVlwHeight(lgfx::LGFXBase& gfx, float size) {
  gfx.setTextSize(size);
  return gfx.fontHeight();
}

float findVlwSizeForHeight(lgfx::LGFXBase& gfx, int target_px) {
  float lo = 0.2f;
  float hi = 1.2f;
  for (int i = 0; i < 14; ++i) {
    const float mid = (lo + hi) * 0.5f;
    if (measureVlwHeight(gfx, mid) < target_px) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return hi;
}

void initRunwayLabelStyle(lgfx::LGFXBase& gfx) {
  if (s_runway_label_ready) {
    return;
  }
  const int target = radar::kRunwayLabelHeightPx;
  if (displayFontIsSmooth()) {
    s_runway_label_use_vlw = true;
    s_runway_label_vlw_size = findVlwSizeForHeight(gfx, target);
  } else {
    s_runway_label_gfx = &fonts::FreeSansBold12pt7b;
    s_runway_label_use_vlw = false;
  }
  s_runway_label_ready = true;
}

void applyRunwayLabelStyle(lgfx::LGFXBase& gfx) {
  if (s_runway_label_use_vlw) {
    displayFontSetSmoothSize(gfx, s_runway_label_vlw_size);
  } else {
    displayFontSetBitmap(gfx, s_runway_label_gfx);
  }
}

float e7ToDeg(int32_t e7) { return static_cast<float>(e7) * 1e-7f; }

void offsetKmFromCenter(float lat, float lon, float* dx_km, float* dy_km,
                        float* dist_km) {
  *dx_km = static_cast<float>(lon - services::location::lon()) * kKmPerDeg;
  *dy_km = static_cast<float>(lat - services::location::lat()) * kKmPerDeg;
  *dist_km = sqrtf((*dx_km) * (*dx_km) + (*dy_km) * (*dy_km));
}

void latLonToScreen(float lat, float lon, int* out_x, int* out_y) {
  const float outer_km = radar::rangeCurrent().outer_km;
  const float px_per_km =
      static_cast<float>(radar::kGridOuterRadius) / outer_km;

  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);

  *out_x = radar::kCenterX + static_cast<int>(lroundf(dx_km * px_per_km));
  *out_y = radar::kCenterY - static_cast<int>(lroundf(dy_km * px_per_km));
}

int distSqFromCenter(int x, int y) {
  const int dx = x - radar::kCenterX;
  const int dy = y - radar::kCenterY;
  return dx * dx + dy * dy;
}

// US ICAO idents are 'K' + 3 letters (e.g. KDCA); show the familiar 3-letter
// designator. Other regions' idents are left unchanged.
const char* airportDesignator(const char* ident) {
  if (ident[0] == 'K' && ident[1] != '\0' && ident[2] != '\0' &&
      ident[3] != '\0' && ident[4] == '\0') {
    return ident + 1;
  }
  return ident;
}

// Airport marker: a hollow square at the airport's screen position.
void drawAirportSquare(lgfx::LGFXBase& gfx, int x, int y) {
  const int side = kAirportSquareHalf * 2 + 1;
  gfx.drawRect(x - kAirportSquareHalf, y - kAirportSquareHalf, side, side,
               radar::kColorRunway);
}

// Designator (ICAO ident) label, drawn bold just above the square marker.
void drawAirportDesignator(lgfx::LGFXBase& gfx, const char* ident, int x,
                           int y) {
  const int tw = gfx.textWidth(ident);
  const int th = gfx.fontHeight();
  constexpr int kPadX = 2;
  const int my = y - kAirportSquareHalf - 2;  // sit above the square

  gfx.setTextDatum(textdatum_t::bottom_center);
  const int left = x - tw / 2 - kPadX;
  const int top = my - th;
  gfx.fillRect(left, top, tw + kPadX * 2, th, radar::kColorBackground);
  gfx.setTextColor(radar::kColorRunwayLabel, radar::kColorBackground);
  // Triple-draw for a bold stroke on the smooth font.
  gfx.drawString(ident, x - 1, my);
  gfx.drawString(ident, x + 1, my);
  gfx.drawString(ident, x, my);
}

// Cached in-range airports (screen position + designator). Rebuilt only when the
// range changes — the C3 has no FPU, so re-scanning all ~1166 airports every
// frame (distance math + sqrt) was a major source of lag.
struct CachedAirport {
  int x;
  int y;
  const char* ident;
};
CachedAirport s_cache[kMaxAirports];
size_t s_cache_count = 0;
int s_cache_range_idx = -1;

void rebuildAirportCache() {
  s_cache_count = 0;
  const float radius_km = radar::fetchRadiusKm();
  const int outer_r_sq = radar::kGridOuterRadius * radar::kGridOuterRadius;

  for (size_t i = 0;
       i < data::large_airports::kAirportCount && s_cache_count < kMaxAirports;
       ++i) {
    const auto& ap = data::large_airports::kAirports[i];

    float dx_km = 0.0f;
    float dy_km = 0.0f;
    float dist_km = 0.0f;
    offsetKmFromCenter(e7ToDeg(ap.lat_e7), e7ToDeg(ap.lon_e7), &dx_km, &dy_km,
                       &dist_km);
    if (dist_km > radius_km) {
      continue;
    }

    int x = 0;
    int y = 0;
    latLonToScreen(e7ToDeg(ap.lat_e7), e7ToDeg(ap.lon_e7), &x, &y);
    if (distSqFromCenter(x, y) > outer_r_sq) {
      continue;  // off the radar face
    }

    s_cache[s_cache_count].x = x;
    s_cache[s_cache_count].y = y;
    s_cache[s_cache_count].ident = airportDesignator(ap.ident);
    ++s_cache_count;
  }
  s_cache_range_idx = static_cast<int>(radar::rangeIndex());
}

}  // namespace

void drawLargeAirportRunways(lgfx::LGFXBase& gfx) {
  if (!radar::showRunways()) {
    return;
  }
  displayFontEnsureLoaded(gfx);
  initRunwayLabelStyle(gfx);

  if (s_cache_range_idx != static_cast<int>(radar::rangeIndex())) {
    rebuildAirportCache();
  }

  applyRunwayLabelStyle(gfx);
  for (size_t i = 0; i < s_cache_count; ++i) {
    drawAirportSquare(gfx, s_cache[i].x, s_cache[i].y);
    drawAirportDesignator(gfx, s_cache[i].ident, s_cache[i].x, s_cache[i].y);
  }
}

}  // namespace ui::runway
