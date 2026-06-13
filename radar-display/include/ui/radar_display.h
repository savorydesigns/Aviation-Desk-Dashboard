#pragma once

namespace ui {

/** Draw the static sonar/radar grid (black disc, green overlay, labels). */
void radarDisplayDraw();

/** Redraw aircraft only (blits cached grid; no full-screen clear). */
void radarDisplayRefreshAircraft();

/** Advance the sweep arm angle and redraw — call at ~10 fps for animation. */
void radarSweepTick();

}  // namespace ui
