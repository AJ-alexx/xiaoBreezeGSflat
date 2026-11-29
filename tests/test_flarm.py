import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class FampTest(unittest.TestCase):
    def test_reference_packets_and_receive_pipeline(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            (directory / "Arduino.h").write_text(r'''
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <string>
using String = std::string;
inline String operator+(const String& s, int n) { return s + std::to_string(n); }
''')
            main = (ROOT / "src/main.cpp").read_text()
            handler = main[main.index("void handle_flarm(){"):main.index("static void adsl_verbose_dump")]
            types = (ROOT / "src/types.cpp").read_text()
            store = types[types.index("template <typename T>\nint storeFanetData"):types.index("void print_fanet_packet_t4")]
            aprs = (ROOT / "src/aprs.cpp").read_text()
            details = aprs[aprs.index("uint8_t Aprs::getSenderDetails(bool OnlineTracking"):aprs.index("//String Aprs::getOrigin")]
            source = directory / "test.cpp"
            source.write_text(
                '#include <cassert>\n#include <cmath>\n'
                '#include "flarm.h"\n'
                + (ROOT / "tests/flarm_vectors.cpp").read_text()
                + store
                + (ROOT / "tests/flarm_receiver.cpp").read_text()
                + details + handler
                + '\nint main() { testVectors(); testReceiver(); }\n'
            )
            executable = directory / "test"
            subprocess.run(
                ["g++", "-std=c++11", "-Wall", "-Wextra",
                 "-fsanitize=undefined", "-fno-sanitize-recover=all",
                 "-I", str(directory), "-I", str(ROOT / "src"),
                 str(source), str(ROOT / "src/flarm.cpp"), str(ROOT / "src/manchester.cpp"),
                 "-o", str(executable)], check=True,
            )
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
