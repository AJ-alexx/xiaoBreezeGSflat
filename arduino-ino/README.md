# Arduino IDE `.ino` Sketches for XIAO ESP32-S3

This folder contains two **stand-alone Arduino IDE sketches** for flashing a
Seeed Studio **XIAO ESP32-S3** (with a Wio-SX1262 LoRa module) **without
needing PlatformIO**. They are simplified, self-contained re-implementations
of the BreezeGS ground station firmware, intended for people who prefer the
classic Arduino IDE workflow (Sketch -> Verify/Upload).

> For the complete, actively developed firmware (full FANET/APRS protocol
> stack, config sync, hardware monitoring, OTA manifests, etc.) use
> **PlatformIO** with the main project: https://github.com/AJ-alexx/xiao-breezeGS
>
> The full web dashboard source is maintained in the main project's
> [`www/`](../www) directory.

## Which file should I use?

| | `xiao-breezeGS-minimal.ino` | `xiao-breezeGS-full.ino` |
|---|---|---|
| Web dashboard / maps | ❌ No | ✅ Yes (served from LittleFS) |
| LittleFS filesystem required | ❌ No | ✅ Yes |
| Output | Serial console only | Serial + web dashboard |
| Compile time / size | Smaller, faster | Larger, more dependencies |
| Best for | Headless/CLI operation, quick tests, low-resource setups | Full experience with live map, charts, settings UI, OTA progress |
| Core features (LoRa, WiFi, APRS, OTA) | ✅ | ✅ |

Use **minimal** if you just want the ground station to receive/relay FANET
packets and forward them (e.g. to APRS-IS) without a browser-based UI.

Use **full** if you want the live dashboard with a Leaflet map and device
status, reachable from a phone/laptop browser at `http://<device-ip>/`.

## 1. Install the ESP32 Board Manager package

1. Arduino IDE: **File -> Preferences**, add this URL under
   *"Additional boards manager URLs"*:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. **Tools -> Board -> Boards Manager...**, search for `esp32`, install
   **"esp32 by Espressif Systems"** (2.0.14+ / 3.x supported).
3. **Tools -> Board -> esp32 -> "XIAO_ESP32S3"**.
4. Recommended board settings:
   - **USB CDC On Boot:** Enabled
   - **Flash Size:** 8MB (64Mb) (or match your hardware)
   - **Partition Scheme:**
     - `xiao-breezeGS-minimal.ino`: any default scheme works (no LittleFS needed).
     - `xiao-breezeGS-full.ino`: choose a scheme **with a spiffs/littlefs data
       partition**, e.g. *"Default 4MB with spiffs"* or a custom 8MB scheme.

## 2. Install required libraries

Open **Sketch -> Include Library -> Manage Libraries...** and install:

| Library | Author | Version | Needed by |
|---|---|---|---|
| RadioLib | Jan Gromes | >= 7.1.1 | both |
| ArduinoJson | Benoit Blanchon | >= 7.0.0 | both |
| Time | Paul Stoffregen | >= 1.6.1 | both |
| ESP Async WebServer | esp32async | >= 3.7.9 | full only |
| Async TCP | esp32async | >= 3.4.5 | full only |

Or with `arduino-cli`:

```bash
arduino-cli lib install "RadioLib@7.1.1"
arduino-cli lib install "ArduinoJson@7.0.0"
arduino-cli lib install "Time@1.6.1"
# full version only:
arduino-cli lib install "ESPAsyncWebServer@3.7.9"
arduino-cli lib install "AsyncTCP@3.4.5"
```

`ArduinoOTA`, `WiFi`, `SPI`, `FS`, `LittleFS` and `DNSServer` ship with the
ESP32 core and don't need to be installed separately.

## 3. Configure your station

Open the `.ino` file and edit the values in the `namespace Config { ... }`
block near the top: WiFi credentials, access point name/password, station
position (latitude/longitude/elevation), device name and APRS-IS settings.

## 4. Compile & upload

1. Connect the XIAO via USB-C.
2. **Tools -> Port**, select the XIAO's serial port.
3. Click **Upload** (or **Sketch -> Upload**).
4. Open the **Serial Monitor** at **115200 baud** to see log output.

## 5. LittleFS upload (full version only)

`xiao-breezeGS-full.ino` serves its web dashboard from files stored in
LittleFS - it does **not** need to be recompiled to update the UI.

1. Copy the prepared repository `data/` folder next to `xiao-breezeGS-full.ino`:
   ```
   arduino-ino/xiao-breezeGS-full/
     xiao-breezeGS-full.ino
     data/
       index.html.gz
       style.css.gz
       app.js.gz
       favicon.ico.gz
       icon_512x512.png.gz
   ```
   The repository root [`data/`](../data) folder already contains the current
   LittleFS-ready dashboard assets generated from [`www/`](../www). If you edit
   `www/`, regenerate `data/` first with `python ../scripts/minify.py`. To
   rebuild the exact uploadable image for the recovery page, run
   `python ../scripts/build_littlefs.py --tool /path/to/mklittlefs`; this
   writes `../littlefs.bin` using the repository partition table. That
   `littlefs.bin` is the file you can upload through the fallback recovery
   page.
2. Install a LittleFS upload plugin:
   - **Arduino IDE 2.x:**
     [`arduino-littlefs-upload`](https://github.com/earlephilhower/arduino-littlefs-upload) -
     download the `.vsix` release, install it, restart the IDE, then run
     **Ctrl+Shift+P -> "Upload LittleFS to Pico/ESP32"**.
   - **Arduino IDE 1.8.x:**
     [`arduino-esp32littlefs-plugin`](https://github.com/lorol/arduino-esp32littlefs-plugin) -
     restart the IDE, then use **Tools -> "ESP32 LittleFS Data Upload"**.
3. If LittleFS is empty or fails to mount, the sketch automatically falls
   back to a small built-in status page so you still get feedback in the
   browser (and `/api/status` always works as a JSON endpoint).

## Pin reference (XIAO ESP32-S3 + Wio-SX1262)

| Function | GPIO |
|---|---|
| SPI MOSI | 16 |
| SPI MISO | 17 |
| SPI SCK | 18 |
| LoRa CS (NSS) | 41 |
| LoRa RESET | 42 |
| LoRa DIO1 | 39 |
| LoRa BUSY | 40 |
| RF Switch (Wio-SX1262) | 38 |
| Onboard LED (active LOW) | 21 |
| BOOT / user button | 0 |

## Troubleshooting

- **Board not found / can't upload:** Install the CP210x/CH34x USB driver for
  your OS, double-check the selected **Port**, and try holding **BOOT**
  while tapping **RESET** to force the board into bootloader mode.
- **`radio.begin` fails / "[LoRa] init failed"`:** Check the SPI/LoRa wiring
  against the pin table above, and make sure no other code is using the same
  SPI bus/pins.
- **Web dashboard shows the fallback page:** LittleFS is empty or failed to
  mount - follow the *LittleFS upload* steps above. `/api/status` still works
  even without the UI files.
- **Compile errors about missing libraries:** Re-check the *Required
  libraries* table above; version mismatches with `ArduinoJson` (v6 vs v7 API)
  are the most common cause.
- **Out of program storage / partition too small:** Switch to a partition
  scheme with a larger APP partition (or, for the full sketch, one that still
  keeps a LittleFS/SPIFFS data partition), and make sure **Flash Size** matches
  your actual board (8MB for most XIAO ESP32-S3 boards).
- **Need the complete feature set (FANET decoding, config sync, hardware
  monitoring, OTA manifests):** Use PlatformIO with the full project at
  https://github.com/AJ-alexx/xiao-breezeGS instead of these simplified
  sketches.
