import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class MapDownloadTest(unittest.TestCase):
    def test_https_downloads_and_on_demand_map_lifecycle(self):
        source = (ROOT / "components/bdgs/display/maps.cpp").read_text()
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            code = source[source.index("namespace {"):]
            (directory / "map_download.inc").write_text(code)
            binary = directory / "map_download"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I", str(directory), "-I", str(ROOT / "components/bdgs/display"),
                str(ROOT / "tests/map_download_test.cpp"),
                str(ROOT / "components/bdgs/display/ogn_model.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=10)
