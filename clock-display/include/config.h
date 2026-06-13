#pragma once

#include <cstdint>

#include <driver/gpio.h>

namespace config {

// ===========================================================================
// TODO: SET YOUR DETAILS HERE before building. Everything you need to
// personalize is in this top block (Wi-Fi, static IP, timezone).
// ===========================================================================

// --- Wi-Fi (hardcoded; ESP32-C3 is 2.4 GHz only) ---
// TODO: set your network. The C3 cannot join 5 GHz networks — use the 2.4 GHz
// SSID. (The C3 Super Mini also needs the stability fixes in wifi_setup.cpp.)
constexpr char kWifiSsid[] = "YOUR_WIFI_SSID";
constexpr char kWifiPass[] = "YOUR_WIFI_PASSWORD";

// C3 Super Mini WiFi stability — a static IP avoids DHCP-renewal AUTH_EXPIRE
// drops. TODO: pick an unused address on your LAN, and set gateway/subnet to
// match your router (run `ipconfig` / check your router admin page). kDns is
// Google's public resolver and is fine to leave as-is.
constexpr uint8_t kStaticIp[4] = {192, 168, 1, 50};  // TODO: unused IP on your LAN
constexpr uint8_t kGateway[4] = {192, 168, 1, 1};    // TODO: your router's IP
constexpr uint8_t kSubnet[4] = {255, 255, 255, 0};   // TODO: your subnet mask
constexpr uint8_t kDns[4] = {8, 8, 8, 8};

/** Per-attempt STA connect wait (ms); retried kWifiConnectAttempts times. */
constexpr unsigned long kWifiConnectAttemptMs = 15000;
constexpr uint8_t kWifiConnectAttempts = 3;
constexpr unsigned long kWifiConnectingFrameMs = 50;
/** Wait after disconnect before reconnecting. */
constexpr unsigned long kWifiDownGraceMs = 4000;
/** Minimum interval between background reconnect tries. */
constexpr unsigned long kWifiReconnectIntervalMs = 15000;

// --- Time / NTP ---
// TODO: set your timezone as a POSIX TZ string (it encodes the UTC offset AND
// the daylight-saving rules, so the clock handles DST automatically). Find
// yours at https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
// Examples:
//   "EST5EDT,M3.2.0,M11.1.0"   US Eastern
//   "CST6CDT,M3.2.0,M11.1.0"   US Central
//   "PST8PDT,M3.2.0,M11.1.0"   US Pacific
//   "GMT0BST,M3.5.0/1,M10.5.0" UK
//   "CET-1CEST,M3.5.0,M10.5.0/3" Central Europe
constexpr char kPosixTz[] = "GMT0";  // TODO: replace with your timezone
constexpr char kNtpServer1[] = "pool.ntp.org";
constexpr char kNtpServer2[] = "time.nist.gov";
/** SNTP auto-resync interval (ms). One hour keeps drift negligible. */
constexpr uint32_t kNtpSyncIntervalMs = 3600000UL;
/** Use 12-hour dial mapping (hours hand wraps every 12 h). */
constexpr bool kUse12Hour = true;

// ===========================================================================
// Hardware below — change only if your wiring differs from the README.
// ===========================================================================

// --- BOOT button (ESP32-C3 Super Mini, active LOW) ---
constexpr gpio_num_t kBootPin = GPIO_NUM_9;
constexpr unsigned long kBootResetHoldMs = 3000UL;
constexpr unsigned long kBootTapMinMs = 40UL;

// --- Display: GC9A01 1.28" round 240×240 (SPI) ---
constexpr gpio_num_t kDisplayPinRst = GPIO_NUM_0;
constexpr gpio_num_t kDisplayPinCs = GPIO_NUM_1;
constexpr gpio_num_t kDisplayPinDc = GPIO_NUM_10;
constexpr gpio_num_t kDisplayPinMosi = GPIO_NUM_3;  // display SDA
constexpr gpio_num_t kDisplayPinSclk = GPIO_NUM_4;  // display SCL

constexpr int kDisplayWidth = 240;
constexpr int kDisplayHeight = 240;

constexpr uint32_t kDisplaySpiWriteHz = 40000000;
// GC9A01 modules often need invert + BGR for correct black/green output
constexpr bool kDisplayInvert = true;
constexpr bool kDisplayRgbOrder = true;

// --- Render cadence ---
/** Frame interval (ms). ~33 fps keeps the smooth-sweep seconds plane fluid. */
constexpr unsigned long kFrameIntervalMs = 30;

// --- UI colors (RGB565) — status screens ---
constexpr uint16_t kColorBlack = 0x0000;
constexpr uint16_t kColorYellow = 0xFFE0;
constexpr uint16_t kTextOnYellow = kColorBlack;
constexpr uint16_t kTextOnBlack = 0xFFFF;

}  // namespace config
