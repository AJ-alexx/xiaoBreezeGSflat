"""One-off probe: which height above sea level does the 10 m model wind refer to?

Public sample coordinates only. Compares single-model Open-Meteo answers with
the original DWD fields (terrain HSURF, U_10M/V_10M, surface pressure PS and
the 850 hPa geopotential FI) of the grid cell the answer names.
"""
import datetime
import json
import math
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

import eccodes
import numpy

SITES = [("Wallberg", 47.6645, 11.7965, 1620), ("Brauneck", 47.6630, 11.5230, 1540),
         ("Hesselberg", 49.0680, 10.5270, 680), ("Wasserkuppe", 50.4980, 9.9380, 940),
         ("Neubuerg", 49.8330, 11.4170, 580), ("Flachland", 52.5000, 13.4000, 40)]
LEVELS = (1000, 975, 950, 925, 900, 850, 800, 700, 600, 500, 400, 300, 250)
HOURLY = ("temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,"
          "wind_direction_10m,is_day,surface_pressure,pressure_msl," + ",".join(
              f"wind_speed_{l}hPa,wind_direction_{l}hPa,geopotential_height_{l}hPa" for l in LEVELS))
DWD = {"icon_d2": "https://opendata.dwd.de/weather/nwp/v1/m/icon-d2/p/",
       "icon_eu": "https://opendata.dwd.de/weather/nwp/v1/m/icon-eu/p/"}
failures = []


def get(url, timeout=120):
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


def meteo(lat, lon, model, **extra):
    args = {"latitude": lat, "longitude": lon, "models": model, "hourly": HOURLY,
            "forecast_days": 3, "wind_speed_unit": "kmh", "timezone": "auto",
            "temperature_unit": "celsius", "precipitation_unit": "mm"}
    args.update(extra)
    time.sleep(0.3)
    body = get("https://api.open-meteo.com/v1/forecast?" + urllib.parse.urlencode(args))
    return json.loads(body), len(body)


def runs(model, field):
    names = re.findall(r'href="([^"]+)/"', get(f"{DWD[model]}{field}/r/").decode())
    return sorted((name for name in names if name[:2] == "20"), reverse=True)


def field(model, name, run, step=0):
    data = get(f"{DWD[model]}{name}/r/{run}/s/PT{step:03d}H00M.grib2", 300)
    message = eccodes.codes_new_from_message(data)
    values = eccodes.codes_get_values(message)
    eccodes.codes_release(message)
    return values


def same(a, b, tolerance=0.051):
    return a == b or (a is not None and b is not None and abs(a - b) < tolerance)


grid = {}
for model in DWD:
    try:
        run = runs(model, "HSURF")[0]
        lat, lon, height = (field(model, name, run) for name in ("CLAT", "CLON", "HSURF"))
        if abs(lat).max() < 2:
            lat, lon = numpy.degrees(lat), numpy.degrees(lon)
        grid[model] = (lat, (lon + 180) % 360 - 180, height)
        print(model, "DWD terrain of run", urllib.parse.unquote(run), "cells", len(height),
              "lat", lat.min(), lat.max(), "lon", lon.min(), lon.max(), flush=True)
    except Exception as error:  # noqa: BLE001
        failures.append(f"No DWD terrain for {model}: {error}")


def cell(model, lat, lon):
    lats, lons, _ = grid[model]
    distance = (lats - lat) ** 2 + ((lons - lon) * math.cos(math.radians(lat))) ** 2
    index = int(distance.argmin())
    return index, math.sqrt(distance[index]) * 111.2


answers = {}
for name, lat, lon, launch in SITES:
    for model in DWD:
        print(f"\n=== {name} {lat},{lon} launch {launch} m, {model}", flush=True)
        nan, size = meteo(lat, lon, model, elevation="nan")
        hours = nan["hourly"]
        print("single-model body bytes", size, "hours", len(hours["time"]),
              "utc offset", nan["utc_offset_seconds"])
        print("units", {key: nan["hourly_units"].get(key) for key in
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
        for label, answer in variants.items():
            wind = all(same(a, b) for key in ("wind_speed_10m", "wind_direction_10m", "wind_gusts_10m")
                       for a, b in zip(answer["hourly"][key], hours[key]))
            levels = all(same(a, b) for key in ("wind_speed_850hPa", "geopotential_height_850hPa",
                                                "wind_speed_700hPa", "geopotential_height_925hPa")
                         for a, b in zip(answer["hourly"][key], hours[key]))
            pressure = all(same(a, b) for a, b in
                           zip(answer["hourly"]["surface_pressure"], hours["surface_pressure"]))
            text = (f"{label:15s} cell {answer['latitude']:.5f},{answer['longitude']:.5f} "
                    f"elevation {answer['elevation']} | same as nan: 10 m wind {wind}, "
                    f"levels {levels}, surface pressure {pressure}")
            if model in grid:
                index, away = cell(model, answer["latitude"], answer["longitude"])
                text += f" | DWD cell {away*1000:.0f} m away, HSURF {grid[model][2][index]:.1f} m"
            print(text)
        if model in grid:
            index, away = cell(model, nan["latitude"], nan["longitude"])
            nearest, _ = cell(model, lat, lon)
            print("elevation=nan cell is the DWD cell nearest to the site:", index == nearest)
            if away > 0.3:
                failures.append(f"{name} {model}: reported cell is {away:.2f} km from any DWD cell")
            if not math.isfinite(nan["elevation"]) or abs(nan["elevation"] - grid[model][2][index]) > 1.0:
                failures.append(f"{name} {model}: elevation=nan reports {nan['elevation']} m, "
                                f"DWD HSURF of the reported cell is {grid[model][2][index]:.1f} m")
        answers[(name, model)] = (lat, lon)
        sample = [(hours["time"][h], hours["wind_speed_10m"][h], hours["wind_direction_10m"][h],
                   hours["surface_pressure"][h], hours["geopotential_height_925hPa"][h],
                   hours["wind_speed_925hPa"][h], hours["geopotential_height_850hPa"][h]) for h in (12, 36, 60)]
        print("sample (time, v10, d10, ps, z925, v925, z850):", sample)
        print("valid hours: 10 m", sum(v is not None for v in hours["wind_speed_10m"]),
              "850 hPa", sum(v is not None for v in hours["wind_speed_850hPa"]),
              "surface pressure", sum(v is not None for v in hours["surface_pressure"]))

both, _ = meteo(47.6645, 11.7965, "icon_d2,icon_eu", elevation="nan")
print("\ncombined elevation=nan:", both["latitude"], both["longitude"], both["elevation"],
      "suffix keys:", "wind_speed_10m_icon_d2" in both["hourly"], "wind_speed_10m_icon_eu" in both["hourly"])

print("\n=== API series against the original DWD values of the reported cell", flush=True)
for model in grid:
    matched = False
    for run in runs(model, "U_10M")[:4]:
        started = datetime.datetime.strptime(urllib.parse.unquote(run), "%Y-%m-%dT%H:%M")
        step = 6
        stamp = (started + datetime.timedelta(hours=step)).strftime("%Y-%m-%dT%H:00")
        try:
            u, v, ps = (field(model, name, run, step) for name in ("U_10M", "V_10M", "PS"))
            data = get(f"{DWD[model]}FI/lvt1/100/lv1/85000/r/{run}/s/PT{step:03d}H00M.grib2", 300)
            message = eccodes.codes_new_from_message(data)
            fi = eccodes.codes_get_values(message)
        except Exception as error:  # noqa: BLE001
            print(model, urllib.parse.unquote(run), "not readable:", error)
            continue
        good = total = 0
        for (name, answerModel), (lat, lon) in answers.items():
            if answerModel != model:
                continue
            utc, _ = meteo(lat, lon, model, elevation="nan", timezone="GMT")
            if stamp not in utc["hourly"]["time"]:
                print(model, name, stamp, "outside the API time axis")
                continue
            hour = utc["hourly"]["time"].index(stamp)
            index, _ = cell(model, utc["latitude"], utc["longitude"])
            speed = math.hypot(u[index], v[index]) * 3.6
            direction = (math.degrees(math.atan2(-u[index], -v[index])) + 360) % 360
            api = utc["hourly"]["wind_speed_10m"][hour]
            apiDirection = utc["hourly"]["wind_direction_10m"][hour]
            ok = api is not None and abs(api - speed) < 0.45
            total += 1
            good += ok
            print(f"{model} run {urllib.parse.unquote(run)} valid {stamp} {name}: 10 m DWD {speed:.1f} km/h "
                  f"{direction:.0f} deg, API {api} km/h {apiDirection} deg, match {ok} | PS DWD "
                  f"{ps[index]/100:.1f} hPa, API {utc['hourly']['surface_pressure'][hour]} hPa | "
                  f"850 hPa height DWD {fi[index]/9.80665:.1f} m, API "
                  f"{utc['hourly']['geopotential_height_850hPa'][hour]} m")
        if total and good == total:
            matched = True
            print(model, "run", urllib.parse.unquote(run), "reproduces the API at every sample cell")
            break
    if not matched:
        failures.append(f"{model}: no DWD run reproduces the API's 10 m wind at the reported cells")

print("\nFAILURES:" if failures else "\nALL CHECKS PASSED")
for failure in failures:
    print(" -", failure)
sys.exit(1 if failures else 0)
