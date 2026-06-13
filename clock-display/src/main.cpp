/**
 * Plane Clock — Display 2 of the desk dashboard.
 *
 * A green-on-black dial where three aircraft mark the time instead of hands:
 *   F-22  = seconds (inner, smooth sweep)
 *   B-1   = minutes (middle)
 *   B-2   = hours   (outer)
 * Time comes from NTP over WiFi (timezone + DST via the POSIX TZ string in
 * config.h), using the ESP32-C3 Super Mini WiFi stability fixes.
 */

#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "hardware/display.h"
#include "services/time_sync.h"
#include "services/wifi_setup.h"
#include "ui/clock_face.h"
#include "ui/status_screens.h"

namespace {

unsigned long g_last_frame_ms = 0;
unsigned long g_wifi_down_since = 0;
unsigned long g_last_reconnect_ms = 0;

// Spin the connecting/syncing UI until the first valid NTP time lands.
void waitForFirstTime() {
  statusScreenSyncing();
  const unsigned long start = millis();
  while (!timeSyncReady()) {
    statusScreenConnectingTick();
    delay(config::kWifiConnectingFrameMs);
    // After a while with no time, nudge a reconnect in case WiFi dropped.
    if (millis() - start > 20000 && !wifiIsUp()) {
      wifiReconnect();
    }
  }
  Serial.println("Time ready — starting clock");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Plane Clock");

  displayInit();
  ui::clockFaceInit();
  wifiInit();

  if (wifiSetupConnect()) {
    timeSyncBegin();
    waitForFirstTime();
  }
}

void loop() {
  // WiFi watchdog: SNTP can only resync while associated, so keep trying.
  if (!wifiIsUp()) {
    if (g_wifi_down_since == 0) {
      g_wifi_down_since = millis();
    }
    const unsigned long down_ms = millis() - g_wifi_down_since;
    if (down_ms >= config::kWifiDownGraceMs &&
        millis() - g_last_reconnect_ms >= config::kWifiReconnectIntervalMs) {
      g_last_reconnect_ms = millis();
      if (wifiReconnect()) {
        g_wifi_down_since = 0;
      }
    }
  } else {
    g_wifi_down_since = 0;
  }

  // Render at a steady cadence once we have a time to show.
  if (timeSyncReady() && millis() - g_last_frame_ms >= config::kFrameIntervalMs) {
    g_last_frame_ms = millis();
    ui::clockRenderFrame();
  }

  delay(2);
}
