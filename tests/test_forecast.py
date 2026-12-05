import copy
import datetime
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


def build_parser(output):
    headers = Path(os.environ.get(
        "ARDUINOJSON_INCLUDE_DIR", ROOT / "host-deps/ArduinoJson/src"))
    subprocess.run([
        "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
        "-I", str(DISPLAY), "-I", str(headers),
        str(ROOT / "tests/forecast_json_test.cpp"),
        str(DISPLAY / "forecast_json.cpp"), str(DISPLAY / "forecast_model.cpp"),
        "-o", str(output),
    ], check=True)


class ForecastTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.directory = Path(cls.temp.name)
        cls.binary = cls.directory / "forecast"
        build_parser(cls.binary)
        start = datetime.datetime(2023, 11, 14)
        times = [(start + datetime.timedelta(hours=i)).isoformat(timespec="minutes")
                 for i in range(72)]
        cls.fixture = {"utc_offset_seconds": 0, "hourly": {"time": times}, "hourly_units": {}}
        fields = ["temperature_2m", "precipitation", "weather_code",
                  "wind_speed_10m", "wind_gusts_10m", "wind_direction_10m"]
        units = ["\u00b0C", "mm", "wmo code", "km/h", "km/h", "\u00b0"]
        for model in ["d2", "eu"]:
            for field, unit in zip(fields, units):
                key = f"{field}_icon_{model}"
                cls.fixture["hourly_units"][key] = unit
                values = []
                for hour in range(72):
                    value = {"temperature_2m": (5 if model == "d2" else 20) + hour // 24,
                             "precipitation": 1 if model == "d2" else 2,
                             "weather_code": 2, "wind_speed_10m": 10,
                             "wind_gusts_10m": 20,
                             "wind_direction_10m": (hour % 24) * 15 if model == "d2" else 270}[field]
                    values.append(None if model == "d2" and hour >= 48 else value)
                cls.fixture["hourly"][key] = values

    def check_fixture(self, data, mode):
        path = self.directory / "response.json"
        path.write_text(json.dumps(data))
        subprocess.run([str(self.binary), str(path), mode], check=True)

    def test_d2_then_eu_and_midnight_rollover(self):
        self.check_fixture(self.fixture, "full")

    def extended_fixture(self):
        data = copy.deepcopy(self.fixture)
        data["elevation"] = 500
        levels = [1000, 975, 950, 925, 900, 850, 800, 700, 600]
        heights = [100, 300, 500, 750, 1000, 1600, 2200, 3400, 4700]
        differences = [0, 0, 0, -1, -2, 1, 3, 5, 8]
        extra = {"dew_point_2m": ("°C", 0), "visibility": ("m", None),
                 "sensible_heat_flux": ("W/m²", -150), "surface_pressure": ("hPa", 950),
                 "is_day": ("", 1), "wind_speed_850hPa": ("km/h", 25),
                 "wind_direction_850hPa": ("°", 270),
                 "cloud_cover_low": ("%", 25), "cloud_cover_mid": ("%", 50),
                 "cloud_cover_high": ("%", 75)}
        for model in ["d2", "eu"]:
            for field, (unit, value) in extra.items():
                key = f"{field}_icon_{model}"
                data["hourly_units"][key] = unit
                data["hourly"][key] = [value] * 72
            data["hourly"][f"is_day_icon_{model}"] = [int(8 <= h % 24 <= 18) for h in range(72)]
            for level, height, difference in zip(levels, heights, differences):
                tkey = f"temperature_{level}hPa_icon_{model}"
                zkey = f"geopotential_height_{level}hPa_icon_{model}"
                data["hourly_units"].update({tkey: "°C", zkey: "m"})
                data["hourly"][zkey] = [height] * 72
                data["hourly"][tkey] = [
                    (((5 if model == "d2" else 20) + h // 24 + 273.15) *
                     (1000 / 950) ** 0.286 + difference) * (level / 1000) ** 0.286 - 273.15
                    for h in range(72)]
        data["hourly"]["visibility_icon_eu"] = [6000 if h % 24 == 8 else None for h in range(72)]
        data["hourly_units"]["visibility_gfs_seamless"] = "m"
        data["hourly"]["visibility_gfs_seamless"] = [
            1500 if h % 24 == 12 else 0 if h % 24 == 18 else 7500 for h in range(72)]
        return data

    def test_dry_parcel_crossing_units_missing_profile_and_stable_conditions(self):
        subprocess.run([str(self.binary), "--thermal"], check=True)

    def test_extended_forecast_and_visibility_fallback(self):
        self.check_fixture(self.extended_fixture(), "extras")

    def test_thermal_fallback_keeps_a_complete_eu_profile(self):
        data = self.extended_fixture()
        data["hourly"]["temperature_850hPa_icon_d2"] = [None] * 72
        self.check_fixture(data, "thermal_eu")

    def test_missing_heat_or_profile_remains_unavailable(self):
        for field in ["sensible_heat_flux", "temperature_850hPa"]:
            data = self.extended_fixture()
            for model in ["d2", "eu"]:
                data["hourly"][f"{field}_icon_{model}"] = [None] * 72
            self.check_fixture(data, "missing_thermal")

    def test_downward_icon_heat_and_no_daylight_are_distinct_from_missing_data(self):
        data = self.extended_fixture()
        for model in ["d2", "eu"]:
            data["hourly"][f"sensible_heat_flux_icon_{model}"] = [10] * 72
        self.check_fixture(data, "no_heat")
        for model in ["d2", "eu"]:
            data["hourly"][f"is_day_icon_{model}"] = [0] * 72
        self.check_fixture(data, "no_daylight")

    def test_missing_cloud_layer_is_not_cloudlessness(self):
        data = self.extended_fixture()
        for model in ["d2", "eu"]:
            data["hourly"][f"cloud_cover_high_icon_{model}"] = [None] * 72
        self.check_fixture(data, "missing_cloud")

    def test_cloud_fallback_chooses_the_more_complete_model_without_mixing_layers(self):
        data = self.extended_fixture()
        data["hourly"]["cloud_cover_mid_icon_d2"] = [None] * 72
        for model in ["d2", "eu"]:
            data["hourly"][f"cloud_cover_high_icon_{model}"] = [None] * 72
        data["hourly"]["cloud_cover_low_icon_eu"] = [100] * 72
        data["hourly"]["cloud_cover_mid_icon_eu"] = [0] * 72
        self.check_fixture(data, "cloud_eu")

    def test_rejects_wrong_profile_visibility_and_heat_units(self):
        for key, unit in [("visibility_gfs_seamless", "km"),
                          ("sensible_heat_flux_icon_d2", "W"),
                          ("geopotential_height_850hPa_icon_eu", "ft")]:
            data = self.extended_fixture()
            data["hourly_units"][key] = unit
            self.check_fixture(data, "invalid")

    def test_missing_d2_hour_falls_back_to_complete_eu_hour(self):
        data = copy.deepcopy(self.fixture)
        data["hourly"]["temperature_2m_icon_d2"][12] = None
        data["hourly"]["weather_code_icon_eu"][12] = 95
        self.check_fixture(data, "mixed")

    def test_missing_both_models_does_not_invent_zero_values(self):
        data = copy.deepcopy(self.fixture)
        for model in ["d2", "eu"]:
            data["hourly"][f"temperature_2m_icon_{model}"][0] = None
        self.check_fixture(data, "partial")

    def test_wind_direction_uses_local_hours_and_same_model_speed(self):
        data = copy.deepcopy(self.fixture)
        data["utc_offset_seconds"] = 3600
        data["hourly"]["wind_direction_10m_icon_d2"][8] = 360
        data["hourly"]["wind_direction_10m_icon_d2"][12] = None
        data["hourly"]["wind_speed_10m_icon_eu"][12] = 35
        data["hourly"]["wind_gusts_10m_icon_eu"][12] = 50
        data["hourly"]["wind_direction_10m_icon_d2"][18] = 359
        self.check_fixture(data, "wind")

    def test_missing_or_invalid_directions_do_not_invent_north_or_drop_weather(self):
        for invalid in [None, -1, 361]:
            with self.subTest(direction=invalid):
                data = copy.deepcopy(self.fixture)
                for model in ["d2", "eu"]:
                    data["hourly"][f"wind_direction_10m_icon_{model}"][8] = invalid
                self.check_fixture(data, "missing_wind")

    def test_distinct_weather_at_morning_midday_and_evening(self):
        data = copy.deepcopy(self.fixture)
        for hour, code in [(8, 45), (12, 0), (18, 3)]:
            data["hourly"]["weather_code_icon_d2"][hour] = code
        self.check_fixture(data, "periods")

    def test_missing_period_does_not_copy_daily_weather_into_the_slot(self):
        data = copy.deepcopy(self.fixture)
        for model in ["d2", "eu"]:
            data["hourly"][f"temperature_2m_icon_{model}"][12] = None
        self.check_fixture(data, "missing_period")

    def test_rejects_bad_units_truncated_arrays_and_missing_models(self):
        for change in ["units", "truncated", "missing", "empty", "direction_units"]:
            with self.subTest(change=change):
                data = copy.deepcopy(self.fixture)
                if change == "units":
                    data["hourly_units"]["wind_speed_10m_icon_d2"] = "m/s"
                elif change == "truncated":
                    data["hourly"]["wind_gusts_10m_icon_eu"].pop()
                elif change == "missing":
                    del data["hourly"]["precipitation_icon_eu"]
                elif change == "direction_units":
                    data["hourly_units"]["wind_direction_10m_icon_d2"] = "rad"
                else:
                    for model in ["d2", "eu"]:
                        data["hourly"][f"temperature_2m_icon_{model}"] = [None] * 72
                self.check_fixture(data, "invalid")
