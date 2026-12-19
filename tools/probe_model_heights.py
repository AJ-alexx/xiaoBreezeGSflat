"""One-off probe: which height above sea level does the 10 m model wind refer to?

Public sample coordinates only. Compares single-model Open-Meteo answers with
the original DWD fields (terrain HSURF, U_10M/V_10M) of the same grid cell.
"""
import bz2
import json
import math
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

import eccodes

SITES = [("Wallberg", 47.6645, 11.7965, 1620), ("Brauneck", 47.6630, 11.5230, 1540),
         ("Hesselberg", 49.0680, 10.5270, 680), ("Wasserkuppe", 50.4980, 9.9380, 940),
         ("Neubuerg", 49.8330, 11.4170, 580), ("Flachland", 52.5000, 13.4000, 40)]
LEVELS = (1000, 975, 950, 925, 900, 850, 800, 700, 600, 500, 400, 300, 250)
HOURLY = ("temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,"
          "wind_direction_10m,is_day,surface_pressure,pressure_msl," + ",".join(
              f"wind_speed_{l}hPa,wind_direction_{l}hPa,geopotential_height_{l}hPa" for l in LEVELS))
DWD = {"icon_d2": ("https://opendata.dwd.de/weather/nwp/icon-d2/grib/", "icon-d2_germany"),
       "icon_eu": ("https://opendata.dwd.de/weather/nwp/icon-eu/grib/", "icon-eu_europe")}
failures = []


def get(url, timeout=60):
    request = urllib.request.Request(url, headers={"User-Agent": "xiaoBreezeGSflat-probe"})
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                return response.read()
        except urllib.error.HTTPError:
            raise
        except Exception as error:  # noqa: BLE001
            if attempt == 3:
                raise
            print("retry after", error, flush=True)
            time.sleep(5)


def tree(url, depth, shown=[0]):
    try:
        names = re.findall(r'href="([^"]+)"', get(url).decode())
    except Exception as error:  # noqa: BLE001
        print(url, "not readable:", error)
        return
    names = [name for name in names if not name.startswith("..")]
    print(url, len(names), names[:60], flush=True)
    shown[0] += 1
    if depth:
        for name in [name for name in names if name.endswith("/")][-2:]:
            if shown[0] < 12:
                tree(url + name, depth - 1, shown)


def meteo(lat, lon, model, **extra):
    args = {"latitude": lat, "longitude": lon, "models": model, "hourly": HOURLY,
            "forecast_days": 3, "wind_speed_unit": "kmh", "timezone": "auto",
            "temperature_unit": "celsius", "precipitation_unit": "mm"}
    args.update(extra)
    body = get("https://api.open-meteo.com/v1/forecast?" + urllib.parse.urlencode(args))
    return json.loads(body), len(body)


def dwd_messages(model, run, field, pattern):
    base, _ = DWD[model]
    fields = re.findall(r'href="([^"/]+)/"', get(f"{base}{run}/").decode())
    folder = next((name for name in fields if name.lower() == field), None)
    if not folder:
        print(model, run, "has no", field, "among", " ".join(fields))
        return None, []
    field = folder
    listing = get(f"{base}{run}/{field}/").decode()
    names = sorted(set(re.findall(r'href="([^"]*regular-lat-lon[^"]*\.grib2\.bz2)"', listing)))
    names = [name for name in names if re.search(pattern, name)]
    if not names:
        return None, []
    data = bz2.decompress(get(f"{base}{run}/{field}/{names[0]}", 180))
    messages, offset = [], 0
    while offset < len(data):
        start = data.find(b"GRIB", offset)
        if start < 0:
            break
        size = int.from_bytes(data[start+8:start+16], "big")
        messages.append(eccodes.codes_new_from_message(data[start:start+size]))
        offset = start + size
    return names[0], messages


def nearest(message, lat, lon):
    point = eccodes.codes_grib_find_nearest(message, lat, lon)[0]
    return point["lat"], (point["lon"] + 180) % 360 - 180, point["value"]


def same(a, b):
    return a == b or (a is not None and b is not None and abs(a - b) < 0.051)


terrain = {}
if "--tree" in sys.argv:
    for model in ("icon-d2", "icon-eu"):
        base = f"https://opendata.dwd.de/weather/nwp/v1/m/{model}/p/"
        print(model, re.findall(r'href="([^"]+)"', get(base).decode()))
        for field in ("HSURF", "CLAT", "CLON", "U_10M", "FI", "PS"):
            shown = [0]
            tree(base + field + "/", 5, shown)
    sys.exit(0)

cells = {}
for name, lat, lon, launch in SITES:
    for model in DWD:
        print(f"\n=== {name} {lat},{lon} launch {launch} m, {model}")
        nan, size = meteo(lat, lon, model, elevation="nan")
        hours = nan["hourly"]
        print("single-model body bytes", size, "keys sample", sorted(hours)[:6])
        print("units", {key: nan["hourly_units"][key] for key in
                        ("wind_speed_10m", "wind_direction_10m", "wind_gusts_10m", "surface_pressure",
                         "wind_speed_850hPa", "wind_direction_850hPa", "geopotential_height_850hPa")})
        for key in HOURLY.split(","):
            if key not in hours or key not in nan["hourly_units"]:
                failures.append(f"{name} {model}: key {key} absent without model suffix")
        variants = {"nan": nan}
        for label, extra in (("nan+nearest", {"elevation": "nan", "cell_selection": "nearest"}),
                             ("launch", {"elevation": launch}), ("dem", {}),
                             ("launch+nearest", {"elevation": launch, "cell_selection": "nearest"})):
            variants[label], _ = meteo(lat, lon, model, **extra)
        if model not in terrain:
            for label, answer in variants.items():
                print(f"{label:15s} cell {answer['latitude']},{answer['longitude']} elevation {answer['elevation']}")
            continue
        gridLat, gridLon, gridHeight = nearest(terrain[model], lat, lon)
        print(f"DWD nearest cell {gridLat:.4f},{gridLon:.4f} HSURF {gridHeight:.1f} m")
        for label, answer in variants.items():
            cellLat, cellLon, cellHeight = nearest(terrain[model], answer["latitude"], answer["longitude"])
            away = math.hypot(cellLat - answer["latitude"], cellLon - answer["longitude"])
            wind = all(same(a, b) for key in ("wind_speed_10m", "wind_direction_10m", "wind_gusts_10m")
                       for a, b in zip(answer["hourly"][key], hours[key]))
            levels = all(same(a, b) for key in ("wind_speed_850hPa", "geopotential_height_850hPa",
                                                "wind_speed_700hPa", "geopotential_height_925hPa")
                         for a, b in zip(answer["hourly"][key], hours[key]))
            pressure = all(same(a, b) for a, b in
                           zip(answer["hourly"]["surface_pressure"], hours["surface_pressure"]))
            print(f"{label:15s} cell {answer['latitude']:.4f},{answer['longitude']:.4f} "
                  f"elevation {answer['elevation']} | DWD HSURF there {cellHeight:.1f} m "
                  f"(offset {away:.4f} deg) | 10 m wind same as nan: {wind}, levels same: {levels}, "
                  f"surface pressure same: {pressure}")
        cellLat, cellLon, cellHeight = nearest(terrain[model], nan["latitude"], nan["longitude"])
        if not math.isfinite(nan["elevation"]):
            failures.append(f"{name} {model}: elevation=nan answer has no finite elevation")
        elif abs(nan["elevation"] - cellHeight) > 1.0:
            failures.append(f"{name} {model}: elevation=nan reports {nan['elevation']} m, "
                            f"DWD HSURF of the reported cell is {cellHeight:.1f} m")
        cells[(name, model)] = (nan, lat, lon)
        # Physical cross-check: pressure at the reported height, from the levels.
        for hour in (12, 36):
            points = [(hours[f"geopotential_height_{l}hPa"][hour], l) for l in LEVELS]
            points = sorted((h, p) for h, p in points if h is not None)
            height = nan["elevation"]
            estimate = None
            for (h0, p0), (h1, p1) in zip(points, points[1:]):
                if h0 <= height <= h1 or (height < h0 and (h0, p0) == points[0]):
                    estimate = math.exp(math.log(p0) + (math.log(p1)-math.log(p0)) * (height-h0)/(h1-h0))
                    break
            print(f"hour {hour}: surface_pressure {hours['surface_pressure'][hour]} hPa, "
                  f"pressure at reported height from levels {estimate and round(estimate, 1)} hPa")

# Combined request as the firmware sends it today, for comparison.
both, _ = meteo(47.6645, 11.7965, "icon_d2,icon_eu", elevation="nan")
print("\ncombined elevation=nan:", both["latitude"], both["longitude"], both["elevation"],
      "suffix keys:", "wind_speed_10m_icon_d2" in both["hourly"], "wind_speed_10m_icon_eu" in both["hourly"])

# Does the 10 m series belong to that DWD cell? Compare with U_10M/V_10M.
print("\n=== 10 m wind against the original DWD cell values")
for model, step in (("icon_d2", "006"), ("icon_eu", "006")) if terrain else ():
    matched = False
    for run in ("00", "03", "06", "09", "12", "15", "18", "21"):
        try:
            _, u = dwd_messages(model, run, "u_10m", rf"single-level_\d{{10}}_{step}_(2d_)?u_10m|_{step}_U_10M")
            _, v = dwd_messages(model, run, "v_10m", rf"single-level_\d{{10}}_{step}_(2d_)?v_10m|_{step}_V_10M")
            _, fi = dwd_messages(model, run, "fi", rf"pressure-level_\d{{10}}_{step}_850_")
        except Exception as error:  # noqa: BLE001
            print(model, run, "not readable:", error)
            continue
        if not u or not v:
            continue
        date = eccodes.codes_get(u[0], "validityDate")
        clock = eccodes.codes_get(u[0], "validityTime")
        runDate = eccodes.codes_get(u[0], "dataDate")
        stamp = f"{date//10000:04d}-{date//100%100:02d}-{date%100:02d}T{clock//100:02d}:00"
        good = total = 0
        for (name, cellModel), (answer, lat, lon) in cells.items():
            if cellModel != model:
                continue
            utc, _ = meteo(lat, lon, model, elevation="nan", timezone="GMT")
            if stamp not in utc["hourly"]["time"]:
                continue
            index = utc["hourly"]["time"].index(stamp)
            _, _, uu = nearest(u[0], utc["latitude"], utc["longitude"])
            _, _, vv = nearest(v[0], utc["latitude"], utc["longitude"])
            speed = math.hypot(uu, vv) * 3.6
            direction = (math.degrees(math.atan2(-uu, -vv)) + 360) % 360
            height = fi and nearest(fi[0], utc["latitude"], utc["longitude"])[2] / 9.80665
            total += 1
            api = utc["hourly"]["wind_speed_10m"][index]
            ok = api is not None and abs(api - speed) < 0.2
            good += ok
            print(f"{model} run {runDate} {run} valid {stamp} {name}: DWD {speed:.1f} km/h {direction:.0f} deg, "
                  f"API {api} km/h {utc['hourly']['wind_direction_10m'][index]} deg, match {ok}; "
                  f"850 hPa height DWD {height and round(height, 1)} m API "
                  f"{utc['hourly']['geopotential_height_850hPa'][index]} m")
        if total and good == total:
            matched = True
            print(model, "run", run, "matches the API at every sample cell")
            break
    if not matched and model in terrain:
        failures.append(f"{model}: no DWD run reproduces the API's 10 m wind at the reported cells")

print("\nFAILURES:" if failures else "\nALL CHECKS PASSED")
for failure in failures:
    print(" -", failure)
sys.exit(1 if failures else 0)
