#include "services/wifi_setup.h"

#include <WiFi.h>

#include "config.h"
#include "ui/status_screens.h"

namespace {

bool s_event_registered = false;

// Diagnostic logger — disconnect reason codes are the fast path to telling a
// real RF/board problem (2/202) from a wrong password (15) on the C3 Super Mini.
void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    Serial.printf("WiFi disconnected, reason=%u\n",
                  info.wifi_sta_disconnected.reason);
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    Serial.printf("WiFi got IP: %s\n", WiFi.localIP().toString().c_str());
  }
}

void prepareSta() {
  // Fix 2: power saving off, auto-reconnect on, no flash persistence.
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  // Fix 3: static IP (must be configured before WiFi.begin()).
  if (!WiFi.config(IPAddress(config::kStaticIp), IPAddress(config::kGateway),
                   IPAddress(config::kSubnet), IPAddress(config::kDns))) {
    Serial.println("WiFi.config (static IP) failed");
  }
}

bool waitForLink(unsigned long attempt_ms, bool show_ui) {
  const unsigned long deadline = millis() + attempt_ms;
  while (millis() < deadline) {
    if (wifiIsUp()) {
      return true;
    }
    if (show_ui) {
      statusScreenConnectingTick();
    }
    delay(config::kWifiConnectingFrameMs);
  }
  return wifiIsUp();
}

bool connectHardcoded(bool show_ui) {
  if (wifiIsUp()) return true;
  if (show_ui) statusScreenConnectingBegin(config::kWifiSsid);

  for (uint8_t attempt = 1; attempt <= config::kWifiConnectAttempts; ++attempt) {
    if (attempt > 1) {
      Serial.printf("WiFi retry %u/%u\n", attempt, config::kWifiConnectAttempts);
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      delay(400);
    }
    prepareSta();
    WiFi.begin(config::kWifiSsid, config::kWifiPass);
    // Fix 1: reduce TX power right after begin() to counter the C3 Super Mini
    // antenna/crystal placement defect (must immediately follow begin()).
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    if (waitForLink(config::kWifiConnectAttemptMs, show_ui)) {
      WiFi.setAutoReconnect(true);
      Serial.printf("Connected: %s  IP %s\n", WiFi.SSID().c_str(),
                    WiFi.localIP().toString().c_str());
      return true;
    }
  }
  return false;
}

}  // namespace

void wifiInit() {
  if (s_event_registered) return;
  WiFi.onEvent(onWifiEvent);
  s_event_registered = true;
}

bool wifiIsUp() {
  return WiFi.status() == WL_CONNECTED &&
         WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

bool wifiSetupConnect() {
  wifiInit();
  WiFi.setAutoReconnect(false);
  Serial.println("Connecting to WiFi...");
  if (connectHardcoded(true)) {
    return true;
  }
  Serial.println("WiFi connection failed");
  statusScreenConnectFailed();
  return false;
}

bool wifiReconnect() {
  wifiInit();
  Serial.println("WiFi reconnecting...");
  return connectHardcoded(false);
}
