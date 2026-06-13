# Desk Display — Weather (Display 3)

![Weather display](../assets/weather.gif)

> **Display 3 of the [Aviation Desk Dashboard](../README.md).**

Display 3 of a three-screen desk dashboard. An **ESP32-C3 Super Mini** drives a
1.28" round **GC9A01** (240×240, SPI) showing a green-on-black weather face that
matches the companion radar and clock displays:

- **Current temperature** (°F) — large, middle-right
- **Animated line-art weather character** — middle-left, chosen from the WMO
  weather code, each with its own personality:
  - Clear → a sun in **sunglasses** with a big grin and shimmering rays
  - Partly cloudy → a cool sun peeking past a content little cloud
  - Cloudy → an overcast cloud with a "meh" face
  - Fog → a sleepy cloud with drifting fog streaks
  - Drizzle / Rain → a **sad** cloud with a frown and falling drops
  - Snow → a **shivering** cloud with drifting flakes
  - Thunderstorm → an **angry** cloud with a flashing bolt
- **Humidity** (%) — top-middle, secondary
- **Today's high / low** (°F) — bottom-left / bottom-right, secondary

Weather comes from [Open-Meteo](https://open-meteo.com) (free, **no API key**),
fetched over HTTPS on a background FreeRTOS task and parsed with an ArduinoJson
field filter, then composited into a single off-screen sprite for flicker-free,
animated drawing.

## Hardware

| Signal | ESP32-C3 Super Mini |
|--------|---------------------|
| VCC    | 3V3                 |
| GND    | GND                 |
| RST    | GPIO0               |
| CS     | GPIO1               |
| DC     | GPIO10              |
| SDA (MOSI) | GPIO3           |
| SCL (SCLK) | GPIO4           |

SPI at 40 MHz. The GC9A01 panel uses invert + BGR for correct green-on-black.
Power from a decent 5V source to absorb Wi-Fi current spikes.

## Toolchain

PlatformIO + Arduino framework + LovyanGFX (+ ArduinoJson). Build/flash:

```
pio run -e weathermini -t upload --upload-port COMx
```

The ESP32-C3 native USB port re-enumerates on reset — find it with
`Get-PnpDevice -Class Ports -PresentOnly` and confirm `VID_303A&PID_1001`.

## ESP32-C3 Super Mini Wi-Fi note

The C3 Super Mini has an antenna/crystal PCB quirk that makes Wi-Fi flaky. The
connect path applies the proven fixes: `setTxPower(WIFI_POWER_8_5dBm)` right
after `WiFi.begin()`, sleep off + auto-reconnect, a **static IP** configured
before `begin()`, and disconnect-reason logging. The C3 is 2.4 GHz only.

## Configuration

Before flashing, fill in your own values in
[`include/config.h`](include/config.h) — every one is marked with a `TODO`
comment and ships as an obvious placeholder:

- **Wi-Fi** — `kWifiSsid`, `kWifiPass` (2.4 GHz SSID; the C3 can't join 5 GHz)
- **Static IP** — `kStaticIp` / `kGateway` / `kSubnet` / `kDns` (pick an unused
  LAN address; set a real DNS such as `8.8.8.8`)
- **Location** — `kLatitude`, `kLongitude`, `kTimezone` (IANA name, e.g.
  `America/New_York`)

No API key is required. Open-Meteo returns Fahrenheit and percent directly
(`temperature_unit=fahrenheit`). To switch to Celsius, change the unit in
`services/weather_client.cpp` and the label handling in the face renderer.

## License

MIT — see [LICENSE](LICENSE).
