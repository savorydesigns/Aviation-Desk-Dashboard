# Aviation Desk Dashboard

A trio of **1.28″ round GC9A01 (240×240)** displays, each driven by its own
**ESP32-C3 Super Mini**, that together make an aviation-themed desk dashboard.
Every screen shares the same **green-on-black radar aesthetic**, the same
flicker-free off-screen-sprite render pipeline, and the same compact ESP32-C3
hardware — but each one does something different:

| Display | What it shows | Live data |
|---------|---------------|-----------|
| ✈️ **[Plane Radar](radar-display)** | A sonar-style ADS-B radar of the aircraft physically around you | [adsb.fi](https://opendata.adsb.fi/) |
| 🕐 **[Plane Clock](clock-display)** | An analog clock where three aircraft *are* the hands | NTP over WiFi |
| 🌤️ **[Weather](weather-display)** | An animated line-art weather character + conditions | [Open-Meteo](https://open-meteo.com) |

All three are housed in a shared 3D-printed round case — the SolidWorks parts and
STLs live in [`/hardware-cad`](hardware-cad).

---

## ✈️ Plane Radar

![Plane Radar display](assets/radar.gif)

A circular **ADS-B radar** centered on your location, drawn like a classic sonar
scope: subdued green rings + crosshairs, **N / S / E / W** at the bezel, a range
label on the east spoke, and a sweep arm (one revolution every 6 s) with a
trailing glow. Live aircraft from [adsb.fi](https://opendata.adsb.fi/) are
fetched on a background FreeRTOS task (~3–5 s) and painted as the sweep passes,
then **fade over the ~270° behind the arm** so recent contacts stay readable.

- **Aircraft symbols** are classified from the ADS-B type code — a top-down
  **F-22** silhouette for fighters, a **C-130** for cargo/tankers/bombers, and a
  simple heading triangle for civil traffic — each rotated to its real track.
- **Tags** next to every target show **type · ground speed (mph) · altitude**,
  placed toward the center so they never run off the round face.
- **Airports** in range are drawn as labeled squares (e.g. `IAD`, `DCA`).
- Traffic **beyond the outer ring** but still in fetch range shows as a small dot
  on the screen rim at the correct bearing — a direction cue, not a distance.
- **Range presets** (5 / 10 / 25 mi) cycle with the BOOT button and persist to
  flash; the ring labels switch between miles and km.

*The clip above simulates DC-area traffic with **IAD** (Dulles) and **DCA**
(Reagan National) marked, at the 25 mi range.*

→ Details, wiring, and build/flash steps: **[`radar-display/`](radar-display)**

---

## 🕐 Plane Clock

![Plane Clock display](assets/clock.gif)

A radar-style analog clock where **aircraft mark the time instead of hands**, each
flying tangentially (nose along its direction of travel) around its own orbit:

- **F-22 Raptor** — seconds (innermost orbit, smooth continuous sweep)
- **B-1 Lancer** — minutes (middle orbit)
- **B-2 Spirit** — hours (outer orbit)

The dial has concentric guide rings, 60 minute ticks (every 5th a longer/brighter
major tick), numerals at 12 / 3 / 6 / 9, and a bright center hub. Time comes from
**NTP over WiFi**, with timezone and daylight-saving handled by a POSIX `TZ`
string you set in `include/config.h`.

→ Details, wiring, and build/flash steps: **[`clock-display/`](clock-display)**

---

## 🌤️ Weather

![Weather display](assets/weather.gif)

A weather face with an **animated line-art character** chosen from the WMO weather
code — each with its own personality:

- **Clear** → a sun in **sunglasses** with a big grin and shimmering rays
- **Snow** → a **shivering** cloud with drifting flakes and a wide-eyed "brrr"
- **Thunderstorm** → an **angry** cloud with a flashing bolt
- **Rain / Drizzle** → a **sad** cloud with droopy eyes and falling drops
- *(also: partly cloudy, cloudy, fog)*

Around the character it shows the **current temperature** (large, right), today's
**humidity** (top), and the day's **high / low** (bottom corners). Data comes from
[Open-Meteo](https://open-meteo.com) (free, **no API key**) over HTTPS on a
background task, parsed with an ArduinoJson field filter and composited into a
single off-screen sprite for flicker-free animation.

*The clip above cycles sunny → snowy → thunderstorm → rain, with the readouts set
to a realistic day for each condition.*

→ Details, wiring, and build/flash steps: **[`weather-display/`](weather-display)**

---

## Hardware

All three displays use identical, inexpensive parts:

| Signal | ESP32-C3 Super Mini |
|--------|---------------------|
| VCC | 3V3 |
| GND | GND |
| RST | GPIO0 |
| CS  | GPIO1 |
| DC  | GPIO10 |
| SDA (MOSI) | GPIO3 |
| SCL (SCLK) | GPIO4 |

SPI at 40 MHz; the GC9A01 panel uses **invert + BGR** for correct green-on-black
color. Power each board from a solid 5 V source to absorb WiFi current spikes.

> **ESP32-C3 Super Mini WiFi note:** these boards have a known antenna/crystal PCB
> quirk that makes WiFi flaky. Every display applies the same proven fixes —
> reduce TX power to `WIFI_POWER_8_5dBm` immediately after `WiFi.begin()`, disable
> modem sleep, and configure a **static IP** before `begin()`. The C3 is 2.4 GHz
> only and cannot join 5 GHz SSIDs. On the router side, lock the 2.4 GHz radio to a
> single channel (1, 6, or 11) at 20 MHz width.

The 3D-printed case (round body + back, plus reference models for the board and
panel) is in [`/hardware-cad`](hardware-cad) as SolidWorks parts/assemblies and
ready-to-print STLs.

## Toolchain

Each display is a self-contained **PlatformIO + Arduino + LovyanGFX** project
(weather and radar also use **ArduinoJson**). Build and flash from its own
directory, e.g.:

```bash
cd clock-display
pio run -e clockmini -t upload --upload-port COMx
```

The ESP32-C3 native USB port re-enumerates on reset. If an upload stalls, force
download mode: **hold BOOT, tap RST, release BOOT**, re-flash, then tap RST to run.

Before flashing, open each project's `include/config.h` and fill in the values
marked `TODO` (WiFi SSID/password, static IP, and location/timezone as
appropriate).

## Repository layout

```
radar-display/    ADS-B plane radar firmware
clock-display/    Plane-hands analog clock firmware
weather-display/  Animated weather face firmware
hardware-cad/     Shared 3D-printed case (SolidWorks + STL)
assets/           Display preview GIFs used in this README
```

## License

MIT — see [LICENSE](LICENSE) and each display's own `LICENSE`.
