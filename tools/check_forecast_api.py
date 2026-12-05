"""Verify the production parser against public sample coordinates, not user data."""
import json
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from test_forecast import build_parser

URL = (
    "https://api.open-meteo.com/v1/forecast?latitude=48.14&longitude=11.58"
    "&hourly=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m"
    "&models=icon_d2,icon_eu&forecast_days=3&timezone=auto"
    "&wind_speed_unit=kmh&temperature_unit=celsius&precipitation_unit=mm"
)

with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    binary = directory / "forecast"
    build_parser(binary)
    with urllib.request.urlopen(URL, timeout=30) as response:
        body = response.read(65537)
    assert len(body) <= 65536, "Forecast exceeds the firmware's body limit"
    json.loads(body)
    path = directory / "response.json"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "live"], check=True)
