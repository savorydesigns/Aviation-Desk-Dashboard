/**
 * Weather Display — Display 3 of the desk dashboard.
 *
 * A green-on-black round face showing current temperature, humidity, and
 * today's high/low, with an animated line-art weather character (a sun in
 * shades, a sad raincloud, an angry thunderhead, …) chosen from the WMO
 * weather code. Data comes from Open-Meteo (HTTPS, no API key) fetched on a
 * background FreeRTOS task and stream-parsed with an ArduinoJson field filter,
 * using the ESP32-C3 Super Mini WiFi stability fixes proven on the radar.
 */

#include <Arduino.h>
#include <WiFi.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config.h"
#include "hardware/display.h"
#include "services/weather_client.h"
#include "services/wifi_setup.h"
#include "ui/status_screens.h"
#include "ui/weather_face.h"

namespace {

unsigned long g_last_frame_ms = 0;
unsigned long g_wifi_down_since = 0;
unsigned long g_last_reconnect_ms = 0;

// Weather fetch runs on its own task so the slow HTTPS request never blocks the
// animation. It publishes a thread-safe snapshot the renderer reads. The task
// self-gates on WiFi being connected, and retries sooner after a failure.
void weatherFetchTask(void*) {
  for (;;) {
    unsigned long wait_ms = config::kWeatherRetryIntervalMs;
    if (WiFi.status() == WL_CONNECTED) {
      if (services::weather::fetchUpdate()) {
        wait_ms = config::kWeatherFetchIntervalMs;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(wait_ms));
  }
}

// Spin the fetching UI until the first weather reading lands.
void waitForFirstData() {
  statusScreenSyncing();
  const unsigned long start = millis();
  while (!services::weather::hasData()) {
    statusScreenConnectingTick();
    delay(config::kWifiConnectingFrameMs);
    if (millis() - start > 20000 && !wifiIsUp()) {
      wifiReconnect();
    }
  }
  Serial.println("Weather ready — starting face");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Weather Display");

  displayInit();
  ui::weatherFaceInit();
  wifiInit();

  if (wifiSetupConnect()) {
    // Background fetch (self-gates on WiFi); keeps the animation smooth.
    xTaskCreate(weatherFetchTask, "weather", 10240, nullptr, 1, nullptr);
    waitForFirstData();
  }
}

void loop() {
  // WiFi watchdog: the fetch task can only refresh while associated.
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

  // Render at a steady cadence once we have weather to show.
  if (services::weather::hasData() &&
      millis() - g_last_frame_ms >= config::kFrameIntervalMs) {
    g_last_frame_ms = millis();
    ui::weatherRenderFrame();
  }

  delay(2);
}
