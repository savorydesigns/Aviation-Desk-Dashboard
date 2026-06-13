# Desk Display — Plane Clock

![Plane Clock display](../assets/clock.gif)

> **Display 2 of the [Aviation Desk Dashboard](../README.md).**

An ESP32-C3 Super Mini driving a 1.28" round GC9A01 (240×240) display, showing a
green-on-black radar-style clock where **aircraft mark the time instead of hands**:

- **F-22 Raptor** — seconds (innermost orbit, smooth continuous sweep)
- **B-1 Lancer** — minutes (middle orbit)
- **B-2 Spirit** — hours (outer orbit)

Each plane flies tangentially (clockwise), nose pointing along its direction of
travel. The dial has concentric guide rings, 60 minute ticks (12 major), and
numerals at 12/3/6/9.

Time comes from **NTP over WiFi**, with timezone and daylight-saving handled by a
POSIX TZ string you set in `include/config.h`.

## Hardware

ESP32-C3 Super Mini + GC9A01 1.28" round SPI display.

| Display | ESP32-C3 |
|---------|----------|
| VCC | 3V3 |
| GND | GND |
| RST | GPIO0 |
| CS  | GPIO1 |
| DC  | GPIO10 |
| SDA (MOSI) | GPIO3 |
| SCL (SCLK) | GPIO4 |

SPI at 40 MHz; the GC9A01 panel uses invert + BGR for correct colors.

## Configuration — set your details first

Everything you need to personalize is in the top block of
[`include/config.h`](include/config.h), each marked with a `TODO`:

- **`kWifiSsid` / `kWifiPass`** — your 2.4 GHz network (the C3 is 2.4 GHz only and
  cannot join 5 GHz SSIDs).
- **`kStaticIp` / `kGateway` / `kSubnet`** — a static IP avoids DHCP-renewal drops
  on the C3 Super Mini. Pick an unused address on your LAN and match your router's
  gateway/subnet. `kDns` can stay as the public resolver.
- **`kPosixTz`** — your timezone as a POSIX TZ string (encodes UTC offset + DST
  rules). The file lists several examples; find yours in the
  [POSIX TZ database](https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv).

## Build & flash (PlatformIO)

```
pio run -e clockmini
pio run -e clockmini -t upload --upload-port COMx
```

The C3 native USB port re-enumerates on reset. If an upload stalls
("chip stopped responding"), force download mode: **hold BOOT, tap RST, release
BOOT**, re-flash, then tap RST to run.

### ESP32-C3 Super Mini WiFi stability

The C3 Super Mini has an antenna/crystal PCB defect that makes WiFi flaky. The
connect path in `src/services/wifi_setup.cpp` applies the proven fixes: reduce TX
power to `WIFI_POWER_8_5dBm` immediately after `WiFi.begin()`, disable modem
sleep, and use a static IP configured before `begin()`. On the router side, lock
the 2.4 GHz radio to a single channel (1, 6, or 11) at 20 MHz width.

## Layout

```
include/hardware/   GC9A01 LovyanGFX config, embedded VLW font
include/ui/         clock theme, dial face, plane silhouettes, status screens
include/services/   WiFi connect, NTP time sync
src/...             implementations
data/ui_font.vlw    embedded anti-aliased font
```

## License

MIT — see [LICENSE](LICENSE).
