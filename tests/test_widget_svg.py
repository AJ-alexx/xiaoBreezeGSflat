import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class WidgetSvgTest(unittest.TestCase):
    def test_widget_text_palette_and_resource_limits(self):
        source = Path(os.environ.get("LUNASVG_SOURCE_DIR", ROOT / "host-deps/LunaSVG"))
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory) / "build"
            subprocess.run(
                ["cmake", "-S", str(source), "-B", str(build),
                 "-DCMAKE_BUILD_TYPE=Release", "-DLUNASVG_BUILD_EXAMPLES=OFF",
                 "-DLUNASVG_DISABLE_LOAD_SYSTEM_FONTS=ON",
                 "-DPLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD=ON"],
                check=True, stdout=subprocess.DEVNULL,
            )
            subprocess.run(["cmake", "--build", str(build), "-j2"],
                           check=True, stdout=subprocess.DEVNULL)
            executable = Path(directory) / "widget_svg_test"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 "-I", str(source / "include"),
                 "-I", str(ROOT / "components/widget_svg"),
                 str(ROOT / "tests/widget_svg_test.cpp"),
                 str(ROOT / "components/widget_svg/widget_svg.cpp"),
                 str(build / "liblunasvg.a"), str(build / "plutovg/libplutovg.a"),
                 "-lpthread", "-o", str(executable)], check=True,
            )
            subprocess.run([str(executable), str(ROOT / "components/widget_svg/fonts")],
                           check=True)


if __name__ == "__main__":
    unittest.main()
