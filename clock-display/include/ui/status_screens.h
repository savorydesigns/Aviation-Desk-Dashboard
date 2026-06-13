#pragma once

/** Saved-network connect animation (call Tick until connect finishes). */
void statusScreenConnectingBegin(const char* ssid);
void statusScreenConnectingTick();

/** Shown after WiFi is up while waiting for the first NTP time. */
void statusScreenSyncing();

/** Shown when WiFi could not associate. */
void statusScreenConnectFailed();
