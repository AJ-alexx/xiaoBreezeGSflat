# 📡 breezedudeGS  
Basic FANET OGN Groundstation based on ESP32 + SX1262

## ⁉️ Why another groundstation software?

Currently, the main groundstation options are [GxAirCom](https://github.com/gereic/GXAirCom) and [SDR-based OGN](https://github.com/glidernet/ogn-rf) receivers.  
As long as the OGN receiver software remains closed source and does some shady deals with FLARM, I will not support it. FLARM reception is also not intended in this project.

Both GxAirCom and SDR-based solutions only publish data to OGN, which has some disadvantages — such as reduced accuracy (e.g., windspeed conversion to integer knots) and missing data like battery[...]

GxAirCom technically has features to address these issues, but it is overloaded: it can be used as a variometer, flying device, display unit, and cellular modem. The result is a bloated codebase w[...]

So, why not start from scratch?  
This project is a **simple groundstation** that acts purely as a **gateway for FANET data to the internet** — nothing more. It includes useful features like over-the-air updates via a web interf[...]

## ⚙️ Hardware support

### Seeed XIAO ESP32-S3 + Wio-SX1262

The `seeed_xiao_esp32s3` PlatformIO environment targets the XIAO ESP32-S3
with the Wio-SX1262 868 MHz module. The module must be connected using:

| Function | GPIO |
| --- | ---: |
| SPI MOSI / MISO / SCK | 16 / 17 / 18 |
| LoRa NSS / RESET | 41 / 42 |
| LoRa DIO1 / BUSY | 39 / 40 |
| RF switch | 38 |

The onboard LED is GPIO21 and is active-low. GPIO0 is used as the user/BOOT
button. The XIAO has no onboard battery voltage divider, so battery voltage
and low-battery protection are unavailable; leave battery-powered mode
disabled in the web interface.

### Heltec Wireless Stick V3 Lite

Currently designed for the **[Heltec Wireless Stick V3 Lite](https://heltec.org/project/wireless-stick-lite-v2/)** a **ESP32-S3 + SX1262** board.  
Where to buy:    
* [DE - OpenElab](https://openelab.io/de/products/heltec-wireless-stick-lite-esp32s3)
* [CN - Aliexpress (868MHz)](https://de.aliexpress.com/item/1005006340203806.html)

Multicore is not explicitly required. The project uses **[RadioLib](https://github.com/jgromes/RadioLib)** for flexible radio support.

## ✅ Features

- Receives FANET weather data, live tracking, and names  
- Sends received FANET data to APRS servers like OGN
- Optionally posts data to an HTTP API endpoint (e.g., breezedude server)  
- Simple and modern web UI with captive portal and WebSocket live data
- Web updater (firmware & web)
- Remote configuration updates for Breezedude wind sensors via LoRa
- Over-the-air firmware updates for Breezedude devices

## 🚫 Not Features

- No FANET frame forwarding — this is an internet gateway; who would receive them? 
- No third-party weather station data sent out to FANET  
- Not a weather station, no display, no external sensors  
- Wi-Fi only for now — cellular support may be added later (only for solar-powered hardware)

If you miss some features let me know.

## Power Consuption
using a stock Heltec Wireless Stick V3 Lite:
- BreezedudeGS AP+STA: avg. 124mA @ 5V
- BreezedudeGS STA: avg. 59mA @ 5V

## 📥 Installation

### For Seeed XIAO ESP32-S3: PlatformIO (Required)

> [!IMPORTANT]
> The Breezedude WebFlasher only supports Heltec Wireless Stick V3 Lite.  
> **For XIAO, you must use PlatformIO.**

**Requirements:**
- VSCode with PlatformIO extension
- Python 3.x
- NodeJS (used to minify the web UI during the build)

**Steps:**

1. Clone the repository:
   ```bash
   git clone https://github.com/AJ-alexx/xiao-breezeGS
   cd xiao-breezeGS
   ```

2. Open in VSCode with PlatformIO installed

3. Select the `seeed_xiao_esp32s3` environment in PlatformIO

4. Build and upload firmware:
   ```bash
   pio run -e seeed_xiao_esp32s3 -t upload
   ```

5. Upload filesystem (web UI):
   ```bash
   pio run -e seeed_xiao_esp32s3 -t uploadfs
   ```

Alternatively, use PlatformIO UI: click `Upload` and `Upload Filesystem Image` under Platform tasks.

### For Heltec Wireless Stick V3 Lite: WebFlasher (Recommended)

Visit [Breezedude Web Installer](https://install.breezedude.de/tools/groundstation-install.html) (requires Chrome or a [WebSerial compatible](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API) browser).

1. Connect the Heltec board to your computer using USB

2. Click Connect and select the CP2102 device from the popup

3. Wait for flashing to complete. You can optionally configure WiFi and station settings during this process.

4. If WiFi was not configured, connect to `BD-Groundstation` (password: `configureme`) and continue with Configuration below.

## 🎚️ Configuration

After flashing (both platforms):

1. Connect to the WiFi AP `BD-Groundstation` (password: `configureme`)

2. Open the captive portal or navigate to `http://192.168.4.1`

3. Configure the following:
   - **Station Name:** A unique identifier (e.g., "MyGroundStation")
   - **Position:** Latitude, Longitude, Elevation (required for distance calculations)
   - **WiFi:** Your home/network SSID and password
   - **APRS Server:** `aprs.glidernet.org` port `14580` (for OGN integration, optional)
   - **Battery Mode:** Disable for XIAO (no voltage sensor)

> [!IMPORTANT]
> Set a proper location and station name before enabling data forwarding.

**Reset to Factory Settings:**

If configuration is corrupted or you need to reset:
1. Press the Reset button briefly
2. Within 1 second, hold the User/BOOT button (GPIO0) briefly
3. The onboard LED will blink to confirm the reset
4. Reconfigure as described above

**Debugging & Logs:**

For VSCode/PlatformIO users, use the Serial Monitor to view debug output and system logs in real-time.

## 📊 Dashboard

Once configured and connected to your WiFi, open the groundstation IP in your browser to access the real-time dashboard:
- Live weather data and aircraft tracking
- Hardware info monitoring
- System status indicators (WiFi, APRS, internet, battery, updates)
- Live charts and trends
- Device management (rename stations, configure remote devices)

The dashboard is split into two pages that can be switched with the tabs below the header:
- **Settings**: WiFi, settings, info, FANET tables and tools (unchanged)
- **Tracking Map**: live positions and flight tracks of received FANET aircraft. When opened, it loads Leaflet from unpkg and OpenStreetMap tiles, so the browser needs internet access for the online map.
  Aircraft are blue markers with optional blue flight tracks; the groundstation is shown in red. Weather stations appear in the weather table; stations with valid positions are also shown, when **Weather stations** is enabled, as green wind arrows on the map. The arrow points in the reported wind direction (0° up/north, 90° right/east); its popup shows the station name or ID and any available temperature, wind, gust, and direction values.
  If Leaflet fails to load (typically when the browser is offline), the dashboard uses a local canvas plot relative to the configured groundstation. It includes aircraft, optional tracks, and enabled weather-station wind arrows, but has no map tiles, geographic labels, or marker popups. Tile failures after Leaflet has loaded are not detected as a switch to this fallback, so OpenStreetMap tiles may remain blank if they are unavailable.

The dashboard source is maintained in this repository's [`www/`](www) directory and is minified and copied to [`data/`](data) during a PlatformIO build. The ready-to-build `data/` assets are checked in so you can build or upload the current LittleFS image directly, and you can refresh them from `www/` with `python scripts/minify.py`. A matching `littlefs.bin` is kept at the repository root for recovery uploads; to regenerate it, run `python scripts/build_littlefs.py --tool /path/to/mklittlefs`, which rebuilds the image from the current `www/`/`data/` tree using the XIAO partition size from [`partitions_xiao_8mb.csv`](partitions_xiao_8mb.csv).

## 🔧 Remote Configuration Updates

The Ground Station automatically polls the Breezedude backend for pending configuration updates for all known devices.
In the dashboard settings, **LoRa OTA/config remote send** can be disabled to stop these LoRa transmissions while keeping FANET reception and LBT requests unaffected.

**How it works:**
1. Configuration changes and firmware selection can be made in a UI (coming soon) and will be stored in the Database
2. Breezedude sends firmware version to Ground Station. Groundstation requests server for update.
3. If any updates are pending the GS receives a signed packet and a unique `session_id`
4. The packet is transmitted via LoRa to the target device
5. The target device checks the signature and applies changes to flash. Acceptance is confirmed to Ground Station.
6. GS reports the confirmation to backend using the `session_id`

**Security:**
- All config packets are cryptographically signed by the backend (ECDSA P-256)
- Each device verifies the signature using its unique UUID suffix
- Session IDs prevent API spoofing attacks

**Monitoring:**
- Config and firmware update activities are logged to serial output and web console.

## ↗ Updating

### Using Auto-update (recommended)

Select `stable` or `beta` channel in the groundstation web interface. It will automatically check for updates every 6 hours and install them.

### Manual Web Update

1. Get the current version from [releases](https://github.com/AJ-alexx/xiao-breezeGS/releases)
2. Open the groundstation configuration page
3. (Optional) Backup settings by clicking `Export Config` in Tools
4. In Tools, select 'Update' and upload `littlefs.bin`
5. In Tools, select 'Update' and upload `firmware_update.bin`
6. (Optional) Restore config by uploading your backup file and clicking `Save`

This method works most of the time. If an update breaks the updater, use a fresh PlatformIO build.

### Fresh Install via PlatformIO

For clean installations or if the web updater is broken:

```bash
pio run -e seeed_xiao_esp32s3 -t upload
pio run -e seeed_xiao_esp32s3 -t uploadfs
```

## 🛠 Build from Source

**Requirements:**
- VSCode with PlatformIO installed
- Python 3.x
- NodeJS (used to minify the web UI during the build)

**Steps:**
1. Clone and open the repository in VSCode with PlatformIO
2. PlatformIO will install all dependencies automatically
3. (Optional) Edit `src/config.h` to set default values
4. Select a target environment from `platformio.ini` (for example, `seeed_xiao_esp32s3` or `heltec_wifi_lora_32_V3`)
5. Click `Upload` and `Upload Filesystem Image`

**Command-line:**

```bash
# For XIAO
pio run -e seeed_xiao_esp32s3
pio run -e seeed_xiao_esp32s3 -t upload
pio run -e seeed_xiao_esp32s3 -t uploadfs
python scripts/build_littlefs.py --tool /path/to/mklittlefs

# For Heltec Wireless Stick V3
pio run -e heltec_wifi_lora_32_V3
pio run -e heltec_wifi_lora_32_V3 -t upload
pio run -e heltec_wifi_lora_32_V3 -t uploadfs
```

> [!NOTE]
> To skip HTML/JS minification, comment out `pre:minify.py` in platformio.ini with a semicolon.
> `pre:install_deps.py` runs `npm i` in `bundle/` for minifying.

> [!NOTE]
> `post:copy_firmware.py` runs automatically after each build and generates firmware files for web updates.
> The custom Task `Build & Bundle all` generates an all-in-one.bin file for flashing.

-----

If you like this project

<a href='https://ko-fi.com/P5P41RYRWK' target='_blank'><img height='36' style='border:0px;height:36px;' src='https://storage.ko-fi.com/cdn/kofi5.png?v=6' border='0' alt='Buy Me a Coffee at ko-fi.com' /></a>
