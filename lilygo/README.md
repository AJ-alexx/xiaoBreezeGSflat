# LILYGO T-Beam v1.2 Arduino Sketch

This folder contains a stand-alone Arduino IDE sketch for the **LILYGO T-Beam Meshtastic LoRa32 868 MHz** board with:

- **ESP32**
- **AXP2101** PMU
- **GPS NEO-6M**
- **LoRa SX1262**

The sketch is receive-focused and emits each received LoRa packet as JSON on the serial port, along with periodic debug lines and GPS fix data when available.

## Files

- `tbeam_full_sx1262_868.ino` - full receive-oriented FANET sketch for T-Beam v1.2 / SX1262 / 868 MHz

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
- The pin definitions at the top of the sketch are marked as **typical for T-Beam v1.2; adjust if needed**.
- The sketch enables the **RX frontend path** during setup by driving the `RXEN` / `TXEN` pins for receive mode.
- AXP2101 power rails for LoRa and GPS are enabled in software during startup.

## Troubleshooting

- **`AXP2101 init failed`**  
  Check that `XPowersLib` is installed and that the selected board target matches your T-Beam's ESP32 variant.

- **`radio.begin failed`**  
  Double-check the SX1262 pin mapping at the top of the sketch and confirm that your board is the **AXP2101 v1.2 / SX1262** version.

- **No packets received**  
  Verify the sender really uses **868.2 / 250 kHz / SF7 / CR 4/5 / SyncWord 0xF1**. If needed, adjust the profile list or flip the frontend enable logic for `RXEN` / `TXEN` to match your board revision.

- **No GPS fix**  
  Move outdoors, wait a few minutes after cold start, and confirm the GPS antenna/module is present and powered.

- **Board does not enter bootloader / upload fails**  
  Reconnect USB, try another cable, and if needed hold **BOOT** while tapping **RESET** before uploading.
