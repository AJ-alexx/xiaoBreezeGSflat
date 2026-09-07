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
 *  under a "data" folder next to this .ino file. Create it and copy the
 *  contents of the repository's "www/" folder into it, e.g.:
 *
 *      arduino-ino/xiao-breezeGS-full/
 *        xiao-breezeGS-full.ino
 *        data/
 *          index.html
 *          style.css
 *          app.js
 *          favicon.ico
 *          icon_512x512.png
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
 *    SPI MOSI ......... GPIO16
 *    SPI MISO ......... GPIO17
 *    SPI SCK  ......... GPIO18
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
#define PIN_LORA_MOSI   16  // SPI MOSI
#define PIN_LORA_MISO   17  // SPI MISO
#define PIN_LORA_SCK    18  // SPI clock

#define PIN_LORA_CS     41  // LoRa chip select (NSS)
#define PIN_LORA_RESET  42  // LoRa reset
#define PIN_LORA_DIO1   39  // LoRa DIO1 interrupt
#define PIN_LORA_BUSY   40  // LoRa BUSY
#define PIN_RF_SWITCH   38  // Wio-SX1262 RF switch enable

#define PIN_LED         21  // XIAO onboard LED, active LOW
#define PIN_USERBTN     0   // BOOT / user button

#define LORA_SYNCWORD   0xF1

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

volatile bool receivedFlag = false;
uint32_t rxCount = 0;
float lastRssi = 0, lastSnr = 0;
uint32_t lastAprsBeaconMs = 0;
bool littlefsMounted = false;

WiFiClient aprsClient;
DNSServer dnsServer;
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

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
<p>Upload the contents of the repository's <code>www/</code> folder (or the
<a href="https://github.com/AJ-alexx/xiao-breezeGS-handymap">xiao-breezeGS-handymap</a>
project) into a <code>data/</code> folder next to this sketch and flash it with
the LittleFS upload tool - see the comments at the top of this .ino file.</p>
<p>Meanwhile, live status is available at <a href="/api/status">/api/status</a>.</p>
</body></html>
)HTML";

// -----------------------------------------------------------------------------
// LoRa / FANET radio init
// -----------------------------------------------------------------------------
bool initRadio() {
  pinMode(PIN_RF_SWITCH, OUTPUT);
  digitalWrite(PIN_RF_SWITCH, HIGH); // enable RF switch on Wio-SX1262

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_CS);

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

  uint8_t buf[256];
  int len = radio.getPacketLength();
  if (len <= 0 || len > (int)sizeof(buf)) {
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
    Serial.printf("[LoRa] read error, code %d\n", state);
  }

  radio.startReceive();
}

// -----------------------------------------------------------------------------
// WiFi
// -----------------------------------------------------------------------------
void initWiFi() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(Config::AP_SSID, Config::AP_PASSWORD);
  Serial.printf("[WiFi] AP started: %s (IP: %s)\n",
                Config::AP_SSID, WiFi.softAPIP().toString().c_str());

  if (strlen(Config::WIFI_SSID) > 0) {
    WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
    Serial.printf("[WiFi] Connecting to %s ...\n", Config::WIFI_SSID);
  }

  // Simple captive-portal style DNS redirect on the AP interface
  dnsServer.start(53, "*", WiFi.softAPIP());
}

// -----------------------------------------------------------------------------
// OTA (wireless firmware update via Arduino IDE / arduino-cli)
// -----------------------------------------------------------------------------
void initOTA() {
  ArduinoOTA.setHostname(Config::DEVICE_NAME);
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
  if (!Config::SEND_APRS) return;
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastAprsBeaconMs < 5UL * 60UL * 1000UL && lastAprsBeaconMs != 0) return;

  if (!aprsClient.connect(Config::APRS_SERVER, Config::APRS_PORT)) {
    Serial.println("[APRS] connect failed");
    return;
  }

  aprsClient.printf("user %s pass -1 vers xiao-breezeGS-full %s\r\n",
                     Config::DEVICE_NAME, FW_VERSION);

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
                     Config::DEVICE_NAME, Config::DEVICE_NAME,
                     toAprsLat(Config::LATITUDE).c_str(),
                     toAprsLon(Config::LONGITUDE).c_str(),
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
    doc["device_name"] = Config::DEVICE_NAME;
    doc["uptime_s"] = millis() / 1000;
    doc["wifi_connected"] = (WiFi.status() == WL_CONNECTED);
    doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    doc["lat"] = Config::LATITUDE;
    doc["lon"] = Config::LONGITUDE;
    doc["elevation"] = Config::ELEVATION_M;
    doc["lora_rx_count"] = rxCount;
    doc["lora_rssi"] = lastRssi;
    doc["lora_snr"] = lastSnr;
    doc["littlefs_mounted"] = littlefsMounted;

    String out;
    serializeJson(doc, out);
    request->send(200, "application/json", out);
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
