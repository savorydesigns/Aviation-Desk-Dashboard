#pragma once

#include <cstdint>

namespace ui::weather {

// --- Face geometry (240×240 round) ---
constexpr int kSize = 240;
constexpr int kCenterX = kSize / 2;
constexpr int kCenterY = kSize / 2;
/** Inscribed safe radius — keep all content inside this to clear the bezel. */
constexpr int kSafeRadius = 116;
/** Thin framing bezel circle. */
constexpr int kBezelRadius = 118;

// --- Palette targets (RGB565 via color565) — green-on-black ---
constexpr uint8_t kBgR = 0, kBgG = 0, kBgB = 0;
constexpr uint8_t kBezelR = 0, kBezelG = 90, kBezelB = 0;     // faint frame ring
constexpr uint8_t kDimR = 0, kDimG = 130, kDimB = 0;          // secondary labels
constexpr uint8_t kTextR = 0, kTextG = 210, kTextB = 0;       // secondary values
constexpr uint8_t kBrightR = 0, kBrightG = 255, kBrightB = 0; // temp + icon line
constexpr uint8_t kAccentR = 0, kAccentG = 180, kAccentB = 0; // icon fill accents

// Resolved at runtime (color565 depends on the panel).
extern uint16_t kColorBackground;
extern uint16_t kColorBezel;
extern uint16_t kColorDim;
extern uint16_t kColorText;
extern uint16_t kColorBright;
extern uint16_t kColorAccent;

void initPalette();

}  // namespace ui::weather
