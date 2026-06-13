#!/usr/bin/env python3
"""ADS-B -> USB serial bridge for the Plane Radar (serial-feed dev mode).

Fetches live aircraft from opendata.adsb.fi around the radar center and streams
them to the ESP32 over the USB serial port as compact CSV frames. Pairs with the
firmware built with -DUSE_SERIAL_FEED (PlatformIO env:serialfeed), which skips
WiFi and renders aircraft received on the serial port.

Frame format (one line per refresh, '\\n' terminated), records joined by ';':
    lat,lon,nose_deg,track_deg,gs_knots,type,alt
e.g.  38.91,-77.10,270,268,431,B738,35000 ft;38.80,-77.25,90,92,210,C172,4500 ft

Usage (pass YOUR location with --lat/--lon):
    python adsb_serial_bridge.py --port COM3 --lat <YOUR_LAT> --lon <YOUR_LON>
    python adsb_serial_bridge.py --port COM3 --lat 40.7128 --lon -74.0060 --dist 50

Requires pyserial (bundled with PlatformIO's Python):
    C:\\Users\\<you>\\.platformio\\penv\\Scripts\\python.exe adsb_serial_bridge.py --port COM3
"""

import argparse
import json
import sys
import time
import urllib.request

try:
    import serial  # pyserial
except ImportError:
    sys.exit("pyserial not found. Run with PlatformIO's python, or: pip install pyserial")

API = "https://opendata.adsb.fi/api/v3/lat/{lat}/lon/{lon}/dist/{dist}"
MAX_AIRCRAFT = 64  # firmware kMaxAircraft

_DEMO_START = time.time()


def demo_frame(lat0, lon0):
    """Synthetic traffic for --demo: an F-22 flying north and a C-130 flying east,
    each looping across the radar face so the military silhouettes are visible."""
    t = time.time() - _DEMO_START
    # Fighter: south -> north along the center meridian (~22 s loop), nose north.
    fr = (t % 22.0) / 22.0
    f_lat = lat0 - 0.08 + 0.16 * fr
    fighter = f"{f_lat:.5f},{lon0:.5f},360,360,450,F22,28000 ft"
    # Cargo: west -> east along the center parallel (~30 s loop), nose east.
    cr = (t % 30.0) / 30.0
    c_lon = lon0 - 0.11 + 0.22 * cr
    cargo = f"{lat0:.5f},{c_lon:.5f},90,90,300,C130,18000 ft"
    return f"{fighter};{cargo}"


def pick(ac, keys):
    for k in keys:
        v = ac.get(k)
        if isinstance(v, (int, float)):
            return float(v)
    return 0.0


def fmt_alt(ac):
    a = ac.get("alt_baro")
    if a == "ground":
        return "GND"
    if isinstance(a, (int, float)):
        return f"{int(round(a))} ft"
    g = ac.get("alt_geom")
    if isinstance(g, (int, float)):
        return f"{int(round(g))} ft"
    return "?"


def build_frame(data, show_ground):
    recs = []
    for ac in data.get("ac", []) or []:
        if "lat" not in ac or "lon" not in ac:
            continue
        if ac.get("alt_baro") == "ground" and not show_ground:
            continue
        nose = pick(ac, ["true_heading", "mag_heading", "track", "dir"])
        track = pick(ac, ["track", "true_heading", "mag_heading", "dir"])
        gs = pick(ac, ["gs", "tas", "ias"])
        # ICAO type code has no commas/semicolons; fall back to "?" so the field
        # count stays fixed and the firmware classifies it as civilian.
        t = (ac.get("t") or "?").strip().replace(",", "").replace(";", "") or "?"
        recs.append(
            f"{ac['lat']:.5f},{ac['lon']:.5f},{nose:.0f},{track:.0f},{gs:.0f},{t},{fmt_alt(ac)}"
        )
        if len(recs) >= MAX_AIRCRAFT:
            break
    return ";".join(recs)


def fetch(lat, lon, dist):
    url = API.format(lat=lat, lon=lon, dist=dist)
    req = urllib.request.Request(url, headers={"User-Agent": "plane-radar-bridge"})
    with urllib.request.urlopen(req, timeout=10) as resp:
        return json.load(resp)


def main():
    p = argparse.ArgumentParser(description="ADS-B to USB serial bridge")
    p.add_argument("--port", required=True, help="serial port, e.g. COM3")
    p.add_argument("--baud", type=int, default=115200)
    # Pass your own coordinates; defaults are 0,0 (Gulf of Guinea) on purpose so
    # you notice if you forget. Should match kDefaultRadarLat/Lon in config.h.
    p.add_argument("--lat", type=float, default=0.0, help="radar center lat (SET THIS)")
    p.add_argument("--lon", type=float, default=0.0, help="radar center lon (SET THIS)")
    p.add_argument("--dist", type=int, default=50, help="fetch radius (nautical miles)")
    p.add_argument("--interval", type=float, default=3.0, help="seconds between fetches")
    p.add_argument("--show-ground", action="store_true", help="include grounded aircraft")
    p.add_argument("--demo", action="store_true",
                   help="inject one F-22 and one C-130 crossing the screen")
    args = p.parse_args()

    # Open without toggling DTR/RTS so we don't reset the ESP32 on connect.
    ser = serial.Serial()
    ser.port = args.port
    ser.baudrate = args.baud
    ser.dtr = False
    ser.rts = False
    ser.timeout = 1
    ser.open()
    print(f"Opened {args.port} @ {args.baud}. Center {args.lat},{args.lon} dist {args.dist} nm.")
    print("Streaming aircraft. Ctrl+C to stop.")

    try:
        while True:
            t0 = time.time()
            try:
                data = fetch(args.lat, args.lon, args.dist)
                frame = build_frame(data, args.show_ground)
                if args.demo:
                    # Prepend so the demo aircraft survive the firmware's 64 cap.
                    demo = demo_frame(args.lat, args.lon)
                    frame = demo + (";" + frame if frame else "")
                ser.write((frame + "\n").encode("ascii", "ignore"))
                ser.flush()
                count = frame.count(";") + 1 if frame else 0
                print(f"sent {count:2d} aircraft ({len(frame)+1} bytes)")
            except Exception as e:  # noqa: BLE001 - keep the bridge running
                print(f"fetch/send error: {e}")
            # Honor the public API's ~1 req/s limit.
            sleep = args.interval - (time.time() - t0)
            if sleep > 0:
                time.sleep(sleep)
    except KeyboardInterrupt:
        print("\nStopping.")
    finally:
        ser.close()


if __name__ == "__main__":
    main()
