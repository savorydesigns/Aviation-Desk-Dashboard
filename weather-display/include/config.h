#pragma once

#include <cstdint>

#include <driver/gpio.h>

namespace config {

// --- Wi-Fi (hardcoded; ESP32-C3 is 2.4 GHz only) ---
// TODO: SET YOUR WIFI HERE. The C3 cannot join 5 GHz networks — use the
// 2.4 GHz SSID.
constexpr char kWifiSsid[] = "YOUR_WIFI_SSID";      // TODO: your 2.4 GHz SSID
constexpr char kWifiPass[] = "YOUR_WIFI_PASSWORD";  // TODO: your Wi-Fi password

// C3 Super Mini WiFi stability — static IP avoids DHCP-renewal AUTH_EXPIRE drops.
// TODO: pick an unused address on YOUR LAN; gateway/subnet/DNS match your router.
constexpr uint8_t kStaticIp[4] = {192, 168, 1, 50};  // TODO: unused IP on your LAN
constexpr uint8_t kGateway[4] = {192, 168, 1, 1};    // TODO: your router/gateway
constexpr uint8_t kSubnet[4] = {255, 255, 255, 0};   // TODO: your subnet mask
constexpr uint8_t kDns[4] = {8, 8, 8, 8};            // a real DNS (8.8.8.8 is fine)

/** Per-attempt STA connect wait (ms); retried kWifiConnectAttempts times. */
constexpr unsigned long kWifiConnectAttemptMs = 15000;
constexpr uint8_t kWifiConnectAttempts = 3;
constexpr unsigned long kWifiConnectingFrameMs = 50;
/** Wait after disconnect before reconnecting. */
constexpr unsigned long kWifiDownGraceMs = 4000;
/** Minimum interval between background reconnect tries. */
constexpr unsigned long kWifiReconnectIntervalMs = 15000;

// --- Location (Open-Meteo forecast point) ---
// TODO: SET YOUR LOCATION. Look up your latitude/longitude and use your IANA
// timezone name (e.g. "America/New_York", "Europe/London").
constexpr double kLatitude = 0.0;       // TODO: your latitude (decimal degrees)
constexpr double kLongitude = 0.0;      // TODO: your longitude (decimal degrees)
constexpr char kTimezone[] = "UTC";     // TODO: your IANA timezone name

// --- Weather fetch ---
/** Background refresh interval (ms). ~12 min keeps the face current without
 *  hammering the free API. */
constexpr unsigned long kWeatherFetchIntervalMs = 12UL * 60UL * 1000UL;
/** Retry sooner after a failed fetch so a blip doesn't leave stale data long. */
constexpr unsigned long kWeatherRetryIntervalMs = 60UL * 1000UL;
constexpr unsigned long kWeatherHttpTimeoutMs = 12000;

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
/** Frame interval (ms). ~30 fps keeps the icon animations (shimmering rays,
 *  falling rain, drifting snow) smooth. */
constexpr unsigned long kFrameIntervalMs = 33;

// --- UI colors (RGB565) — status screens ---
constexpr uint16_t kColorBlack = 0x0000;
constexpr uint16_t kColorYellow = 0xFFE0;
constexpr uint16_t kTextOnYellow = kColorBlack;
constexpr uint16_t kTextOnBlack = 0xFFFF;

}  // namespace config
