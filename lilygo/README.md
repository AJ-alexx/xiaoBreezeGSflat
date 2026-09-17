# LILYGO T-Beam v1.2 Arduino Sketch

This folder contains a stand-alone Arduino IDE sketch for the **LILYGO T-Beam Meshtastic LoRa32 868 MHz** board with:

- **ESP32**
- **AXP2101** PMU
- **GPS NEO-6M**
- **LoRa SX1276** (default) or **SX1262**

The sketch is receive-focused and emits each received LoRa packet as JSON on the serial port, along with periodic debug lines and GPS fix data when available.

## Files

- `tbeam_full_sx1262_868.ino` - full receive-oriented FANET sketch for T-Beam / TTGO 868 MHz boards with compile-time SX1276 or SX1262 selection

## LoRa chip selection

At the top of `tbeam_full_sx1262_868.ino`, change only:

```cpp
#define ACTIVE_LORA_CHIP LORA_CHIP_SX1276
```

Available chip modes:

- `LORA_CHIP_SX1276`
  Default. Uses the RadioLib `SX1276` driver, expects **DIO0** as the RX IRQ pin, and leaves `BUSY`, `RXEN`, and `TXEN` untouched.
- `LORA_CHIP_SX1262`
  Uses the RadioLib `SX1262` driver, expects **DIO1** as the RX IRQ pin plus `BUSY`, and keeps the existing SX1262 receive logic.

On boot, the sketch prints the selected chip mode (for example `LoRa chip: SX1276`) before the board profile and pin map so chip/profile mismatches are visible immediately.

## Board profile selection

At the top of `tbeam_full_sx1262_868.ino`, change only:

```cpp
#define ACTIVE_BOARD_PROFILE BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY
```

Available profiles:

- `BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY`
  Keeps the sketch's original board pin assumptions. In `SX1262` mode it explicitly drives `RXEN/TXEN`; in `SX1276` mode those lines are ignored.
- `BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL`
  Matches LilyGO's official pin usage and does **not** drive external `RXEN/TXEN`.
- `BOARD_PROFILE_TTGO_LORA32_SX1262`
  Uses the common TTGO/T-Beam pinout without AXP2101 rail setup or `RXEN/TXEN` driving.

On boot, the sketch prints the selected board profile name plus the full pin mapping so that profile mismatches are visible immediately in the Serial Monitor.

## Required libraries

Install these in **Sketch -> Include Library -> Manage Libraries...**:

- **RadioLib**
- **TinyGPSPlus**
- **ArduinoJson**
- **Adafruit GFX Library**
- **Adafruit SSD1306**
- **ESPAsyncWebServer**
- **AsyncTCP**
- **DNSServer**

Board-specific power control for the AXP2101 PMU also uses:

- **XPowersLib**

## Arduino IDE flash steps

1. Open **File -> Preferences** and add the Espressif boards URL if needed:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. Open **Tools -> Board -> Boards Manager...**, search for `esp32`, and install **esp32 by Espressif Systems**.
3. Open `lilygo/tbeam_full_sx1262_868.ino` in Arduino IDE.
4. Install the libraries listed above.
5. Select an **ESP32-based T-Beam/T-Beam Supreme/T-Beam-compatible** board profile. If your Arduino setup does not expose a dedicated T-Beam profile, **ESP32 Dev Module** is a workable fallback for compiling and flashing.
6. Select the correct serial **Port**.
7. Click **Upload**.
8. Open the **Serial Monitor** at **115200 baud**.

## LittleFS dashboard + recovery page

The LilyGO sketch now mirrors the BreezedudeGS recovery flow:

- It mounts LittleFS at boot with **no auto-format**.
- It serves the normal dashboard from LittleFS when `/index.html` or `/index.html.gz` exists.
- If LittleFS is missing, mount-fails, or has no dashboard files, it serves an embedded fallback recovery page that still exposes:
  - `GET /api/status`
  - `GET /partition_status`
  - `POST /update` (upload `littlefs.bin`)
  - `POST /reboot`

### Partition assumptions for T-Beam 4MB

Use a partition layout with a SPIFFS/LittleFS data partition at:

- offset `0x290000`
- size `0x160000`

Reference file: [`lilygo/partitions_tbeam_4mb.csv`](partitions_tbeam_4mb.csv)

### Build `littlefs.bin` for LilyGO

From repository root:

```bash
python scripts/build_littlefs.py \
  --partitions lilygo/partitions_tbeam_4mb.csv \
  --output lilygo/littlefs.bin \
  --tool /path/to/mklittlefs
```

Upload the resulting `lilygo/littlefs.bin` from the fallback page.

> [!IMPORTANT]
> The repository-root `littlefs.bin` is the **XIAO 8MB** image and does **not** fit the LilyGO T-Beam 4MB recovery partition. The LilyGO recovery flow accepts only a `littlefs.bin` image whose payload size exactly matches the `0x160000` T-Beam filesystem partition defined in `lilygo/partitions_tbeam_4mb.csv`.

### Upload methods

- **Recovery page method:** connect to the board (`AP` fallback stays available), open `/`, choose `littlefs.bin`, upload, wait for success, then reboot.
- **Arduino IDE plugin method:** install an ESP32 LittleFS upload plugin and upload the `data/` folder directly.

## Wi-Fi / APRS defaults (T-Beam)

The T-Beam sketch now uses the same AP+STA baseline behavior and placeholder defaults as BreezedudeGS:

- It can join your router as a station (`WIFI_SSID` / `WIFI_PASSWORD`).
- It keeps a local fallback AP (`AP_SSID` / `AP_PASSWORD`) so the station remains reachable while STA is disconnected or not configured.
- STA reconnect attempts retry automatically (fast retries first, then slower backoff retries).
- APRS forwarding uses the same placeholder server defaults (`aprs.glidernet.org:14580`) and the ground-station identity/location values are persisted in preferences.

Edit these values near the top of `tbeam_full_sx1262_868.ino`:

```cpp
namespace Config {
  const char* WIFI_SSID = "MyWiFi SSID";
  const char* WIFI_PASSWORD = "mywifipassword";
  const char* AP_SSID = "BD-Groundstation";
  const char* AP_PASSWORD = "configureme";
  const bool KEEP_AP = true;
  const char* DEVICE_NAME = "MyGS";
  const char* APRS_SERVER = "aprs.glidernet.org";
  const int APRS_PORT = 14580;
}
```

To verify on device:

1. Set `WIFI_SSID`/`WIFI_PASSWORD` and upload.
2. Watch serial output for:
   - `[WiFi] Connecting to ...`
   - `[WiFi] Connected. IP: ...`
   - `GS_IP:...`
3. On OLED (0/1-pilot status layout), the Wi-Fi row shows:
   - left: `WIFI: OK` or `WIFI: NO`
   - right: STA IP when connected, otherwise AP IP (or `--` if unavailable)

## Sketch behavior

- Initializes the selected LoRa chip (**SX1276** by default, or **SX1262** if you switch the selector) for the FANET profile:
  - **868.2 MHz**
  - **250 kHz bandwidth**
  - **SF7**
  - **CR 4/5**
  - **SyncWord 0xF1**
- Uses **IRQ-based RX** with a **GPIO polling fallback**
- Optionally rotates through a small profile list if no packets are seen
- Parses GPS NMEA data from the onboard **NEO-6M**
- Uses the onboard **128x64 OLED** for a compact receiver status screen
- Prints received packets as JSON, including:
  - payload hex
  - RSSI / SNR
  - decoded packet type (`tracking`, `ground-tracking`, `weather`, `name`, `hw-info`)
  - active profile metadata
  - counters
  - GPS fields when a fix is valid
- Exposes live receiver status plus FANET tracking / weather / HW-info updates on Wi-Fi via:
  - `GET /` snapshot JSON
  - WebSocket `/ws` (`get_info_update`, `get_fanet`, `get_settings`, `get_wifi`, `save_settings`, `save_wifi`)
- Stores Wi-Fi/APRS/ground-station settings in ESP32 Preferences so AP/STA/APRS behavior survives reboot

## OLED display behavior

- The sketch keeps a live pilot list with **name**, **distance**, **altitude**, **aircraft type**, and a per-pilot **5 second** retention timer. Each fresh packet for the same pilot extends that pilot's visibility by another 5 seconds.
- Pilot rows are rendered as **name + distance + altitude** on a single OLED row; long pilot names are shortened only as much as needed so the right-side distance/altitude telemetry remains visible, and ellipsis is used only when a sensible amount of the pilot name can still stay visible. If the numeric suffix ever becomes too wide it falls back to a shorter exact `distance/altitude` form to preserve the row width.
- Stale pilots are removed after 5 seconds without updates, and active pilots are sorted so **ground assistance/distress states** come first, then **Walking + Paraglider**, then **Hangglider**, then the remaining flying/ground types. Inside each tier, the existing **nearest distance first** ordering is preserved with the same **50 m hysteresis** and recency tiebreaker so nearby pilots do not keep swapping order on tiny distance changes.
- Display content depends on the current active pilot count:
  - **0 or 1 pilot:** show `GPS` at the top-left, current local display time at the top-right, `WIFI`, and then one weather row per fresh station (up to the remaining row capacity / configured weather-row max), plus pilot rows in the remaining space.
  - **2 pilots:** hide `GPS` and `WIFI`, keep the pilots visible, and use the remaining rows for one weather row per fresh station (again capped by display capacity / configured weather-row max), or the existing `WX RX: NO` fallback row when no fresh weather data is available.
  - **3 or more pilots:** hide all status rows and use the full OLED height for pilots only.
- In the low-traffic layouts, row allocation is now calculated in **header/weather first, pilot rows second** order. The earlier implementation counted the currently visible pilot rows before reserving weather rows, which could leave unused OLED lines when weather used fewer rows than the screen still had available. The sketch now preserves the same header + multi-row weather behavior, then hands every remaining text row to pilot paging.
- The top-right clock uses fresh TinyGPSPlus date/time data and applies a fixed **UTC+2** display offset before showing `HH:MM`; until GPS time becomes valid/fresh, it shows the placeholder `--:--`.
- Lower-priority aircraft and other ground states are kept in cache and shown when rows/pages remain after the higher-priority **ground-alert / Walking / Paraglider / Hangglider** ordering.
- If more pilots are active than fit on one screen, the OLED paginates through the priority-sorted list and switches to the next page every **10 seconds**.
- Fresh FANET weather packets with wind data are cached per sender (default cache size: **8 stations**) for **60 seconds** each.
- On the OLED, each fresh weather station now gets its own row (subject to available rows and the configured weather-row cap), using:
  - `<name> <wind_direction_deg>° <wind_kmh>km/h <gust_kmh>km/h`
  - Example with two fresh stations shown at once: `HOEHENWART 247° 18km/h 31km/h` and `V01-1234 180° 12km/h 20km/h`
- If the weather sender has no cached FANET name yet, the OLED uses a deterministic ASCII fallback ID in the same row format: `Vxx-xxxx <wind_direction_deg>° <wind_kmh>km/h <gust_kmh>km/h`.
- The weather row preserves the right-side numeric direction / wind / gust fields and truncates only the left-side station label when necessary; station names stay as long as possible, and ellipsis is used only when enough of the name can still remain visible. If the normal wind/gust suffix would overflow, it falls back to a more compact exact form so the numeric telemetry still stays visible.
- If no fresh weather station remains in the cache, the weather/status row falls back to `WX RX: NO`.
- A truly new pilot identity can trigger a short popup with a brief blink/invert wake effect and a centered large pilot label, after which the OLED automatically returns to the normal status/paging view. Repeated alerts are rate-limited by a cooldown so busy RF traffic does not keep flashing the display.
- Every **3 minutes**, the normal OLED view is interrupted by a full-height `1.BGSC` marquee scrolling from **right to left** before the sketch returns to the dynamic pilot/status layout.
- If the OLED cannot be initialized, the sketch falls back to **headless mode**: LoRa RX, FANET decode, serial JSON output, and weather hold logic keep running, and the serial log prints a short OLED fallback diagnostic.

### FANET tracking / ground-tracking mapping

For FANET flying tracking (`0x01`), the sketch now follows BreezedudeGS and treats the 3-bit field as an **aircraft type only**:

- `0` = Other
- `1` = Paraglider
- `2` = Hangglider
- `3` = Balloon
- `4` = Glider
- `5` = Powered aircraft
- `6` = Helicopter
- `7` = UAV

Walking and the other ground states are decoded from FANET ground-tracking (`0x07`) packets instead:

- `1` = Walking
- `2` = Vehicle
- `3` = Bike
- `4` = Boot
- `8` = Need a ride
- `9` = Landed well
- `12` = Need technical support
- `13` = Need medical help
- `14` = Distress call
- `15` = Distress call automatically

### Pilot display priority toggle

At the top of `tbeam_full_sx1262_868.ino`, the compile-time switch below controls whether lower-priority aircraft classes may use spare display capacity:

```cpp
#define ALLOW_NON_FLYING_WHEN_SPACE 1
```

- `1` (default): keep all aircraft/ground types in the cache and show them after the higher-priority **ground-alert / Walking / Paraglider / Hangglider** entries.
- `0`: still track/cache all received pilots, but reserve OLED pilot rows/pages for the higher-priority **ground-alert / Walking / Paraglider / Hangglider** tiers only.

### Quick OLED verification

After uploading, use a mixed traffic scene and confirm:

1. **8-row usage:** on the 128x64 OLED, check that the low-traffic layouts still show their required header/weather rows, and that every remaining 8 px text row is available to pilot paging instead of being left blank when more pilot entries exist.
2. **Walking visibility:** with at least one `WALK`, one `PG`, and one lower-priority type such as `BAL` or `HELI`, confirm the WALK entry stays ahead of lower-priority aircraft when a page has room.
3. **Weather fallback:** with no fresh weather packets, confirm `WX RX: NO` still appears and the remaining rows continue to be used for pilots.
4. **Paging stability:** with more pilots than fit on one screen, confirm paging still advances every 10 seconds without the order jittering between refreshes.

### Weather / new-pilot UI toggles

The same sketch also exposes these UI timing/configuration constants near the top of the file:

```cpp
#define ENABLE_NEW_PILOT_POPUP  1
#define NEW_PILOT_POPUP_MS      1800UL
#define NEW_PILOT_BLINK_COUNT   1
#define NEW_PILOT_EVENT_COOLDOWN_MS 10000UL
constexpr size_t WEATHER_CACHE_SIZE = 8;
constexpr uint8_t WEATHER_DISPLAY_MAX_ROWS = 6;
```

- `WEATHER_CACHE_SIZE`: maximum number of weather stations kept in the OLED weather cache.
- `WEATHER_DISPLAY_MAX_ROWS`: maximum number of fresh weather stations that may be shown on the OLED at the same time; the actual count is also limited by the currently free rows on the 128x64 display.
- `ENABLE_NEW_PILOT_POPUP`: enables/disables the temporary large-name popup entirely.
- `NEW_PILOT_POPUP_MS`: how long the popup stays on screen before normal paging resumes.
- `NEW_PILOT_BLINK_COUNT`: how many short invert blinks happen when the popup starts.
- `NEW_PILOT_EVENT_COOLDOWN_MS`: minimum gap between popup alerts, even if several new pilots appear in quick succession.

## Typical setup notes

- Attach the **868 MHz LoRa antenna** before powering the board.
- The sketch file name is historical; the current default radio mode is **SX1276** unless you change `ACTIVE_LORA_CHIP`.
- Start with the chip selector first, then the board profile; avoid hand-editing individual pins until you have tried the provided combinations.
- In `SX1276` mode, the bundled profiles use `CS=18`, `RST=23`, `DIO0=26`, optional `DIO1=33`, and leave `BUSY` / `RXEN` / `TXEN` untouched.
- In `SX1262` mode, the bundled profiles use `CS=18`, `RST=23`, `DIO1=33`, `BUSY=32`, and only the legacy profile additionally drives `RXEN=26` / `TXEN=25`.
- The legacy board profile enables the **RX frontend path** only for `SX1262`; the other profiles leave those pins untouched.
- AXP2101 power rails for LoRa and GPS are enabled in software only on the AXP2101 profiles.

## Known-good combinations

- **LILYGO T-Beam / TTGO ESP32 board with SX1276**
  Leave `ACTIVE_LORA_CHIP` at its default `LORA_CHIP_SX1276` and start with the board profile that best matches your power/frontend wiring.
- **LILYGO T-Beam AXP2101 + SX1262**
  Set `ACTIVE_LORA_CHIP` to `LORA_CHIP_SX1262`, then start with `BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY`. If `radio.begin ... -2` persists, try `BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL`.
- **TTGO / T-Beam ESP32 boards using the common SX1262 pinout and no separate AXP2101-controlled rails**
  Set `ACTIVE_LORA_CHIP` to `LORA_CHIP_SX1262`, then try `BOARD_PROFILE_TTGO_LORA32_SX1262`.

## Troubleshooting

- **`AXP2101 init failed`**  
  Check that `XPowersLib` is installed and that the selected board target matches your T-Beam's ESP32 variant.

- **`radio.begin failed ... -2`**
  `-2` usually means the selected LoRa chip did not answer over SPI. In order:
  1. Confirm the board really has the chip selected by `ACTIVE_LORA_CHIP`. A common cause is leaving the sketch in `SX1276` mode on `SX1262` hardware, or vice versa.
  2. Match the IRQ/control pins to the selected chip:
     - `SX1276`: `DIO0` IRQ, no `BUSY`, no `RXEN/TXEN`
     - `SX1262`: `DIO1` IRQ plus `BUSY`, and sometimes legacy `RXEN/TXEN`
  3. Try another `ACTIVE_BOARD_PROFILE` before editing individual pins.
  4. Compare the boot-time `[PINS]` and `[LoRa] Preflight ...` lines with your board's schematic or vendor example.
  5. Re-check antenna, power, and the selected Arduino board target (`ESP32`, not `ESP32-S3`, for classic T-Beam ESP32 hardware).

- **`gpio_pullup_en(85): GPIO number error`**
  The sketch does **not** explicitly enable pull-ups on ESP32 input-only GPIOs such as `34-39`. If this warning still appears, it is usually coming from the selected Arduino core/board variant or another library during startup. It is noisy but typically non-fatal unless radio or I2C initialization also fails.

- **No packets received**  
  Verify the sender really uses **868.2 / 250 kHz / SF7 / CR 4/5 / SyncWord 0xF1**. If needed, adjust the profile list or switch to a board profile that better matches your board's frontend wiring.

- **No GPS fix**  
  Move outdoors, wait a few minutes after cold start, and confirm the GPS antenna/module is present and powered.

- **Board does not enter bootloader / upload fails**  
  Reconnect USB, try another cable, and if needed hold **BOOT** while tapping **RESET** before uploading.
