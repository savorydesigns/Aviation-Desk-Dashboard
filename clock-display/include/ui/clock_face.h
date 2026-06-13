#pragma once

namespace ui {

/** One-time palette + font/metric setup. Safe to call repeatedly. */
void clockFaceInit();

/** Read the current local time and render one frame (dial + three planes). */
void clockRenderFrame();

}  // namespace ui
