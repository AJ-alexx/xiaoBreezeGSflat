import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class NtfyModelTest(unittest.TestCase):
    def test_commands_lifetime_and_display_switching(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "ntfy"
            subprocess.run([
                "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "components/bdgs/display"),
                str(ROOT / "tests/ntfy_model_test.cpp"),
                str(ROOT / "components/bdgs/display/ntfy_model.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)
