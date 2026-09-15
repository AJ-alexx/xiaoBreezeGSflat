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

- Normal status page:
  - `GPS: OK` / `GPS: NO`
  - `WIFI: OK` / `WIFI: NO`
  - `WX RX: OK` / `WX RX: NO`
  - `FLUG: <Name> <Distance>km <Altitude>m` (distance rounded to whole kilometers)
- Weather reception stays latched on `OK` for **60 seconds** after the latest FANET weather packet, then falls back to `NO` if no fresh weather packet arrives.
- Every **3 minutes**, the normal page is interrupted by a full-height `1.BGSC` marquee scrolling from **right to left**. The display then returns to the 4-line status view.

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
