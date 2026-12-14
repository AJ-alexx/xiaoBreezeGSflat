"""Verify the production parser against public sample coordinates, not user data."""
import json
import argparse
import subprocess
import sys
import tempfile
import urllib.request
from urllib.parse import parse_qs, urlsplit
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from test_forecast import build_parser

parser = argparse.ArgumentParser()
parser.add_argument("--save", type=Path, help="Save the public-coordinate sample for inspection")
arguments = parser.parse_args()

with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    binary = directory / "forecast"
    build_parser(binary)
    request = json.loads(subprocess.check_output([str(binary), "--request"]))
    with urllib.request.urlopen(request["url"], timeout=30) as response:
        body = response.read(request["max_body"]+1)
    assert len(body) <= request["max_body"], "Forecast exceeds the firmware's body limit"
    sample = json.loads(body)
    if arguments.save:
        arguments.save.parent.mkdir(parents=True, exist_ok=True)
        arguments.save.write_bytes(body)
    fields = parse_qs(urlsplit(request["url"]).query)["hourly"][0].split(",")
    hours = sample["hourly"]
    for field in fields:
        keys = [field + "_" + model for model in ("icon_d2", "icon_eu")]
        assert all(key in hours for key in keys), f"Requested field absent: {field}"
        assert any(value is not None for key in keys for value in hours[key]), (
            f"No model supplies the requested field: {field}")
    path = directory / "response.json"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "live"], check=True)
    # Launch-site request: the hourly weather symbols need the weather code
    # and the day/night flag of the same public sample coordinates.
    request = json.loads(subprocess.check_output([str(binary), "--site-request"]))
    with urllib.request.urlopen(request["url"], timeout=30) as response:
        body = response.read(request["max_body"]+1)
    assert len(body) <= request["max_body"], "Site forecast exceeds the firmware's body limit"
    hours = json.loads(body)["hourly"]
    for field in ("weather_code", "is_day"):
        keys = [field + "_" + model for model in ("icon_d2", "icon_eu")]
        assert all(key in hours for key in keys), f"Requested field absent: {field}"
        assert any(value is not None for key in keys for value in hours[key]), (
            f"No model supplies the requested field: {field}")
    assert all(value in (0, 1, None) for model in ("icon_d2", "icon_eu")
               for value in hours["is_day_" + model]), "Unexpected day/night value"
    path.write_bytes(body)
    subprocess.run([str(binary), str(path), "site_live"], check=True)
