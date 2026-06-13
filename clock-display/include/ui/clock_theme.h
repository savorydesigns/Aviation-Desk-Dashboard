#pragma once

#include <cstdint>

namespace ui::clock {

// --- Dial geometry ---
constexpr int kSize = 240;
constexpr int kCenterX = kSize / 2;
constexpr int kCenterY = kSize / 2;

/** Outer tick ring radius (px from center). */
constexpr int kDialOuterRadius = 113;
/** Faint concentric guide rings drawn inside the dial. */
constexpr int kGuideRingCount = 3;
constexpr int kGuideRingOuterRadius = 104;

/** Minute ticks: 60 total, every 5th is a longer/brighter "major" tick. */
constexpr int kMinorTickLenPx = 5;
constexpr int kMajorTickLenPx = 11;

/** Numerals (12/3/6/9) sit just inside the tick ring. */
constexpr int kNumeralRadius = 92;
constexpr int kNumeralHeightPx = 20;

/** Center hub dot. */
constexpr int kHubRadiusPx = 3;

// --- Plane orbits (radius of each silhouette's center, px) ---
// Inner→outer: F-22 (seconds), B-1 (minutes), B-2 (hours).
constexpr int kSecOrbitR = 38;
constexpr int kMinOrbitR = 64;
constexpr int kHourOrbitR = 90;

/** Faint motion-trail glow arc behind each plane (degrees, 0 disables). */
constexpr float kTrailArcDeg = 0.0f;
constexpr int kTrailSteps = 3;

// --- Palette targets (RGB565 via color565) — green-on-black ---
constexpr uint8_t kBgR = 0, kBgG = 0, kBgB = 0;
constexpr uint8_t kRingR = 0, kRingG = 90, kRingB = 0;        // faint guide rings
constexpr uint8_t kMinorTickR = 0, kMinorTickG = 120, kMinorTickB = 0;
constexpr uint8_t kMajorTickR = 0, kMajorTickG = 210, kMajorTickB = 0;
constexpr uint8_t kNumeralR = 0, kNumeralG = 210, kNumeralB = 0;
constexpr uint8_t kHubR = 0, kHubG = 255, kHubB = 0;
constexpr uint8_t kPlaneR = 0, kPlaneG = 255, kPlaneB = 0;    // bright plane green

// Resolved at runtime (color565 depends on the panel).
extern uint16_t kColorBackground;
extern uint16_t kColorRing;
extern uint16_t kColorMinorTick;
extern uint16_t kColorMajorTick;
extern uint16_t kColorNumeral;
extern uint16_t kColorHub;
extern uint16_t kColorPlane;

void initPalette();

}  // namespace ui::clock
