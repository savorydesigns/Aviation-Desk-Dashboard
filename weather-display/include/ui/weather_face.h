#pragma once

namespace ui {

/** Allocate the frame sprite + resolve palette/metrics. Call once after the
 *  display and font are initialized. */
void weatherFaceInit();

/** Composite one animated frame (icon + temp + humidity + hi/lo) into the
 *  off-screen sprite and push it. Reads a thread-safe weather snapshot. */
void weatherRenderFrame();

}  // namespace ui
