/*
 * =============================================================================
 *  xiao-breezeGS-minimal.ino
 * =============================================================================
 *  Minimal, headless BreezeGS-style FANET/LoRa ground station firmware for the
 *  Seeed Studio XIAO ESP32-S3 + Wio-SX1262 LoRa module.
 *
 *  This is a stand-alone, simplified re-implementation intended for the
 *  Arduino IDE (no PlatformIO required). It intentionally leaves out the
 *  web dashboard, LittleFS filesystem and the "handymap" web UI so that it
 *  compiles fast and has minimal dependencies. Use it for headless / CLI
 *  operation, debugging via Serial, or as a lightweight starting point.
 *
 *  Looking for the full dashboard/maps experience? Use "xiao-breezeGS-full.ino"
 *  in this same folder, or build the full project with PlatformIO:
 *      https://github.com/AJ-alexx/xiao-breezeGS
 *  Web dashboard source ("handymap"):
 *      https://github.com/AJ-alexx/xiao-breezeGS-handymap
 *
 * -----------------------------------------------------------------------------
 *  BOARD MANAGER SETUP (Arduino IDE)
 * -----------------------------------------------------------------------------
 *  1. File -> Preferences -> "Additional boards manager URLs":
 *       https://raw.githubusercontent.com/espressif/arduino-esp32/gh-storage/package_esp32_index.json
 *     (or the official one: https://espressif.github.io/arduino-esp32/package_esp32_index.json)
 *  2. Tools -> Board -> Boards Manager... -> search "esp32" -> install
 *     "esp32 by Espressif Systems" (version 2.0.14+ / 3.x supported).
 *  3. Tools -> Board -> esp32 -> "XIAO_ESP32S3"
 *  4. Tools -> USB CDC On Boot -> "Enabled"
 *  5. Tools -> Flash Size -> "8MB (64Mb)" (or whatever your board has)
 *  6. Tools -> Partition Scheme -> "Default 4MB with spiffs" or similar
 *     (LittleFS is not required for this minimal sketch).
 *  7. Connect the XIAO via USB-C, select the correct Port, then Upload.
 *
 * -----------------------------------------------------------------------------
 *  REQUIRED LIBRARIES (Library Manager: Sketch -> Include Library -> Manage Libraries)
 * -----------------------------------------------------------------------------
 *    - RadioLib               by Jan Gromes           (>= 7.1.1)
 *    - ArduinoJson             by Benoit Blanchon      (>= 7.0.0)
 *    - Time                    by Paul Stoffregen      (>= 1.6.1)
 *
 *  Or install from the command line with arduino-cli:
 *    arduino-cli lib install "RadioLib@7.1.1"
 *    arduino-cli lib install "ArduinoJson@7.0.0"
 *    arduino-cli lib install "Time@1.6.1"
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

// -----------------------------------------------------------------------------
// Firmware identification
// -----------------------------------------------------------------------------
#define FW_VERSION "0.6.7-minimal"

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
// CONFIGURATION - edit these values for your station, or override via
// Serial commands / your own Preferences based config UI.
// -----------------------------------------------------------------------------
namespace Config {
  // WiFi station (leave empty to skip joining a home network)
  const char* WIFI_SSID       = "";
  const char* WIFI_PASSWORD   = "";

  // WiFi access point (fallback / always-on)
  const char* AP_SSID         = "BD-Groundstation";
  const char* AP_PASSWORD     = "configureme";

  // Station position, used for APRS beaconing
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
uint32_t lastAprsBeaconMs = 0;
WiFiClient aprsClient;

void IRAM_ATTR onRadioIrq() {
  receivedFlag = true;
}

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
    Serial.printf("[LoRa] RX #%lu, %d bytes, RSSI %.1f dBm, SNR %.1f dB: ",
                  (unsigned long)rxCount, len, radio.getRSSI(), radio.getSNR());
    for (int i = 0; i < len; i++) {
      if (buf[i] < 0x10) Serial.print('0');
      Serial.print(buf[i], HEX);
      Serial.print(' ');
    }
    Serial.println();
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
}

// -----------------------------------------------------------------------------
// OTA (wireless firmware update via Arduino IDE / arduino-cli)
// -----------------------------------------------------------------------------
void initOTA() {
  ArduinoOTA.setHostname(Config::DEVICE_NAME);
  ArduinoOTA.onStart([]() { Serial.println("[OTA] Update starting..."); });
  ArduinoOTA.onEnd([]() { Serial.println("[OTA] Update complete."); });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("[OTA] Progress: %u%%\r", (progress * 100) / total);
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

  aprsClient.printf("user %s pass -1 vers xiao-breezeGS-minimal %s\r\n",
                     Config::DEVICE_NAME, FW_VERSION);

  // Convert decimal lat/lon to APRS DDMM.mmN/DDDMM.mmE format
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

  aprsClient.printf(">%s/%s>APRS,TCPIP*:!%s/%sOBreezeGS minimal v%s\r\n",
                     Config::DEVICE_NAME, Config::DEVICE_NAME,
                     toAprsLat(Config::LATITUDE).c_str(),
                     toAprsLon(Config::LONGITUDE).c_str(),
                     FW_VERSION);

  aprsClient.stop();
  lastAprsBeaconMs = millis();
  Serial.println("[APRS] Beacon sent");
}

// -----------------------------------------------------------------------------
// setup() / loop()
// -----------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.printf("xiao-breezeGS-minimal v%s starting...\n", FW_VERSION);

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH); // active LOW -> off
  pinMode(PIN_USERBTN, INPUT_PULLUP);

  initWiFi();
  initOTA();

  if (!initRadio()) {
    Serial.println("[LoRa] WARNING: radio init failed, check wiring/pins");
  }

  Serial.println("Setup complete. Listening for LoRa/FANET packets...");
}

void loop() {
  ArduinoOTA.handle();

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
}
