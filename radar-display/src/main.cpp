/**
 * Plane Radar — WiFi setup, then radar UI on the round GC9A01 display.
 *
 * Define USE_SERIAL_FEED (PlatformIO env:serialfeed) to skip WiFi entirely and
 * instead receive aircraft as CSV frames over the USB serial port, fed by
 * scripts/adsb_serial_bridge.py running on a host PC. Useful for developing the
 * display without a working network path.
 */

#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "hardware/display.h"
#include "services/adsb_client.h"
#include "services/radar_location.h"
#include "services/wifi_setup.h"
#include "ui/radar_display.h"
#include "ui/radar_range.h"
#include "ui/status_screens.h"

namespace {

bool g_radar_visible = false;
unsigned long g_last_sweep_ms = 0;
// Sweep arm animation frame interval. Rotation rate is time-based in the
// renderer (kSweepPeriodMs), so this only controls animation smoothness.
constexpr unsigned long kSweepIntervalMs = 100;

void tickSweep() {
  if (millis() - g_last_sweep_ms >= kSweepIntervalMs) {
    g_last_sweep_ms = millis();
    ui::radarSweepTick();
  }
}

void onRangeTap() {
  ui::radar::rangeNext();
  char range_label[12];
  ui::radar::formatCurrentRing3Label(range_label, sizeof(range_label));
  Serial.printf("Range: %s (outer ~%.0f km)\n", range_label,
                ui::radar::rangeCurrent().outer_km);

#ifdef USE_SERIAL_FEED
  ui::radarDisplayDraw();
#else
  if (g_radar_visible && WiFi.status() == WL_CONNECTED) {
    ui::radarDisplayDraw();
  }
#endif
}

void handleBootButton() {
  bootButtonPollLongPress();
  if (bootButtonConsumeTap()) {
    onRangeTap();
  }
}

#ifdef USE_SERIAL_FEED

char g_serial_buf[4096];
size_t g_serial_len = 0;

// Accumulate newline-terminated CSV frames from the host bridge and render them.
void serialFeedPoll() {
  while (Serial.available() > 0) {
    const char ch = static_cast<char>(Serial.read());
    if (ch == '\r') {
      continue;
    }
    if (ch == '\n') {
      g_serial_buf[g_serial_len] = '\0';
      if (g_serial_len > 0) {
        services::adsb::ingestSerialFrame(g_serial_buf);
        ui::radarDisplayRefreshAircraft();
      }
      g_serial_len = 0;
    } else if (g_serial_len < sizeof(g_serial_buf) - 1) {
      g_serial_buf[g_serial_len++] = ch;
    } else {
      g_serial_len = 0;  // frame too long — drop and resync on next newline
    }
  }
}

#else  // !USE_SERIAL_FEED

unsigned long g_wifi_down_since = 0;
unsigned long g_last_reconnect_ms = 0;

void showRadarIfConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    g_radar_visible = false;
    return;
  }
  ui::radarDisplayDraw();
  g_radar_visible = true;
}

// ADS-B fetch runs on its own task so the slow HTTPS request never blocks the
// sweep. It writes the aircraft list; the render loop reads a thread-safe
// snapshot (copyAircraft). The task self-gates on WiFi being connected.
void adsbFetchTask(void*) {
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      services::adsb::fetchUpdate(services::location::lat(),
                                  services::location::lon(),
                                  ui::radar::fetchRadiusKm());
    }
    vTaskDelay(pdMS_TO_TICKS(config::kAdsbFetchIntervalMs));
  }
}

#endif  // USE_SERIAL_FEED

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Plane Radar");

  bootButtonInit();
  displayInit();
  services::location::init();
  ui::radar::rangeInit();

#ifdef USE_SERIAL_FEED
  Serial.println("Serial-feed mode: WiFi disabled, awaiting aircraft over USB");
  ui::radarDisplayDraw();
  g_radar_visible = true;
#else
  if (wifiShowsSetupScreenOnBoot()) {
    statusScreenPortal();
  }
  if (wifiSetupConnect()) {
    showRadarIfConnected();
  }
  // Fetch ADS-B on a background task (self-gates on WiFi); keeps the sweep smooth.
  xTaskCreate(adsbFetchTask, "adsb", 10240, nullptr, 1, nullptr);
#endif
}

void loop() {
  handleBootButton();

#ifdef USE_SERIAL_FEED
  serialFeedPoll();
  tickSweep();
#else
  if (WiFi.status() != WL_CONNECTED) {
    if (g_radar_visible) {
      Serial.println("WiFi lost — will reconnect");
      g_radar_visible = false;
    }

    if (g_wifi_down_since == 0) {
      g_wifi_down_since = millis();
    }

    const unsigned long down_ms = millis() - g_wifi_down_since;
    if (down_ms >= config::kWifiDownGraceMs &&
        millis() - g_last_reconnect_ms >= config::kWifiReconnectIntervalMs) {
      g_last_reconnect_ms = millis();
      if (wifiReconnect()) {
        g_wifi_down_since = 0;
        showRadarIfConnected();
      }
    }
  } else {
    g_wifi_down_since = 0;
    if (!g_radar_visible) {
      showRadarIfConnected();
    } else {
      tickSweep();  // ADS-B fetch happens on adsbFetchTask, not here
    }
  }
#endif

  delay(10);
}
