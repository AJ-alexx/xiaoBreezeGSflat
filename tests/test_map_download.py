import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class MapDownloadTest(unittest.TestCase):
    def test_https_cache_validation_and_bounded_downloads(self):
        source = (ROOT / "components/bdgs/display/maps.cpp").read_text()
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            code = source[source.index("constexpr int CACHE_TILES"):source.index("SemaphoreHandle_t mutex")]
            code += "\nuint32_t useCounter = 0;\n"
            code += source[source.index("struct Response {"):source.index("bool wanted(")]
            code += source[source.index("Tile* tileFor("):source.index("void runMaps(")]
            (directory / "map_download.inc").write_text(code)
            binary = directory / "map_download"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I", str(directory), str(ROOT / "tests/map_download_test.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True)
