/*
 * =============================================================================
 *  xiao-breezeGS-full.ino
 * =============================================================================
 *  Full BreezeGS-style FANET/LoRa ground station firmware for the Seeed
 *  Studio XIAO ESP32-S3 + Wio-SX1262 LoRa module, INCLUDING an embedded
 *  web dashboard (served from LittleFS) with live status, settings and a
 *  Leaflet-based map, OTA progress visualization and device management.
 *
 *  This is a stand-alone, simplified re-implementation intended for the
 *  Arduino IDE (no PlatformIO required). For the complete, actively
 *  developed feature set (full FANET/APRS protocol stack, hardware
 *  monitoring, config sync, etc.) use PlatformIO with the full project:
 *      https://github.com/AJ-alexx/xiao-breezeGS
 *  The web dashboard ("handymap") source used by this sketch lives at:
 *      https://github.com/AJ-alexx/xiao-breezeGS-handymap
 *
 *  Need a smaller/faster build without the web UI? See
 *  "xiao-breezeGS-minimal.ino" in this same folder.
 *
 * -----------------------------------------------------------------------------
 *  BOARD MANAGER SETUP (Arduino IDE)
 * -----------------------------------------------------------------------------
 *  1. File -> Preferences -> "Additional boards manager URLs":
 *       https://espressif.github.io/arduino-esp32/package_esp32_index.json
 *  2. Tools -> Board -> Boards Manager... -> search "esp32" -> install
 *     "esp32 by Espressif Systems" (version 2.0.14+ / 3.x supported).
 *  3. Tools -> Board -> esp32 -> "XIAO_ESP32S3"
 *  4. Tools -> USB CDC On Boot -> "Enabled"
 *  5. Tools -> Flash Size -> "8MB (64Mb)" (or whatever your board has)
 *  6. Tools -> Partition Scheme -> choose a scheme WITH a "spiffs"/"littlefs"
 *     data partition, e.g. "Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)"
 *     or a custom 8MB scheme with a LittleFS partition - REQUIRED for the
 *     web UI to be served.
 *  7. Connect the XIAO via USB-C, select the correct Port, then Upload.
 *
 * -----------------------------------------------------------------------------
 *  REQUIRED LIBRARIES (Library Manager: Sketch -> Include Library -> Manage Libraries)
 * -----------------------------------------------------------------------------
 *    - RadioLib                by Jan Gromes           (>= 7.1.1)
 *    - ArduinoJson              by Benoit Blanchon      (>= 7.0.0)
 *    - Time                     by Paul Stoffregen      (>= 1.6.1)
 *    - ESP Async WebServer      by esp32async            (>= 3.7.9)
 *    - Async TCP                by esp32async            (>= 3.4.5)
 *
 *  Or install from the command line with arduino-cli:
 *    arduino-cli lib install "RadioLib@7.1.1"
 *    arduino-cli lib install "ArduinoJson@7.0.0"
 *    arduino-cli lib install "Time@1.6.1"
 *    arduino-cli lib install "ESPAsyncWebServer@3.7.9"
 *    arduino-cli lib install "AsyncTCP@3.4.5"
 *
 * -----------------------------------------------------------------------------
 *  LittleFS DATA UPLOAD (required for the web dashboard!)
 * -----------------------------------------------------------------------------
 *  This sketch only serves whatever static files are stored in LittleFS
 *  under a "data" folder next to this .ino file. Copy the repository's
 *  prepared "data/" assets there (or regenerate them from "www/" with
 *  `python scripts/minify.py`, or rebuild `littlefs.bin` with
 *  `python scripts/build_littlefs.py --tool /path/to/mklittlefs`), e.g.:
 *
 *      arduino-ino/xiao-breezeGS-full/
 *        xiao-breezeGS-full.ino
 *        data/
 *          index.html.gz
 *          style.css.gz
 *          app.js.gz
 *          favicon.ico.gz
 *          icon_512x512.png.gz
 *
 *  Then upload the filesystem image:
 *   - Arduino IDE 2.x: install the "Arduino LittleFS Upload" plugin
 *     (https://github.com/earlephilhower/arduino-littlefs-upload), restart
 *     the IDE, then use Ctrl+Shift+P -> "Upload LittleFS to Pico/ESP32".
 *   - Arduino IDE 1.8.x: install the "arduino-esp32littlefs-plugin"
 *     (https://github.com/lorol/arduino-esp32littlefs-plugin), restart the
 *     IDE, then use Tools -> "ESP32 LittleFS Data Upload".
 *   - arduino-cli: use `mklittlefs`/`mkspiffs` to build the image and
 *     `esptool.py write_flash` to flash it at the filesystem offset defined
 *     by your partition scheme.
 *
 *  If LittleFS is empty or fails to mount, this sketch falls back to a tiny
 *  built-in status page (see FALLBACK_HTML below) so you always get some
 *  feedback in the browser.
 *
 * -----------------------------------------------------------------------------
 *  HARDWARE: XIAO ESP32-S3 + Wio-SX1262 pinout
 * -----------------------------------------------------------------------------
 *    SPI MOSI ......... GPIO9
 *    SPI MISO ......... GPIO8
 *    SPI SCK  ......... GPIO7
 *    LoRa CS  ......... GPIO41
 *    LoRa RESET ....... GPIO42
 *    LoRa DIO1 ........ GPIO39
 *    LoRa BUSY ........ GPIO40
 *    RF Switch ........ GPIO38
 *    Onboard LED ...... GPIO21 (active LOW)
 *    BOOT / user btn .. GPIO0
 * =============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <Preferences.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <TimeLib.h>
#include <FS.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <DNSServer.h>

// -----------------------------------------------------------------------------
// Firmware identification
// -----------------------------------------------------------------------------
#define FW_VERSION "0.6.7-full"
#define FORMAT_LITTLEFS_IF_FAILED true

// -----------------------------------------------------------------------------
// Pin definitions (XIAO ESP32-S3 + Wio-SX1262)
// -----------------------------------------------------------------------------
#define PIN_LORA_MOSI   9   // SPI MOSI
#define PIN_LORA_MISO   8   // SPI MISO
#define PIN_LORA_SCK    7   // SPI clock

#define PIN_LORA_CS     41  // LoRa chip select (NSS)
#define PIN_LORA_RESET  42  // LoRa reset
#define PIN_LORA_DIO1   39  // LoRa DIO1 interrupt
#define PIN_LORA_BUSY   40  // LoRa BUSY
#define PIN_RF_SWITCH   38  // Wio-SX1262 RF switch enable

#define PIN_LED         21  // XIAO onboard LED, active LOW
#define PIN_USERBTN     0   // BOOT / user button

#define LORA_SYNCWORD   0xF1

// -----------------------------------------------------------------------------
// Temporary RX diagnostics mode (safe to disable/remove later)
// -----------------------------------------------------------------------------
// Enable RX_DIAG_MODE for a troubleshooting run that logs every RX attempt,
// RadioLib read result, FANET type, and full payload hex without changing the
// default/normal behavior when left at 0.
//
// Remove later by disabling RX_DIAG_MODE again, or by deleting this block plus
// the small #if RX_DIAG_MODE helper section and its calls in handleRadioPacket().
#define RX_DIAG_MODE                0
#define RX_DIAG_LOG_REJECT_REASONS  1

// -----------------------------------------------------------------------------
// CONFIGURATION - edit these values for your station. In the full dashboard
// these can also be changed live via the "Settings" page (persisted with
// Preferences/NVS) once the web UI files have been uploaded to LittleFS.
// -----------------------------------------------------------------------------
namespace Config {
  // WiFi station (leave empty to skip joining a home network)
  const char* WIFI_SSID       = "";
  const char* WIFI_PASSWORD   = "";

  // WiFi access point (fallback / always-on)
  const char* AP_SSID         = "BD-Groundstation";
  const char* AP_PASSWORD     = "configureme";

  // Station position, used for APRS beaconing and the dashboard map
  float LATITUDE              = 47.0f;
  float LONGITUDE             = 12.0f;
  int   ELEVATION_M           = 400;
  const char* DEVICE_NAME     = "MyGS";

  // APRS-IS
  bool  SEND_APRS             = false;
  const char* APRS_SERVER     = "aprs.glidernet.org";
  int   APRS_PORT             = 14580;

  // LoRa radio parameters (FANET defaults)
  float LORA_FREQUENCY_MHZ    = 868.2f;
  float LORA_BANDWIDTH_KHZ    = 250.0f;
  uint8_t LORA_SPREADING_FACTOR = 7;
  uint8_t LORA_CODING_RATE    = 5;
  int8_t  LORA_TX_POWER_DBM   = 22;
}

// -----------------------------------------------------------------------------
// Globals
// -----------------------------------------------------------------------------
SX1262 radio = new Module(PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RESET, PIN_LORA_BUSY);
void logRadioPins();
bool waitForRadioBusyLow(uint32_t timeoutMs);
bool initRadio();

volatile bool receivedFlag = false;
uint32_t rxCount = 0;
float lastRssi = 0, lastSnr = 0;
uint32_t lastAprsBeaconMs = 0;
bool littlefsMounted = false;

WiFiClient aprsClient;
DNSServer dnsServer;
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
Preferences preferences;

#if RX_DIAG_MODE
String rxDiagHexDump(const uint8_t* data, size_t len);
const char* rxDiagFanetTypeName(uint8_t type);
void rxDiagLogReject(const char* parser, const String& reason);
void rxDiagInspectWeather(const uint8_t* buf, size_t len);
void rxDiagInspectTracking(const uint8_t* buf, size_t len);
void rxDiagInspectGroundTracking(const uint8_t* buf, size_t len);
void rxDiagInspectName(const uint8_t* buf, size_t len);
void rxDiagInspectHwInfo(const uint8_t* buf, size_t len);
void rxDiagInspectPacket(const uint8_t* buf, size_t len);
#endif

struct RuntimeSettings {
  char wifi_ssid[65];
  char wifi_password[65];
  char ap_ssid[65];
  char ap_password[65];
  bool keepAP;
  char deviceName[16];
  float latitude;
  float longitude;
  int elevation;
  bool sendAPRS;
  char aprsServer[65];
  int aprsPort;
  bool batteryPowered;
  bool sleepScheduleEnabled;
  char sleepOffTime[6];
  char sleepOnTime[6];
  bool sendBreezedude;
  bool autoUpdate;
  char updateBranch[8];
} settings;

void IRAM_ATTR onRadioIrq() {
  receivedFlag = true;
}

// -----------------------------------------------------------------------------
// Minimal built-in fallback page, used only when LittleFS is empty/unavailable.
// Upload the real dashboard (repository "www/" folder or
// https://github.com/AJ-alexx/xiao-breezeGS-handymap) to LittleFS to replace this.
// -----------------------------------------------------------------------------
const char FALLBACK_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>BreezeGS</title>
<style>body{font-family:sans-serif;margin:2em;background:#111;color:#eee}
a{color:#4ea1ff}code{background:#222;padding:2px 6px;border-radius:4px}</style>
</head><body>
<h1>xiao-breezeGS-full</h1>
<p>LittleFS web UI files were not found.</p>
<p>Copy the prepared <code>data/</code> folder from this repository (or regenerate
it from <code>www/</code>) next to this sketch and flash it with the LittleFS upload
tool - see the comments at the top of this .ino file.</p>
<p>Meanwhile, live status is available at <a href="/api/status">/api/status</a>.</p>
</body></html>
)HTML";

void copyText(char* dst, size_t dstSize, const char* src) {
  if (!dst || dstSize == 0) return;
  strncpy(dst, src ? src : "", dstSize - 1);
  dst[dstSize - 1] = '\0';
}

void applyDefaultSettings() {
  copyText(settings.wifi_ssid, sizeof(settings.wifi_ssid), Config::WIFI_SSID);
  copyText(settings.wifi_password, sizeof(settings.wifi_password), Config::WIFI_PASSWORD);
  copyText(settings.ap_ssid, sizeof(settings.ap_ssid), Config::AP_SSID);
  copyText(settings.ap_password, sizeof(settings.ap_password), Config::AP_PASSWORD);
  settings.keepAP = true;
  copyText(settings.deviceName, sizeof(settings.deviceName), Config::DEVICE_NAME);
  settings.latitude = Config::LATITUDE;
  settings.longitude = Config::LONGITUDE;
  settings.elevation = Config::ELEVATION_M;
  settings.sendAPRS = Config::SEND_APRS;
  copyText(settings.aprsServer, sizeof(settings.aprsServer), Config::APRS_SERVER);
  settings.aprsPort = Config::APRS_PORT;
  settings.batteryPowered = false;
  settings.sleepScheduleEnabled = false;
  copyText(settings.sleepOffTime, sizeof(settings.sleepOffTime), "23:00");
  copyText(settings.sleepOnTime, sizeof(settings.sleepOnTime), "06:00");
  settings.sendBreezedude = false;
  settings.autoUpdate = false;
  copyText(settings.updateBranch, sizeof(settings.updateBranch), "stable");
}

#if RX_DIAG_MODE
namespace RxDiag {
  static constexpr size_t FANET_HEADER_LEN = 4u;
  static constexpr size_t WEATHER_BASE_LEN = FANET_HEADER_LEN + 1u + 3u + 3u;
  static constexpr size_t TRACKING_MIN_LEN = FANET_HEADER_LEN + 11u;
  static constexpr size_t GROUND_TRACKING_MIN_LEN = FANET_HEADER_LEN + 7u;
  static constexpr size_t NAME_MAX_LEN = 64u;
  static uint32_t eventCount = 0;
}

String rxDiagHexDump(const uint8_t* data, size_t len) {
  String out;
  if (!data || len == 0) return out;
  out.reserve(len * 3u);
  char chunk[4];
  for (size_t i = 0; i < len; ++i) {
    snprintf(chunk, sizeof(chunk), "%02X", data[i]);
    if (i > 0) out += ' ';
    out += chunk;
  }
  return out;
}

const char* rxDiagFanetTypeName(uint8_t type) {
  switch (type) {
    case 0x01: return "tracking";
    case 0x02: return "name";
    case 0x04: return "weather";
    case 0x07: return "ground-tracking";
    case 0x0A: return "hw-info";
    default:   return "unknown";
  }
}

void rxDiagLogReject(const char* parser, const String& reason) {
#if RX_DIAG_LOG_REJECT_REASONS
  Serial.printf("[RXDIAG] %lu ms reject %s: %s\n",
                (unsigned long)millis(), parser, reason.c_str());
#else
  (void)parser;
  (void)reason;
#endif
}

void rxDiagInspectWeather(const uint8_t* buf, size_t len) {
  if (!buf || len < RxDiag::WEATHER_BASE_LEN) {
    rxDiagLogReject("weather", String("base payload too short (need at least ") +
                                  String((unsigned)RxDiag::WEATHER_BASE_LEN) +
                                  ", got " + String((unsigned)len) + ")");
    return;
  }

  size_t idx = RxDiag::FANET_HEADER_LEN;
  const uint8_t flags = buf[idx++];
  idx += 6u;

  if ((flags & 0x40u) && (idx + 1u) > len) {
    rxDiagLogReject("weather", "temp flag set but temperature byte missing");
    return;
  }
  if (flags & 0x40u) idx += 1u;

  if ((flags & 0x20u) && (idx + 3u) > len) {
    rxDiagLogReject("weather", "wind flag set but heading/speed/gust bytes missing");
    return;
  }
  if (flags & 0x20u) idx += 3u;

  if ((flags & 0x10u) && (idx + 1u) > len) {
    rxDiagLogReject("weather", "humidity flag set but humidity byte missing");
    return;
  }
  if (flags & 0x10u) idx += 1u;

  if ((flags & 0x08u) && (idx + 2u) > len) {
    rxDiagLogReject("weather", "baro flag set but pressure bytes missing");
    return;
  }
  if (flags & 0x08u) idx += 2u;

  if ((flags & 0x02u) && (idx + 1u) > len) {
    rxDiagLogReject("weather", "state-of-charge flag set but charge byte missing");
    return;
  }
  if (flags & 0x02u) idx += 1u;

  Serial.printf("[RXDIAG] %lu ms weather layout OK, flags=0x%02X, parsed-bytes=%u/%u\n",
                (unsigned long)millis(), flags, (unsigned)idx, (unsigned)len);
}

void rxDiagInspectTracking(const uint8_t* buf, size_t len) {
  if (!buf || len < RxDiag::TRACKING_MIN_LEN) {
    rxDiagLogReject("tracking", String("payload too short (need at least ") +
                                   String((unsigned)RxDiag::TRACKING_MIN_LEN) +
                                   ", got " + String((unsigned)len) + ")");
    return;
  }

  const uint8_t speedByte = buf[12];
  float speedKmh = (speedByte & 0x7Fu) * 0.5f;
  if (speedByte & 0x80u) speedKmh *= 5.0f;
  if (speedKmh > 315.0f) {
    rxDiagLogReject("tracking", String("speed decode exceeds parser limit: ") + String(speedKmh, 1) + " km/h");
    return;
  }

  Serial.printf("[RXDIAG] %lu ms tracking layout OK, speed=%.1f km/h\n",
                (unsigned long)millis(), speedKmh);
}

void rxDiagInspectGroundTracking(const uint8_t* buf, size_t len) {
  if (!buf || len < RxDiag::GROUND_TRACKING_MIN_LEN) {
    rxDiagLogReject("ground-tracking", String("payload too short (need at least ") +
                                          String((unsigned)RxDiag::GROUND_TRACKING_MIN_LEN) +
                                          ", got " + String((unsigned)len) + ")");
    return;
  }

  Serial.printf("[RXDIAG] %lu ms ground-tracking layout OK\n", (unsigned long)millis());
}

void rxDiagInspectName(const uint8_t* buf, size_t len) {
  if (!buf || len <= RxDiag::FANET_HEADER_LEN) {
    rxDiagLogReject("name", "payload missing name bytes");
    return;
  }

  const size_t nameLen = len - RxDiag::FANET_HEADER_LEN;
  if (nameLen > RxDiag::NAME_MAX_LEN) {
    rxDiagLogReject("name", String("name too long (max ") + String((unsigned)RxDiag::NAME_MAX_LEN) +
                             ", got " + String((unsigned)nameLen) + ")");
    return;
  }

  Serial.printf("[RXDIAG] %lu ms name layout OK, name-bytes=%u\n",
                (unsigned long)millis(), (unsigned)nameLen);
}

void rxDiagInspectHwInfo(const uint8_t* buf, size_t len) {
  if (!buf || len < (RxDiag::FANET_HEADER_LEN + 1u)) {
    rxDiagLogReject("hw-info", "payload missing subheader byte");
    return;
  }

  size_t idx = RxDiag::FANET_HEADER_LEN;
  const uint8_t subHeader = buf[idx++];

  if ((subHeader & 0x40u) && (idx + 3u) > len) {
    rxDiagLogReject("hw-info", "build-date flag set but device/build bytes missing");
    return;
  }
  if (subHeader & 0x40u) idx += 3u;

  if ((subHeader & 0x20u) && (idx + 3u) > len) {
    rxDiagLogReject("hw-info", "ICAO flag set but ICAO bytes missing");
    return;
  }
  if (subHeader & 0x20u) idx += 3u;

  if ((subHeader & 0x10u) && (idx + 2u) > len) {
    rxDiagLogReject("hw-info", "uptime flag set but uptime bytes missing");
    return;
  }
  if (subHeader & 0x10u) idx += 2u;

  if ((subHeader & 0x08u) && (idx + 4u) > len) {
    rxDiagLogReject("hw-info", "RX-RSSI flag set but RSSI/source bytes missing");
    return;
  }
  if (subHeader & 0x08u) idx += 4u;

  if ((subHeader & 0x01u) && (idx + 1u) > len) {
    rxDiagLogReject("hw-info", "extended-header flag set but ext-header byte missing");
    return;
  }
  if (subHeader & 0x01u) idx += 1u;

  Serial.printf("[RXDIAG] %lu ms hw-info layout OK, subheader=0x%02X, parsed-bytes=%u/%u\n",
                (unsigned long)millis(), subHeader, (unsigned)idx, (unsigned)len);
}

void rxDiagInspectPacket(const uint8_t* buf, size_t len) {
  if (!buf || len == 0) {
    rxDiagLogReject("fanet", "empty payload after successful read");
    return;
  }

  if (len < RxDiag::FANET_HEADER_LEN) {
    rxDiagLogReject("fanet", String("packet shorter than FANET header: ") + String((unsigned)len) + " bytes");
    return;
  }

  const uint8_t type = buf[0] & 0x3Fu;
  Serial.printf("[RXDIAG] %lu ms FANET type=%s(0x%02X)\n",
                (unsigned long)millis(), rxDiagFanetTypeName(type), type);

  switch (type) {
    case 0x01:
      rxDiagInspectTracking(buf, len);
      break;
    case 0x02:
      rxDiagInspectName(buf, len);
      break;
    case 0x04:
      rxDiagInspectWeather(buf, len);
      break;
    case 0x07:
      rxDiagInspectGroundTracking(buf, len);
      break;
    case 0x0A:
      rxDiagInspectHwInfo(buf, len);
      break;
    default:
      Serial.printf("[RXDIAG] %lu ms unhandled FANET type kept for raw analysis\n",
                    (unsigned long)millis());
      break;
  }
}
#endif

void loadSettings() {
  applyDefaultSettings();
  preferences.begin("gs_config", true);
  String value = preferences.getString("wifi_ssid", settings.wifi_ssid);
  copyText(settings.wifi_ssid, sizeof(settings.wifi_ssid), value.c_str());
  value = preferences.getString("wifi_password", settings.wifi_password);
  copyText(settings.wifi_password, sizeof(settings.wifi_password), value.c_str());
  value = preferences.getString("ap_ssid", settings.ap_ssid);
  copyText(settings.ap_ssid, sizeof(settings.ap_ssid), value.c_str());
  value = preferences.getString("ap_password", settings.ap_password);
  copyText(settings.ap_password, sizeof(settings.ap_password), value.c_str());
  settings.keepAP = preferences.getBool("keepAP", settings.keepAP);
  value = preferences.getString("deviceName", settings.deviceName);
  copyText(settings.deviceName, sizeof(settings.deviceName), value.c_str());
  settings.latitude = preferences.getFloat("lat", settings.latitude);
  settings.longitude = preferences.getFloat("lon", settings.longitude);
  settings.elevation = preferences.getInt("elevation", settings.elevation);
  settings.sendAPRS = preferences.getBool("sendAPRS", settings.sendAPRS);
  value = preferences.getString("aprsServer", settings.aprsServer);
  copyText(settings.aprsServer, sizeof(settings.aprsServer), value.c_str());
  settings.aprsPort = preferences.getInt("aprsPort", settings.aprsPort);
  settings.batteryPowered = preferences.getBool("batteryPowered", settings.batteryPowered);
  settings.sleepScheduleEnabled = preferences.getBool("sleepScheduleEnabled", settings.sleepScheduleEnabled);
  value = preferences.getString("sleepOffTime", settings.sleepOffTime);
  copyText(settings.sleepOffTime, sizeof(settings.sleepOffTime), value.c_str());
  value = preferences.getString("sleepOnTime", settings.sleepOnTime);
  copyText(settings.sleepOnTime, sizeof(settings.sleepOnTime), value.c_str());
  settings.sendBreezedude = preferences.getBool("sendBreezedude", settings.sendBreezedude);
  settings.autoUpdate = preferences.getBool("autoUpdate", settings.autoUpdate);
  value = preferences.getString("updateBranch", settings.updateBranch);
  copyText(settings.updateBranch, sizeof(settings.updateBranch), value.c_str());
  preferences.end();
}

void saveSettings() {
  preferences.begin("gs_config", false);
  preferences.putString("wifi_ssid", settings.wifi_ssid);
  preferences.putString("wifi_password", settings.wifi_password);
  preferences.putString("ap_ssid", settings.ap_ssid);
  preferences.putString("ap_password", settings.ap_password);
  preferences.putBool("keepAP", settings.keepAP);
  preferences.putString("deviceName", settings.deviceName);
  preferences.putFloat("lat", settings.latitude);
  preferences.putFloat("lon", settings.longitude);
  preferences.putInt("elevation", settings.elevation);
  preferences.putBool("sendAPRS", settings.sendAPRS);
  preferences.putString("aprsServer", settings.aprsServer);
  preferences.putInt("aprsPort", settings.aprsPort);
  preferences.putBool("batteryPowered", settings.batteryPowered);
  preferences.putBool("sleepScheduleEnabled", settings.sleepScheduleEnabled);
  preferences.putString("sleepOffTime", settings.sleepOffTime);
  preferences.putString("sleepOnTime", settings.sleepOnTime);
  preferences.putBool("sendBreezedude", settings.sendBreezedude);
  preferences.putBool("autoUpdate", settings.autoUpdate);
  preferences.putString("updateBranch", settings.updateBranch);
  preferences.end();
}

void sendSettingsPayload(AsyncWebSocketClient* client) {
  JsonDocument resp;
  resp["deviceName"] = settings.deviceName;
  resp["lon"] = settings.longitude;
  resp["lat"] = settings.latitude;
  resp["elevation"] = settings.elevation;
  resp["batteryPowered"] = settings.batteryPowered;
  resp["sleepScheduleEnabled"] = settings.sleepScheduleEnabled;
  resp["sleepOffTime"] = settings.sleepOffTime;
  resp["sleepOnTime"] = settings.sleepOnTime;
  resp["sendAPRS"] = settings.sendAPRS;
  resp["aprsServer"] = settings.aprsServer;
  resp["aprsPort"] = settings.aprsPort;
  resp["sendBreezedude"] = settings.sendBreezedude;
  resp["autoUpdate"] = settings.autoUpdate;
  resp["updateBranch"] = settings.updateBranch;
  String out;
  serializeJson(resp, out);
  client->text(out);
}

void sendWifiPayload(AsyncWebSocketClient* client) {
  JsonDocument resp;
  resp["ap_ssid"] = settings.ap_ssid;
  resp["ap_password"] = settings.ap_password;
  resp["sta_ssid"] = settings.wifi_ssid;
  resp["sta_password"] = settings.wifi_password;
  resp["keepAP"] = settings.keepAP;
  String out;
  serializeJson(resp, out);
  client->text(out);
}

// -----------------------------------------------------------------------------
// LoRa / FANET radio init
// -----------------------------------------------------------------------------
void logRadioPins() {
  Serial.printf("[LoRa] Pins CS=%d DIO1=%d RST=%d BUSY=%d RF_SW=%d MOSI=%d MISO=%d SCK=%d\n",
                PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RESET, PIN_LORA_BUSY, PIN_RF_SWITCH,
                PIN_LORA_MOSI, PIN_LORA_MISO, PIN_LORA_SCK);
}

bool waitForRadioBusyLow(uint32_t timeoutMs) {
  const uint32_t startMs = millis();
  while (digitalRead(PIN_LORA_BUSY) == HIGH) {
    if (millis() - startMs >= timeoutMs) {
      Serial.printf("[LoRa] BUSY timeout after %lu ms\n",
                    (unsigned long)(millis() - startMs));
      return false;
    }
    delay(1);
  }

  Serial.printf("[LoRa] BUSY became low after %lu ms\n",
                (unsigned long)(millis() - startMs));
  return true;
}

bool initRadio() {
  pinMode(PIN_RF_SWITCH, OUTPUT);
  digitalWrite(PIN_RF_SWITCH, HIGH); // enable RF switch on Wio-SX1262
  delay(10);

  pinMode(PIN_LORA_BUSY, INPUT);
  pinMode(PIN_LORA_DIO1, INPUT);
  pinMode(PIN_LORA_RESET, OUTPUT);

  logRadioPins();

  digitalWrite(PIN_LORA_RESET, LOW);
  delay(20);
  digitalWrite(PIN_LORA_RESET, HIGH);
  delay(30);

  if (!waitForRadioBusyLow(200)) {
    Serial.println("[LoRa] BUSY did not clear before init");
  }

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_CS);
  SPI.setFrequency(2000000);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  Serial.println("[LoRa] SPI configured: 2MHz, MODE0, MSB-first");

  radio = SX1262(new Module(PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RESET, PIN_LORA_BUSY));
  radio.setRfSwitchPins(PIN_RF_SWITCH, RADIOLIB_NC);

  int state = radio.begin(Config::LORA_FREQUENCY_MHZ,
                          Config::LORA_BANDWIDTH_KHZ,
                          Config::LORA_SPREADING_FACTOR,
                          Config::LORA_CODING_RATE,
                          LORA_SYNCWORD,
                          Config::LORA_TX_POWER_DBM);

  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] init failed, code %d\n", state);
    return false;
  }

  radio.setDio1Action(onRadioIrq);
  state = radio.startReceive();
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] startReceive failed, code %d\n", state);
    return false;
  }

  Serial.println("[LoRa] SX1262 initialized, listening...");
  return true;
}

void handleRadioPacket() {
  receivedFlag = false;

#if RX_DIAG_MODE
  RxDiag::eventCount++;
  Serial.printf("[RXDIAG] %lu ms receive event #%lu\n",
                (unsigned long)millis(), (unsigned long)RxDiag::eventCount);
#endif

  uint8_t buf[256];
  int len = radio.getPacketLength();
  if (len <= 0 || len > (int)sizeof(buf)) {
#if RX_DIAG_MODE
    Serial.printf("[RXDIAG] %lu ms invalid packet length from radio: %d\n",
                  (unsigned long)millis(), len);
#endif
    radio.startReceive();
    return;
  }

  int state = radio.readData(buf, len);
  if (state == RADIOLIB_ERR_NONE) {
    rxCount++;
    lastRssi = radio.getRSSI();
    lastSnr = radio.getSNR();

    Serial.printf("[LoRa] RX #%lu, %d bytes, RSSI %.1f dBm, SNR %.1f dB\n",
                  (unsigned long)rxCount, len, lastRssi, lastSnr);

#if RX_DIAG_MODE
    const int firstByte = (len > 0) ? buf[0] : -1;
    const uint8_t fanetType = (len > 0) ? (buf[0] & 0x3Fu) : 0xFFu;
    Serial.printf("[RXDIAG] %lu ms readData OK: len=%d, RSSI=%.1f dBm, SNR=%.1f dB, first=0x%02X, type=%s(0x%02X)\n",
                  (unsigned long)millis(),
                  len,
                  lastRssi,
                  lastSnr,
                  firstByte >= 0 ? firstByte : 0,
                  rxDiagFanetTypeName(fanetType),
                  fanetType);
    Serial.printf("[RXDIAG] %lu ms payload hex: %s\n",
                  (unsigned long)millis(),
                  rxDiagHexDump(buf, (size_t)len).c_str());
    rxDiagInspectPacket(buf, (size_t)len);
#endif

    // Push a small JSON event to any connected dashboard clients over WebSocket
    JsonDocument doc;
    doc["type"] = "lora_rx";
    doc["count"] = rxCount;
    doc["rssi"] = lastRssi;
    doc["snr"] = lastSnr;
    doc["len"] = len;
    String out;
    serializeJson(doc, out);
    ws.textAll(out);
  } else {
    if (state == RADIOLIB_ERR_CRC_MISMATCH) {
      #if RX_DIAG_MODE
      Serial.println("[LoRa] read error: CRC mismatch");
      Serial.printf("[RXDIAG] %lu ms readData failed: CRC mismatch (len=%d)\n",
                    (unsigned long)millis(), len);
      #else
      Serial.printf("[LoRa] read error, code %d\n", state);
      #endif
    } else {
      Serial.printf("[LoRa] read error, code %d\n", state);
#if RX_DIAG_MODE
      Serial.printf("[RXDIAG] %lu ms readData failed: RadioLib error %d (len=%d)\n",
                    (unsigned long)millis(), state, len);
#endif
    }
  }

  radio.startReceive();
}

// -----------------------------------------------------------------------------
// WiFi
// -----------------------------------------------------------------------------
void initWiFi() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(settings.ap_ssid, settings.ap_password);
  Serial.printf("[WiFi] AP started: %s (IP: %s)\n",
                settings.ap_ssid, WiFi.softAPIP().toString().c_str());

  if (strlen(settings.wifi_ssid) > 0) {
    WiFi.begin(settings.wifi_ssid, settings.wifi_password);
    Serial.printf("[WiFi] Connecting to %s ...\n", settings.wifi_ssid);
  }

  // Simple captive-portal style DNS redirect on the AP interface
  dnsServer.start(53, "*", WiFi.softAPIP());
}

// -----------------------------------------------------------------------------
// OTA (wireless firmware update via Arduino IDE / arduino-cli)
// -----------------------------------------------------------------------------
void initOTA() {
  ArduinoOTA.setHostname(settings.deviceName);
  ArduinoOTA.onStart([]() {
    Serial.println("[OTA] Update starting...");
    ws.textAll("{\"type\":\"ota_progress\",\"percent\":0}");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("[OTA] Update complete.");
    ws.textAll("{\"type\":\"ota_progress\",\"percent\":100}");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    int percent = (progress * 100) / total;
    Serial.printf("[OTA] Progress: %d%%\r", percent);
    char msg[48];
    snprintf(msg, sizeof(msg), "{\"type\":\"ota_progress\",\"percent\":%d}", percent);
    ws.textAll(msg);
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("[OTA] Error[%u]\n", error);
  });
  ArduinoOTA.begin();
  Serial.println("[OTA] Ready (Arduino IDE: Tools -> Port -> network port)");
}

// -----------------------------------------------------------------------------
// Very small APRS-IS beacon (minimal position report), sent only if
// Config::SEND_APRS is true and the device is connected to WiFi (STA).
// -----------------------------------------------------------------------------
void sendAprsBeaconIfDue() {
  if (!settings.sendAPRS) return;
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastAprsBeaconMs < 5UL * 60UL * 1000UL && lastAprsBeaconMs != 0) return;

  if (!aprsClient.connect(settings.aprsServer, settings.aprsPort)) {
    Serial.println("[APRS] connect failed");
    return;
  }

  aprsClient.printf("user %s pass -1 vers xiao-breezeGS-full %s\r\n",
                     settings.deviceName, FW_VERSION);

  auto toAprsLat = [](float lat) {
    char dir = lat >= 0 ? 'N' : 'S';
    lat = fabs(lat);
    int deg = (int)lat;
    float min = (lat - deg) * 60.0f;
    char out[16];
    snprintf(out, sizeof(out), "%02d%05.2f%c", deg, min, dir);
    return String(out);
  };
  auto toAprsLon = [](float lon) {
    char dir = lon >= 0 ? 'E' : 'W';
    lon = fabs(lon);
    int deg = (int)lon;
    float min = (lon - deg) * 60.0f;
    char out[16];
    snprintf(out, sizeof(out), "%03d%05.2f%c", deg, min, dir);
    return String(out);
  };

  aprsClient.printf(">%s/%s>APRS,TCPIP*:!%s/%sOBreezeGS full v%s\r\n",
                     settings.deviceName, settings.deviceName,
                     toAprsLat(settings.latitude).c_str(),
                     toAprsLon(settings.longitude).c_str(),
                     FW_VERSION);

  aprsClient.stop();
  lastAprsBeaconMs = millis();
  Serial.println("[APRS] Beacon sent");
}

// -----------------------------------------------------------------------------
// Web server: status/config JSON API + static dashboard files from LittleFS
// -----------------------------------------------------------------------------
void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
               AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    Serial.printf("[WS] client #%u connected\n", client->id());
  } else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("[WS] client #%u disconnected\n", client->id());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = static_cast<AwsFrameInfo*>(arg);
    if (!info || info->opcode != WS_TEXT || !info->final || info->index != 0 || info->len != len) return;

    String payload;
    payload.reserve(len + 1);
    for (size_t i = 0; i < len; i++) payload += static_cast<char>(data[i]);

    JsonDocument doc;
    if (deserializeJson(doc, payload) != DeserializationError::Ok) {
      client->text("{\"error\":\"Invalid JSON\"}");
      return;
    }

    const char* cmd = doc["cmd"] | "";
    if (strcmp(cmd, "get_info") == 0) {
      JsonDocument resp;
      resp["version"] = FW_VERSION;
      resp["compileTime"] = String(__DATE__) + " " + String(__TIME__);
      resp["uptime"] = String(millis() / 1000) + " s";
      resp["sta_status"] = WiFi.status() == WL_CONNECTED ? "connected" : "disconnected";
      resp["sta_ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
      resp["sta_rssi"] = WiFi.status() == WL_CONNECTED ? String(WiFi.RSSI()) + " dBm" : "-";
      resp["internet_connection"] = WiFi.status() == WL_CONNECTED ? "connected" : "disconnected";
      resp["aprs_status"] = settings.sendAPRS ? "enabled" : "disabled";
      resp["fanet_rx"] = rxCount;
      String out;
      serializeJson(resp, out);
      client->text(out);
    } else if (strcmp(cmd, "get_wifi") == 0) {
      sendWifiPayload(client);
    } else if (strcmp(cmd, "get_settings") == 0) {
      sendSettingsPayload(client);
    } else if (strcmp(cmd, "save_wifi") == 0) {
      const char* staSsid = doc["sta_ssid"] | settings.wifi_ssid;
      const char* staPass = doc["sta_password"] | settings.wifi_password;
      const char* apSsid = doc["ap_ssid"] | settings.ap_ssid;
      const char* apPass = doc["ap_password"] | settings.ap_password;
      copyText(settings.wifi_ssid, sizeof(settings.wifi_ssid), staSsid);
      copyText(settings.wifi_password, sizeof(settings.wifi_password), staPass);
      copyText(settings.ap_ssid, sizeof(settings.ap_ssid), apSsid);
      copyText(settings.ap_password, sizeof(settings.ap_password), apPass);
      settings.keepAP = doc["keepAP"].isNull() ? settings.keepAP : doc["keepAP"].as<bool>();
      saveSettings();
      WiFi.softAPdisconnect(true);
      delay(50);
      WiFi.softAP(settings.ap_ssid, settings.ap_password);
      if (strlen(settings.wifi_ssid) > 0) {
        WiFi.disconnect();
        delay(50);
        WiFi.begin(settings.wifi_ssid, settings.wifi_password);
      }
      client->text("{\"msg\":\"WiFi settings saved\"}");
      sendWifiPayload(client);
    } else if (strcmp(cmd, "save_settings") == 0) {
      copyText(settings.deviceName, sizeof(settings.deviceName), doc["deviceName"] | settings.deviceName);
      settings.longitude = doc["lon"].isNull() ? settings.longitude : doc["lon"].as<float>();
      settings.latitude = doc["lat"].isNull() ? settings.latitude : doc["lat"].as<float>();
      settings.elevation = doc["elevation"].isNull() ? settings.elevation : doc["elevation"].as<int>();
      settings.batteryPowered = doc["batteryPowered"].isNull() ? settings.batteryPowered : doc["batteryPowered"].as<bool>();
      settings.sleepScheduleEnabled = doc["sleepScheduleEnabled"].isNull() ? settings.sleepScheduleEnabled : doc["sleepScheduleEnabled"].as<bool>();
      copyText(settings.sleepOffTime, sizeof(settings.sleepOffTime), doc["sleepOffTime"] | settings.sleepOffTime);
      copyText(settings.sleepOnTime, sizeof(settings.sleepOnTime), doc["sleepOnTime"] | settings.sleepOnTime);
      settings.sendAPRS = doc["sendAPRS"].isNull() ? settings.sendAPRS : doc["sendAPRS"].as<bool>();
      copyText(settings.aprsServer, sizeof(settings.aprsServer), doc["aprsServer"] | settings.aprsServer);
      settings.aprsPort = doc["aprsPort"].isNull() ? settings.aprsPort : doc["aprsPort"].as<int>();
      settings.sendBreezedude = doc["sendBreezedude"].isNull() ? settings.sendBreezedude : doc["sendBreezedude"].as<bool>();
      settings.autoUpdate = doc["autoUpdate"].isNull() ? settings.autoUpdate : doc["autoUpdate"].as<bool>();
      copyText(settings.updateBranch, sizeof(settings.updateBranch), doc["updateBranch"] | settings.updateBranch);
      saveSettings();
      ArduinoOTA.setHostname(settings.deviceName);
      client->text("{\"msg\":\"Settings saved\"}");
      sendSettingsPayload(client);
    } else if (strcmp(cmd, "wifi_scan") == 0) {
      client->text("{\"error\":\"WiFi scan not supported in this firmware build\"}");
    } else if (strcmp(cmd, "reboot") == 0) {
      client->text("{\"msg\":\"rebooting...\"}");
      delay(20);
      ESP.restart();
    } else {
      client->text("{\"error\":\"Unknown command\"}");
    }
  }
}

void initWebServer() {
  littlefsMounted = LittleFS.begin(FORMAT_LITTLEFS_IF_FAILED);
  if (!littlefsMounted) {
    Serial.println("[FS] LittleFS mount failed - serving fallback page only");
  }

  // Live JSON status, consumed by the dashboard (index.html/app.js)
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["fw_version"] = FW_VERSION;
    doc["device_name"] = settings.deviceName;
    doc["uptime_s"] = millis() / 1000;
    doc["wifi_connected"] = (WiFi.status() == WL_CONNECTED);
    doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    doc["lat"] = settings.latitude;
    doc["lon"] = settings.longitude;
    doc["elevation"] = settings.elevation;
    doc["lora_rx_count"] = rxCount;
    doc["lora_rssi"] = lastRssi;
    doc["lora_snr"] = lastSnr;
    doc["littlefs_mounted"] = littlefsMounted;

    String out;
    serializeJson(doc, out);
    request->send(200, "application/json", out);
  });

  server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["deviceName"] = settings.deviceName;
    doc["lat"] = settings.latitude;
    doc["lon"] = settings.longitude;
    doc["elevation"] = settings.elevation;
    doc["ap_ssid"] = settings.ap_ssid;
    doc["sta_ssid"] = settings.wifi_ssid;
    doc["keepAP"] = settings.keepAP;
    doc["sendAPRS"] = settings.sendAPRS;
    doc["aprsServer"] = settings.aprsServer;
    doc["aprsPort"] = settings.aprsPort;
    String out;
    serializeJson(doc, out);
    request->send(200, "application/json", out);
  });

  server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest* request) {
    request->send(409, "application/json", "{\"ok\":false,\"error\":\"Use WebSocket /ws commands save_settings/save_wifi\"}");
  });

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  if (littlefsMounted && (LittleFS.exists("/index.html") || LittleFS.exists("/index.html.gz"))) {
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
    Serial.println("[WEB] Serving dashboard from LittleFS (/)");
  } else {
    server.onNotFound([](AsyncWebServerRequest* request) {
      request->send(200, "text/html", FALLBACK_HTML);
    });
    Serial.println("[WEB] LittleFS web UI not found - serving fallback page");
  }

  server.begin();
  Serial.println("[WEB] HTTP server started on port 80");
}

// -----------------------------------------------------------------------------
// setup() / loop()
// -----------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.printf("xiao-breezeGS-full v%s starting...\n", FW_VERSION);

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH); // active LOW -> off
  pinMode(PIN_USERBTN, INPUT_PULLUP);

  loadSettings();
  initWiFi();
  initOTA();
  initWebServer();

  if (!initRadio()) {
    Serial.println("[LoRa] WARNING: radio init failed, check wiring/pins");
  }

  Serial.println("Setup complete. Dashboard available at http://<device-ip>/");
}

void loop() {
  ArduinoOTA.handle();
  dnsServer.processNextRequest();

  if (receivedFlag) {
    handleRadioPacket();
  }

  sendAprsBeaconIfDue();

  // Heartbeat LED blink so you can see the device is alive without Serial
  static uint32_t lastBlink = 0;
  if (millis() - lastBlink > 2000) {
    lastBlink = millis();
    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
  }

  // Periodically clean up stale WebSocket clients
  static uint32_t lastWsCleanup = 0;
  if (millis() - lastWsCleanup > 5000) {
    lastWsCleanup = millis();
    ws.cleanupClients();
  }
}
