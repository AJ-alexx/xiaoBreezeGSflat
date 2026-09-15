# LILYGO T-Beam v1.2 Arduino Sketch

This folder contains a stand-alone Arduino IDE sketch for the **LILYGO T-Beam Meshtastic LoRa32 868 MHz** board with:

- **ESP32**
- **AXP2101** PMU
- **GPS NEO-6M**
- **LoRa SX1262**

The sketch is receive-focused and emits each received LoRa packet as JSON on the serial port, along with periodic debug lines and GPS fix data when available.

## Files

- `tbeam_full_sx1262_868.ino` - full receive-oriented FANET sketch for T-Beam v1.2 / SX1262 / 868 MHz

## Board profile selection

At the top of `tbeam_full_sx1262_868.ino`, change only:

```cpp
#define ACTIVE_BOARD_PROFILE BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY
```

Available profiles:

- `BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY`
  Keeps the sketch's original pin assumptions and explicitly drives `RXEN/TXEN`.
- `BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL`
  Matches LilyGO's SX1262 example pin usage and does **not** drive external `RXEN/TXEN`.
- `BOARD_PROFILE_TTGO_LORA32_SX1262`
  Uses the common TTGO/T-Beam SX1262 pinout without AXP2101 rail setup or `RXEN/TXEN` driving.

On boot, the sketch now prints the selected board profile name plus the full pin mapping so that profile mismatches are visible immediately in the Serial Monitor.

## Required libraries

Install these in **Sketch -> Include Library -> Manage Libraries...**:

- **RadioLib**
- **TinyGPSPlus**
- **ArduinoJson**
- **Adafruit GFX Library**
- **Adafruit SSD1306**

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

## Sketch behavior

- Initializes the **SX1262** for the FANET profile:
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
  - active profile metadata
  - counters
  - GPS fields when a fix is valid

## OLED display behavior

- The sketch keeps a live pilot list with **name**, **distance**, **altitude**, and a per-pilot **5 second** retention timer. Each fresh packet for the same pilot extends that pilot's visibility by another 5 seconds.
- Pilot rows are rendered as **name + distance + altitude** on a single OLED row; long names are deterministically shortened with an ellipsis so the full row stays inside the 128x64 display, and if the numeric suffix ever becomes too wide it falls back to a shorter exact `distance/altitude` form to preserve the row width.
- Stale pilots are removed after 5 seconds without updates, and active pilots are sorted **nearest distance first** with a small **50 m hysteresis** so nearby pilots do not keep swapping order on tiny distance changes.
- Display content depends on the current active pilot count:
  - **0 or 1 pilot:** show `GPS`, `WIFI`, and `WX RX`, plus pilot rows in the remaining space.
  - **2 pilots:** hide `GPS` and `WIFI`, keep `WX RX`, and use the other rows for both pilots.
  - **3 or more pilots:** hide all status rows and use the full OLED height for pilots only.
- If more pilots are active than fit on one screen, the OLED paginates through the sorted list and switches to the next page every **10 seconds**.
- Weather reception still stays latched on `OK` for **60 seconds** after the latest FANET weather packet, then falls back to `NO` if no fresh weather packet arrives.
- Every **3 minutes**, the normal OLED view is interrupted by a full-height `1.BGSC` marquee scrolling from **right to left** before the sketch returns to the dynamic pilot/status layout.
- If the OLED cannot be initialized, the sketch falls back to **headless mode**: LoRa RX, FANET decode, serial JSON output, and weather hold logic keep running, and the serial log prints a short OLED fallback diagnostic.

## Typical setup notes

- Attach the **868 MHz LoRa antenna** before powering the board.
- The board profile at the top of the sketch is the only setting you should normally change first; avoid hand-editing individual pins until you have tried the provided profiles.
- The legacy board profile enables the **RX frontend path** by driving `RXEN` / `TXEN` for receive mode; the other profiles leave those pins untouched.
- AXP2101 power rails for LoRa and GPS are enabled in software only on the AXP2101 profiles.

## Known-good combinations

- **LILYGO T-Beam AXP2101 + SX1262**
  Start with `BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY`. If `radio.begin ... -2` persists, try `BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL`.
- **TTGO / T-Beam ESP32 boards using the common SX1262 pinout and no separate AXP2101-controlled rails**
  Try `BOARD_PROFILE_TTGO_LORA32_SX1262`.

## Troubleshooting

- **`AXP2101 init failed`**  
  Check that `XPowersLib` is installed and that the selected board target matches your T-Beam's ESP32 variant.

- **`radio.begin failed ... -2`**
  `-2` usually means the SX1262 did not answer over SPI. In order:
  1. Confirm the board really has an **SX1262** radio.
  2. Try another `ACTIVE_BOARD_PROFILE` before editing individual pins.
  3. Compare the boot-time `[PINS]` and `[LoRa] Preflight ...` lines with your board's schematic or vendor example.
  4. Re-check antenna, power, and the selected Arduino board target (`ESP32`, not `ESP32-S3`, for classic T-Beam ESP32 hardware).

- **`gpio_pullup_en(85): GPIO number error`**
  The sketch does **not** explicitly enable pull-ups on ESP32 input-only GPIOs such as `34-39`. If this warning still appears, it is usually coming from the selected Arduino core/board variant or another library during startup. It is noisy but typically non-fatal unless radio or I2C initialization also fails.

- **No packets received**  
  Verify the sender really uses **868.2 / 250 kHz / SF7 / CR 4/5 / SyncWord 0xF1**. If needed, adjust the profile list or switch to a board profile that better matches your board's frontend wiring.

- **No GPS fix**  
  Move outdoors, wait a few minutes after cold start, and confirm the GPS antenna/module is present and powered.

- **Board does not enter bootloader / upload fails**  
  Reconnect USB, try another cable, and if needed hold **BOOT** while tapping **RESET** before uploading.
