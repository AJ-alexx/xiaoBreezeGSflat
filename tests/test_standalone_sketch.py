import gzip
import importlib.util
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("build_sketch", ROOT / "tools/build_sketch.py")
BUILDER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILDER)


class StandaloneSketchTest(unittest.TestCase):
    def test_generated_sketch_matches_sources_and_needs_no_local_includes(self):
        text = BUILDER.render_sketch()
        self.assertEqual(BUILDER.OUTPUT.read_text(), text)
        local_includes = re.findall(r'^\s*#include "([^"]+)"', text, re.MULTILINE)
        self.assertTrue(all(not (ROOT / "src" / name).exists() for name in local_includes))
        self.assertNotIn('#include "web_assets.h"', text)
        self.assertNotIn("esp32FOTA", text)
        self.assertNotIn("esp_rom_spiflash_write", text)
        self.assertIn((ROOT / "LICENSE-FAMP.txt").read_text(), text)

    def test_embedded_gzip_assets_are_exact_upstream_web_files(self):
        header = BUILDER.web_header()
        for asset in (ROOT / "www").iterdir():
            if not asset.is_file():
                continue
            symbol = "web_" + re.sub(r"\W", "_", asset.name)
            match = re.search(rf"{symbol}\[\] PROGMEM = \{{(.*?)\}};", header, re.DOTALL)
            self.assertIsNotNone(match)
            data = bytes(int(byte, 16) for byte in re.findall(r"0x([0-9a-f]{2})", match[1]))
            self.assertEqual(gzip.decompress(data), asset.read_bytes())
        self.assertEqual(header, BUILDER.web_header())

    def test_embedded_web_installs_once_and_reports_failures(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "Arduino.h").write_text(r'''
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
using String = std::string;
struct SerialStub {
  int errors = 0;
  void println(const char*) { ++errors; }
  void printf(const char*, const char*) { ++errors; }
};
extern SerialStub Serial;
''')
            (directory / "LittleFS.h").write_text(r'''
#pragma once
#include "Arduino.h"
#include <map>
struct FsState {
  std::map<std::string, std::string> files;
  std::string failPath;
  bool mountOk = true, removeOk = true;
  int mounts = 0, writes = 0;
} state;
struct File {
  std::string path;
  bool valid = false;
  File() = default;
  File(std::string path, bool valid) : path(path), valid(valid) {}
  explicit operator bool() const { return valid; }
  String readString() const { return state.files.at(path); }
  size_t size() const { return state.files.at(path).size(); }
  size_t write(const uint8_t* data, size_t length) {
    ++state.writes;
    size_t written = path == state.failPath ? length / 2 : length;
    state.files[path].assign(reinterpret_cast<const char*>(data), written);
    return written;
  }
  size_t print(const char* text) {
    return write(reinterpret_cast<const uint8_t*>(text), strlen(text));
  }
  void close() {}
};
struct {
  bool exists(const char* path) { return state.files.count(path); }
  bool remove(const char* path) {
    if (!state.removeOk) return false;
    return state.files.erase(path) != 0;
  }
  bool begin(bool format) {
    ++state.mounts;
    return format && state.mountOk;
  }
  File open(const char* path, const char* mode) {
    bool valid = mode[0] == 'w' || state.files.count(path);
    if (mode[0] == 'w') state.files[path].clear();
    return File{path, valid};
  }
} LittleFS;
''')
            (directory / "esp_partition.h").write_text(r'''
#pragma once
#include <cstdint>
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 2;
struct esp_partition_t { uint32_t address, size; };
esp_partition_t partition{0x670000, 0x180000};
bool partitionPresent = true;
const esp_partition_t* esp_partition_find_first(int, int, const char*) {
  return partitionPresent ? &partition : nullptr;
}
''')
            (directory / "web_assets.h").write_text(r'''
#pragma once
static const char EMBEDDED_WEB_VERSION[] = "new-web-version";
struct EmbeddedWebAsset { const char* path; const char* plainPath; const uint8_t* data; size_t size; };
static const uint8_t indexData[] = {1, 2, 3, 4}, appData[] = {5, 6, 7};
static const EmbeddedWebAsset EMBEDDED_WEB_ASSETS[] = {
  {"/index.html.gz", "/index.html", indexData, sizeof(indexData)},
  {"/app.js.gz", "/app.js", appData, sizeof(appData)}
};
''')
            source = directory / "test.cpp"
            source.write_text(
                '#include <cassert>\n'
                f'#include "{ROOT / "src/embedded_web.cpp"}"\n'
                r'''
SerialStub Serial;
int main() {
  partitionPresent = false;
  assert(!installEmbeddedWeb() && state.mounts == 0);
  partitionPresent = true;
  partition.address = 0x100000;
  assert(!installEmbeddedWeb() && state.mounts == 0);
  partition.address = 0x670000;
  state.mountOk = false;
  assert(!installEmbeddedWeb() && state.files.empty());
  state.mountOk = true;

  assert(installEmbeddedWeb());
  assert(state.files["/index.html.gz"] == std::string("\1\2\3\4", 4));
  assert(state.files["/app.js.gz"] == std::string("\5\6\7", 3));
  assert(state.files["/embedded-version.txt"] == EMBEDDED_WEB_VERSION);
  int writes = state.writes;
  assert(installEmbeddedWeb() && state.writes == writes);

  state.files["/index.html"] = "obsolete uncompressed interface";
  state.removeOk = false;
  assert(!installEmbeddedWeb());
  state.removeOk = true;
  assert(installEmbeddedWeb() && !state.files.count("/index.html"));

  state.files.erase("/app.js.gz");
  assert(installEmbeddedWeb() && state.writes > writes);
  writes = state.writes;
  state.files["/embedded-version.txt"] = "old-version";
  assert(installEmbeddedWeb() && state.writes > writes);

  state.files.clear();
  state.failPath = "/app.js.gz";
  assert(!installEmbeddedWeb());
  assert(!state.files.count("/embedded-version.txt"));
  state.failPath.clear();
  assert(installEmbeddedWeb());

  state.files.clear();
  state.failPath = "/embedded-version.txt";
  assert(!installEmbeddedWeb());
  assert(state.files["/embedded-version.txt"] != EMBEDDED_WEB_VERSION);
  state.failPath.clear();
  assert(installEmbeddedWeb());
  assert(Serial.errors >= 5);
}
''')
            executable = directory / "test"
            subprocess.run(
                ["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                 "-DCONFIG_IDF_TARGET_ESP32S3=1", "-I", str(directory),
                 str(source), "-o", str(executable)], check=True,
            )
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
