/*
 * =============================================================================
 *  tbeam_full_sx1262_868.ino
 * =============================================================================
 *  Receive-focused FANET LoRa sketch for the LILYGO T-Beam Meshtastic LoRa32
 *  868 MHz board with ESP32, AXP2101, GPS NEO-6M and SX1276/SX1262 support.
 *
 *  Serial output:
 *    - periodic plain-text debug lines
 *    - one JSON object per received packet
 *
 *  Required libraries:
 *    - RadioLib
 *    - TinyGPSPlus
 *    - ArduinoJson
 *    - XPowersLib
 * =============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <RadioLib.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>

// -----------------------------------------------------------------------------
// LoRa chip selection
//
// Change only ACTIVE_LORA_CHIP to switch between supported RadioLib drivers.
// Default is SX1276.
// -----------------------------------------------------------------------------
#define LORA_CHIP_SX1276                       1
#define LORA_CHIP_SX1262                       2

#ifndef ACTIVE_LORA_CHIP
#define ACTIVE_LORA_CHIP LORA_CHIP_SX1276
#endif

#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
  #define LORA_CHIP_NAME                       "SX1276"
  #define LORA_CHIP_SELECTOR_TEXT              "ACTIVE_LORA_CHIP=LORA_CHIP_SX1276"
  #define LORA_IRQ_LABEL                       "DIO0"
#elif ACTIVE_LORA_CHIP == LORA_CHIP_SX1262
  #define LORA_CHIP_NAME                       "SX1262"
  #define LORA_CHIP_SELECTOR_TEXT              "ACTIVE_LORA_CHIP=LORA_CHIP_SX1262"
  #define LORA_IRQ_LABEL                       "DIO1"
#else
  #error "Unsupported ACTIVE_LORA_CHIP"
#endif

// -----------------------------------------------------------------------------
// Board profile selection
//
// Change only ACTIVE_BOARD_PROFILE to switch between known wiring layouts.
// The default preserves the sketch's original board profile assumptions.
// -----------------------------------------------------------------------------
#define BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY    1
#define BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL  2
#define BOARD_PROFILE_TTGO_LORA32_SX1262          3

#ifndef ACTIVE_BOARD_PROFILE
#define ACTIVE_BOARD_PROFILE BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY
#endif

#define PIN_UNUSED          -1

#if ACTIVE_BOARD_PROFILE == BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY
  #define BOARD_PROFILE_NAME        "BOARD_PROFILE_TBEAM_AXP2101_V12_LEGACY"
  #define BOARD_PROFILE_LABEL       "T-Beam AXP2101 v1.2 legacy frontend"
  #define BOARD_PROFILE_NOTE        "Original board pin map; SX1262 mode drives RXEN/TXEN, SX1276 mode ignores them."
  #define BOARD_HAS_AXP2101         1
  #define PIN_I2C_SDA               21
  #define PIN_I2C_SCL               22
  #define PIN_GPS_RX                34
  #define PIN_GPS_TX                12
  #define PIN_LED                   4
  #define PIN_LORA_SCK              5
  #define PIN_LORA_MISO             19
  #define PIN_LORA_MOSI             27
  #define PIN_LORA_CS               18
  #define PIN_LORA_RST              23
  #if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
    #define PIN_LORA_IRQ            26
    #define PIN_LORA_DIO1           33
    #define PIN_LORA_BUSY           PIN_UNUSED
    #define PIN_LORA_RXEN           PIN_UNUSED
    #define PIN_LORA_TXEN           PIN_UNUSED
  #else
    #define PIN_LORA_IRQ            33
    #define PIN_LORA_DIO1           PIN_UNUSED
    #define PIN_LORA_BUSY           32
    #define PIN_LORA_RXEN           26
    #define PIN_LORA_TXEN           25
  #endif
#elif ACTIVE_BOARD_PROFILE == BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL
  #define BOARD_PROFILE_NAME        "BOARD_PROFILE_TBEAM_AXP2101_V12_OFFICIAL"
  #define BOARD_PROFILE_LABEL       "T-Beam AXP2101 v1.2 official pin map"
  #define BOARD_PROFILE_NOTE        "Matches LilyGO's official pin map; sketch does not drive RXEN/TXEN."
  #define BOARD_HAS_AXP2101         1
  #define PIN_I2C_SDA               21
  #define PIN_I2C_SCL               22
  #define PIN_GPS_RX                34
  #define PIN_GPS_TX                12
  #define PIN_LED                   4
  #define PIN_LORA_SCK              5
  #define PIN_LORA_MISO             19
  #define PIN_LORA_MOSI             27
  #define PIN_LORA_CS               18
  #define PIN_LORA_RST              23
  #if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
    #define PIN_LORA_IRQ            26
    #define PIN_LORA_DIO1           33
    #define PIN_LORA_BUSY           PIN_UNUSED
    #define PIN_LORA_RXEN           PIN_UNUSED
    #define PIN_LORA_TXEN           PIN_UNUSED
  #else
    #define PIN_LORA_IRQ            33
    #define PIN_LORA_DIO1           PIN_UNUSED
    #define PIN_LORA_BUSY           32
    #define PIN_LORA_RXEN           PIN_UNUSED
    #define PIN_LORA_TXEN           PIN_UNUSED
  #endif
#elif ACTIVE_BOARD_PROFILE == BOARD_PROFILE_TTGO_LORA32_SX1262
  #define BOARD_PROFILE_NAME        "BOARD_PROFILE_TTGO_LORA32_SX1262"
  #define BOARD_PROFILE_LABEL       "TTGO/T-Beam common pinout"
  #define BOARD_PROFILE_NOTE        "Common TTGO/T-Beam layout without AXP2101 rail setup or RXEN/TXEN driving."
  #define BOARD_HAS_AXP2101         0
  #define PIN_I2C_SDA               21
  #define PIN_I2C_SCL               22
  #define PIN_GPS_RX                34
  #define PIN_GPS_TX                12
  #define PIN_LED                   4
  #define PIN_LORA_SCK              5
  #define PIN_LORA_MISO             19
  #define PIN_LORA_MOSI             27
  #define PIN_LORA_CS               18
  #define PIN_LORA_RST              23
  #if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
    #define PIN_LORA_IRQ            26
    #define PIN_LORA_DIO1           33
    #define PIN_LORA_BUSY           PIN_UNUSED
    #define PIN_LORA_RXEN           PIN_UNUSED
    #define PIN_LORA_TXEN           PIN_UNUSED
  #else
    #define PIN_LORA_IRQ            33
    #define PIN_LORA_DIO1           PIN_UNUSED
    #define PIN_LORA_BUSY           32
    #define PIN_LORA_RXEN           PIN_UNUSED
    #define PIN_LORA_TXEN           PIN_UNUSED
  #endif
#else
  #error "Unsupported ACTIVE_BOARD_PROFILE"
#endif

#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_RESET_PIN      -1
#define OLED_I2C_ADDRESS    0x3C

#define GPS_BAUD_RATE       9600

#define LED_ON              LOW

namespace Config {
  // WiFi station (leave empty to skip joining a home network)
  const char* WIFI_SSID       = "";
  const char* WIFI_PASSWORD   = "";

  // WiFi access point (fallback / always-on)
  const char* AP_SSID         = "BD-Groundstation";
  const char* AP_PASSWORD     = "configureme";
  const bool KEEP_AP          = true;
}

// -----------------------------------------------------------------------------
// LoRa receive configuration
// -----------------------------------------------------------------------------
#define ENABLE_PROFILE_SCAN     1
#define DEBUG_INTERVAL_MS       5000UL
#define PROFILE_SCAN_IDLE_MS    20000UL
#define GPS_PUMP_BUDGET_MS      8UL
#define DISPLAY_REFRESH_MS      250UL
#define WX_RX_HOLD_MS           60000UL
#define WX_LINE_ALTERNATE_MS    1500UL
#define WX_DEBUG_INTERVAL_MS    5000UL
#define PILOT_HOLD_MS           5000UL
#define PILOT_PAGE_MS           10000UL
#define ALLOW_NON_FLYING_WHEN_SPACE 1
#define ENABLE_NEW_PILOT_POPUP  1
#define NEW_PILOT_POPUP_MS      1800UL
#define NEW_PILOT_BLINK_COUNT   1
#define NEW_PILOT_EVENT_COOLDOWN_MS 10000UL
#define BGSC_MARQUEE_PERIOD_MS  180000UL
#define BGSC_MARQUEE_STEP_MS    30UL
#define BGSC_MARQUEE_STEP_PX    2
#define BGSC_TEXT               "1.BGSC"
#define BGSC_TEXT_SIZE          5
#define LORA_SPI_FREQUENCY_HZ   4000000UL
constexpr uint32_t NEW_PILOT_BLINK_STEP_MS = 120UL;

constexpr uint8_t OLED_TEXT_CHAR_WIDTH = 6;
constexpr uint8_t OLED_PILOT_TEXT_SIZE = 1;
constexpr int8_t DISPLAY_TIME_OFFSET_HOURS = 2;
constexpr uint8_t WEATHER_DISPLAY_MAX_ROWS = 6;
constexpr size_t MIN_VISIBLE_NAME_CHARS_FOR_ELLIPSIS = 4;

struct RadioProfile {
  const char* name;
  float frequencyMhz;
  float bandwidthKhz;
  uint8_t spreadingFactor;
  uint8_t codingRate;
  uint8_t syncWord;
  bool crcEnabled;
};

const RadioProfile profiles[] = {
  { "fanet-primary", 868.2f, 250.0f, 7, 5, 0xF1, false },
  { "fanet-alt-sync", 868.2f, 250.0f, 7, 5, 0x12, false },
  { "fanet-alt-freq", 868.4f, 250.0f, 7, 5, 0xF1, false },
};

constexpr size_t PROFILE_COUNT = sizeof(profiles) / sizeof(profiles[0]);

HardwareSerial GPSSerial(1);
TinyGPSPlus gps;
XPowersPMU pmu;
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
SX1276 radio = new Module(PIN_LORA_CS, PIN_LORA_IRQ, PIN_LORA_RST, PIN_LORA_DIO1);
#else
SX1262 radio = new Module(PIN_LORA_CS, PIN_LORA_IRQ, PIN_LORA_RST, PIN_LORA_BUSY);
#endif
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);

volatile bool rxFlag = false;
volatile uint32_t irqCount = 0;

uint32_t rxOk = 0;
uint32_t rxErr = 0;
uint32_t rxCrc = 0;
uint32_t rxPoll = 0;
uint32_t profileSwitches = 0;

size_t activeProfile = 0;
uint32_t profileStartMs = 0;
uint32_t lastRxMs = 0;
uint32_t lastDebugMs = 0;
float lastRssi = NAN;
float lastSnr = NAN;
bool pmuReady = false;
bool displayReady = false;
bool wifiConnected = false;
bool wifiApStarted = false;
uint32_t wifiLastAttempt = 0;
uint32_t lastWiFiCheckMs = 0;
constexpr uint32_t WIFI_CHECK_INTERVAL_MS = 300UL;
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 10000UL;
constexpr uint32_t WIFI_RETRY_BACKOFF_MS = 60000UL;
int wifiConnectErrorCount = 0;

struct FanetHeader {
  uint8_t typeAndFlags;
  uint8_t vendor;
  uint16_t address;
} __attribute__((packed));

struct PilotStatus {
  bool used = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  String name = "-";
  float latitude = 0.0f;
  float longitude = 0.0f;
  float distanceKm = 0.0f;
  bool distanceValid = false;
  float sortDistanceKm = 0.0f;
  bool sortDistanceValid = false;
  int altitudeM = 0;
  uint8_t aircraftType = 0;
  uint32_t lastUpdateMs = 0;
};

struct NameCacheEntry {
  bool used = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  String name;
};

struct WeatherStatus {
  bool valid = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  bool temperatureValid = false;
  int16_t temperatureTenthsC = 0;
  uint16_t windDirectionDeg = 0;
  uint16_t windSpeedKmh = 0;
  uint16_t gustKmh = 0;
  uint32_t lastUpdateMs = 0;
};

struct KnownPilotEntry {
  bool used = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  uint32_t lastSeenMs = 0;
};

struct DisplayRowLayout {
  uint8_t headerRows = 0;
  uint8_t weatherRows = 0;
  uint8_t pilotRows = 0;
};

constexpr uint8_t FANET_TYPE_TRACKING = 0x01;
constexpr uint8_t FANET_TYPE_NAME = 0x02;
constexpr uint8_t FANET_TYPE_WEATHER = 0x04;
// OGN/FANET tracking aircraft type field (bits 12..14 of the altitude word):
//   0 = Other
//   1 = Walking
//   2 = Paraglider
//   3 = Hangglider
//   4 = Balloon
//   5 = Glider
//   6 = Powered aircraft
//   7 = Helicopter (some forks label this slot as UAV; this sketch shows HELI)
constexpr uint8_t FANET_AIRCRAFT_OTHER = 0x00;
constexpr uint8_t FANET_AIRCRAFT_WALKING = 0x01;
constexpr uint8_t FANET_AIRCRAFT_PARAGLIDER = 0x02;
constexpr uint8_t FANET_AIRCRAFT_HANGGLIDER = 0x03;
constexpr uint8_t FANET_AIRCRAFT_BALLOON = 0x04;
constexpr uint8_t FANET_AIRCRAFT_GLIDER = 0x05;
constexpr uint8_t FANET_AIRCRAFT_POWERED_AIRCRAFT = 0x06;
constexpr uint8_t FANET_AIRCRAFT_HELICOPTER = 0x07;
constexpr size_t FANET_NAME_MAX_LEN = 64;
constexpr size_t NAME_CACHE_SIZE = 12;
constexpr size_t PILOT_CACHE_SIZE = 12;
constexpr size_t WEATHER_CACHE_SIZE = 8;
constexpr size_t KNOWN_PILOT_CACHE_SIZE = 32;
constexpr uint8_t OLED_TEXT_ROWS = OLED_HEIGHT / 8;
constexpr float PILOT_SORT_HYSTERESIS_KM = 0.05f;

struct DisplayState {
  NameCacheEntry nameCache[NAME_CACHE_SIZE];
  PilotStatus pilots[PILOT_CACHE_SIZE];
  KnownPilotEntry knownPilots[KNOWN_PILOT_CACHE_SIZE];
  WeatherStatus weatherStations[WEATHER_CACHE_SIZE];
  uint32_t lastWeatherDebugMs = 0;
  uint32_t nextWeatherToggleMs = WX_LINE_ALTERNATE_MS;
  bool weatherShowTemperature = false;
  uint8_t currentWeatherStation = 0;
  uint32_t lastDisplayRefreshMs = 0;
  uint32_t nextPilotPageMs = PILOT_PAGE_MS;
  uint8_t currentPilotPage = 0;
  uint8_t pilotPageCount = 1;
  uint32_t activePilotSignature = 0;
  uint32_t pilotPageRemainingMs = PILOT_PAGE_MS;
  bool pilotPageWasDueAtMarqueeStart = false;
  bool lastGpsDistanceValid = false;
  float lastGpsDistanceLat = 0.0f;
  float lastGpsDistanceLon = 0.0f;
  uint32_t nextMarqueeMs = BGSC_MARQUEE_PERIOD_MS;
  bool marqueeActive = false;
  int16_t marqueeX = OLED_WIDTH;
  uint16_t marqueeTextWidth = sizeof(BGSC_TEXT) - 1;
  uint32_t lastMarqueeStepMs = 0;
  bool newPilotPopupActive = false;
  bool newPilotPopupInverted = false;
  uint8_t newPilotPopupBlinkTogglesRemaining = 0;
  uint8_t newPilotPopupVendor = 0;
  uint16_t newPilotPopupAddress = 0;
  uint32_t newPilotPopupUntilMs = 0;
  uint32_t nextNewPilotPopupBlinkMs = 0;
  uint32_t lastNewPilotPopupMs = 0;
  char newPilotPopupLabel[FANET_NAME_MAX_LEN + 1] = "";
};

DisplayState displayState;

bool gpsOk();
bool gpsTimeOk();
String lookupDeviceName(uint8_t vendor, uint16_t address);
bool deadlineReached(uint32_t now, uint32_t deadline);
uint16_t measurePilotRowTextWidth(const char* text);
uint16_t measureScaledTextWidth(const char* text, uint8_t textSize);
void truncateTextToWidth(const char* input, uint8_t textSize, uint16_t maxWidth, char* output, size_t outputLen);
void truncateRowLabelToWidth(const char* input,
                             uint16_t maxWidth,
                             size_t minVisibleCharsForEllipsis,
                             char* output,
                             size_t outputLen);
void truncatePilotNameForRow(const char* input, const char* suffix, char* output, size_t outputLen);
void truncateWeatherLabelForRow(const char* input, const char* suffix, char* output, size_t outputLen);
void formatWeatherDeviceLabel(uint8_t vendor, uint16_t address, char* out, size_t outLen);
void formatWeatherLineForEntry(const WeatherStatus& weather, char* out, size_t outLen);
void formatGpsTimeText(char* out, size_t outLen);
void drawHeaderRow(uint8_t row, const char* leftText, const char* rightText);
void renderNewPilotPopup();
DisplayRowLayout computeDisplayRowLayout(size_t activePilots, size_t freshWeatherCount);

constexpr char OLED_DEGREE_SYMBOL = '\xF8';

static const char* radioStateToText(int state) {
  switch (state) {
    case RADIOLIB_ERR_NONE:
      return "ok";
    case RADIOLIB_ERR_CHIP_NOT_FOUND:
      return "chip not found (SPI/CS/IRQ/BUSY/RESET wiring or power)";
    case RADIOLIB_ERR_RX_TIMEOUT:
      return "RX timeout";
    case RADIOLIB_ERR_CRC_MISMATCH:
      return "CRC mismatch";
#ifdef RADIOLIB_ERR_INVALID_BANDWIDTH
    case RADIOLIB_ERR_INVALID_BANDWIDTH:
      return "invalid bandwidth";
#endif
#ifdef RADIOLIB_ERR_INVALID_SPREADING_FACTOR
    case RADIOLIB_ERR_INVALID_SPREADING_FACTOR:
      return "invalid spreading factor";
#endif
#ifdef RADIOLIB_ERR_INVALID_CODING_RATE
    case RADIOLIB_ERR_INVALID_CODING_RATE:
      return "invalid coding rate";
#endif
#ifdef RADIOLIB_ERR_INVALID_FREQUENCY
    case RADIOLIB_ERR_INVALID_FREQUENCY:
      return "invalid frequency";
#endif
    default:
      return "unknown";
  }
}

void renderNewPilotPopup() {
  if (!displayReady) {
    return;
  }

  char popupText[FANET_NAME_MAX_LEN + 1];
  popupText[0] = '\0';
  uint8_t textSize = 3;

  while (textSize > 1 &&
         measureScaledTextWidth(displayState.newPilotPopupLabel, textSize) > OLED_WIDTH) {
    --textSize;
  }

  truncateTextToWidth(displayState.newPilotPopupLabel, textSize, OLED_WIDTH, popupText, sizeof(popupText));
  if (popupText[0] == '\0') {
    popupText[0] = '-';
    popupText[1] = '\0';
  }

  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t textWidth = 0;
  uint16_t textHeight = 0;

  display.clearDisplay();
  display.setFont();
  display.setTextSize(textSize);
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  display.getTextBounds(popupText, 0, 0, &x1, &y1, &textWidth, &textHeight);
  const int16_t cursorX = (int16_t)((OLED_WIDTH - textWidth) / 2) - x1;
  const int16_t cursorY = (int16_t)((OLED_HEIGHT - textHeight) / 2) - y1;
  display.setCursor(cursorX < 0 ? 0 : cursorX, cursorY < 0 ? 0 : cursorY);
  display.print(popupText);
  display.display();
}

bool isPinUsed(int pin) {
  return pin >= 0;
}

bool isInputOnlyEsp32Pin(int pin) {
  return pin >= 34 && pin <= 39;
}

int readPinOrNc(int pin) {
  return isPinUsed(pin) ? digitalRead(pin) : -1;
}

void printPinValue(const char* label, int pin) {
  Serial.print(label);
  Serial.print('=');
  if (isPinUsed(pin)) {
    Serial.print(pin);
  } else {
    Serial.print("nc");
  }
}

void printBoardPinMap() {
  Serial.print("[PINS] ");
  printPinValue("CS", PIN_LORA_CS);
  Serial.print(' ');
  printPinValue(LORA_IRQ_LABEL, PIN_LORA_IRQ);
  Serial.print(' ');
  printPinValue("RST", PIN_LORA_RST);
  Serial.print(' ');
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
  printPinValue("DIO1", PIN_LORA_DIO1);
  Serial.print(' ');
#endif
  printPinValue("BUSY", PIN_LORA_BUSY);
  Serial.print(' ');
  printPinValue("RXEN", PIN_LORA_RXEN);
  Serial.print(' ');
  printPinValue("TXEN", PIN_LORA_TXEN);
  Serial.print(' ');
  printPinValue("MOSI", PIN_LORA_MOSI);
  Serial.print(' ');
  printPinValue("MISO", PIN_LORA_MISO);
  Serial.print(' ');
  printPinValue("SCK", PIN_LORA_SCK);
  Serial.print(' ');
  printPinValue("GPS_RX", PIN_GPS_RX);
  Serial.print(' ');
  printPinValue("GPS_TX", PIN_GPS_TX);
  Serial.print(' ');
  printPinValue("LED", PIN_LED);
  Serial.print(' ');
  printPinValue("I2C_SDA", PIN_I2C_SDA);
  Serial.print(' ');
  printPinValue("I2C_SCL", PIN_I2C_SCL);
  Serial.println();
}

void printInputPinNote(const char* label, int pin) {
  if (isPinUsed(pin) && isInputOnlyEsp32Pin(pin)) {
    Serial.printf("[GPIO] %s=GPIO%d is input-only; sketch leaves pull-up disabled.\n", label, pin);
  }
}

void configureInputPin(int pin, const char* label) {
  if (!isPinUsed(pin)) {
    return;
  }
  pinMode(pin, INPUT);
  printInputPinNote(label, pin);
}

bool waitForBusyLow(uint32_t timeoutMs, const char* context) {
  if (!isPinUsed(PIN_LORA_BUSY)) {
    return true;
  }

  const uint32_t start = millis();
  while (digitalRead(PIN_LORA_BUSY) == HIGH) {
    if ((millis() - start) >= timeoutMs) {
      Serial.printf("[LoRa] BUSY stayed HIGH for %lu ms during %s\n",
                    static_cast<unsigned long>(millis() - start),
                    context);
      return false;
    }
    delay(1);
  }

  const uint32_t waitedMs = millis() - start;
  if (waitedMs > 0) {
    Serial.printf("[LoRa] BUSY cleared after %lu ms during %s\n",
                  static_cast<unsigned long>(waitedMs),
                  context);
  }
  return true;
}

void printRadioPreflight(const RadioProfile& profile) {
  Serial.printf("[LoRa] Preflight profile=%s freq=%.1fMHz bw=%.1fkHz sf=%u cr=4/%u sw=0x%02X crc=%s\n",
                profile.name,
                profile.frequencyMhz,
                profile.bandwidthKhz,
                profile.spreadingFactor,
                profile.codingRate,
                profile.syncWord,
                profile.crcEnabled ? "on" : "off");
  Serial.printf("[LoRa] SPI freq=%luHz mode=0 bitOrder=MSB-first\n",
                static_cast<unsigned long>(LORA_SPI_FREQUENCY_HZ));
  Serial.printf("[LoRa] Pin levels CS=%d RST=%d %s=%d BUSY=%d",
                readPinOrNc(PIN_LORA_CS),
                readPinOrNc(PIN_LORA_RST),
                LORA_IRQ_LABEL,
                readPinOrNc(PIN_LORA_IRQ),
                readPinOrNc(PIN_LORA_BUSY));
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
  Serial.printf(" DIO1=%d", readPinOrNc(PIN_LORA_DIO1));
#endif
  if (isPinUsed(PIN_LORA_RXEN)) {
    Serial.printf(" RXEN=%d", digitalRead(PIN_LORA_RXEN));
  } else {
    Serial.print(" RXEN=nc");
  }
  if (isPinUsed(PIN_LORA_TXEN)) {
    Serial.printf(" TXEN=%d", digitalRead(PIN_LORA_TXEN));
  } else {
    Serial.print(" TXEN=nc");
  }
  Serial.println();
}

void IRAM_ATTR onRadioIrq() {
  rxFlag = true;
  irqCount++;
}

void setLed(bool on) {
  digitalWrite(PIN_LED, on ? LED_ON : !LED_ON);
}

void setFrontendRx() {
  if (!isPinUsed(PIN_LORA_RXEN) && !isPinUsed(PIN_LORA_TXEN)) {
    return;
  }
  if (isPinUsed(PIN_LORA_RXEN)) {
    pinMode(PIN_LORA_RXEN, OUTPUT);
    digitalWrite(PIN_LORA_RXEN, HIGH);
  }
  if (isPinUsed(PIN_LORA_TXEN)) {
    pinMode(PIN_LORA_TXEN, OUTPUT);
    digitalWrite(PIN_LORA_TXEN, LOW);
  }
}

void pulseRadioReset() {
  pinMode(PIN_LORA_RST, OUTPUT);
  digitalWrite(PIN_LORA_RST, LOW);
  delay(10);
  digitalWrite(PIN_LORA_RST, HIGH);
  delay(10);
}

void setupPeripheralPower() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
#if BOARD_HAS_AXP2101
  pmuReady = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, PIN_I2C_SDA, PIN_I2C_SCL);
  if (!pmuReady) {
    Serial.println("[AXP2101] init failed, continuing without explicit rail setup");
    return;
  }

  pmu.setButtonBatteryChargeVoltage(3300);
  pmu.enableButtonBatteryCharge();

  pmu.setALDO2Voltage(3300);
  pmu.enableALDO2();

  pmu.setALDO3Voltage(3300);
  pmu.enableALDO3();

  pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_500MA);
  Serial.println("[AXP2101] LoRa/GPS rails enabled");
#else
  pmuReady = false;
  Serial.println("[AXP2101] skipped for selected board profile");
#endif
}

String payloadToHex(const uint8_t* data, size_t len) {
  String out;
  out.reserve(len * 2);
  char byteHex[3];
  for (size_t i = 0; i < len; ++i) {
    snprintf(byteHex, sizeof(byteHex), "%02X", data[i]);
    out += byteHex;
  }
  return out;
}

int32_t decodeSigned24(const uint8_t* src) {
  int32_t value = (int32_t)src[0] |
                  ((int32_t)src[1] << 8) |
                  ((int32_t)src[2] << 16);
  if (value & 0x800000) {
    value |= 0xFF000000;
  }
  return value;
}

float haversineKm(float lat1, float lon1, float lat2, float lon2) {
  const double earthRadiusKm = 6371.0;
  const double dLat = radians(lat2 - lat1);
  const double dLon = radians(lon2 - lon1);
  const double a = sin(dLat / 2.0) * sin(dLat / 2.0) +
                   cos(radians(lat1)) * cos(radians(lat2)) *
                   sin(dLon / 2.0) * sin(dLon / 2.0);
  const double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
  return (float)(earthRadiusKm * c);
}

bool parseFanetHeader(const uint8_t* data, size_t len, FanetHeader& header) {
  if (len < sizeof(FanetHeader)) {
    return false;
  }
  header.typeAndFlags = data[0];
  header.vendor = data[1];
  header.address = (uint16_t)data[2] | ((uint16_t)data[3] << 8);
  return true;
}

uint8_t fanetPacketType(const uint8_t* data, size_t len) {
  return len >= sizeof(FanetHeader) ? (data[0] & 0x3Fu) : 0xFFu;
}

int findNameCacheEntry(uint8_t vendor, uint16_t address) {
  for (size_t i = 0; i < NAME_CACHE_SIZE; ++i) {
    if (displayState.nameCache[i].used &&
        displayState.nameCache[i].vendor == vendor &&
        displayState.nameCache[i].address == address) {
      return (int)i;
    }
  }
  return -1;
}

int findPilotEntry(uint8_t vendor, uint16_t address) {
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (displayState.pilots[i].used &&
        displayState.pilots[i].vendor == vendor &&
        displayState.pilots[i].address == address) {
      return (int)i;
    }
  }
  return -1;
}

int findKnownPilotEntry(uint8_t vendor, uint16_t address) {
  for (size_t i = 0; i < KNOWN_PILOT_CACHE_SIZE; ++i) {
    if (displayState.knownPilots[i].used &&
        displayState.knownPilots[i].vendor == vendor &&
        displayState.knownPilots[i].address == address) {
      return (int)i;
    }
  }
  return -1;
}

int findWeatherEntry(uint8_t vendor, uint16_t address) {
  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (displayState.weatherStations[i].valid &&
        displayState.weatherStations[i].vendor == vendor &&
        displayState.weatherStations[i].address == address) {
      return (int)i;
    }
  }
  return -1;
}

bool weatherEntryFresh(const WeatherStatus& weather, uint32_t now) {
  return weather.valid &&
         weather.lastUpdateMs != 0 &&
         (uint32_t)(now - weather.lastUpdateMs) <= WX_RX_HOLD_MS;
}

size_t collectFreshWeatherIndices(uint8_t* indices, size_t maxCount, uint32_t now) {
  size_t count = 0;
  for (size_t i = 0; i < WEATHER_CACHE_SIZE && count < maxCount; ++i) {
    if (weatherEntryFresh(displayState.weatherStations[i], now)) {
      indices[count++] = (uint8_t)i;
    }
  }
  return count;
}

int ensureWeatherEntry(uint8_t vendor, uint16_t address) {
  int slot = findWeatherEntry(vendor, address);
  if (slot >= 0) {
    return slot;
  }

  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (!displayState.weatherStations[i].valid) {
      return (int)i;
    }
  }

  const uint32_t now = millis();
  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (!weatherEntryFresh(displayState.weatherStations[i], now)) {
      return (int)i;
    }
  }

  size_t oldestSlot = 0;
  uint32_t oldestUpdateMs = UINT32_MAX;
  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (displayState.weatherStations[i].lastUpdateMs <= oldestUpdateMs) {
      oldestUpdateMs = displayState.weatherStations[i].lastUpdateMs;
      oldestSlot = i;
    }
  }
  return (int)oldestSlot;
}

bool isPrimaryDisplayAircraftType(uint8_t aircraftType) {
  return aircraftType == FANET_AIRCRAFT_PARAGLIDER ||
         aircraftType == FANET_AIRCRAFT_WALKING ||
         aircraftType == FANET_AIRCRAFT_HANGGLIDER;
}

bool shouldDisplayAircraftType(uint8_t aircraftType) {
#if ALLOW_NON_FLYING_WHEN_SPACE
  (void)aircraftType;
  return true;
#else
  return isPrimaryDisplayAircraftType(aircraftType);
#endif
}

uint8_t pilotDisplayPriority(const PilotStatus& pilot) {
  switch (pilot.aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER:
    case FANET_AIRCRAFT_WALKING:
      return 0u;
    case FANET_AIRCRAFT_HANGGLIDER:
      return 2u;
    default:
      return 3u;
  }
}

const char* pilotPriorityLabel(const PilotStatus& pilot) {
  switch (pilot.aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER:
      return "pg";
    case FANET_AIRCRAFT_WALKING:
      return "walk";
    case FANET_AIRCRAFT_HANGGLIDER:
      return "hg";
    default:
      return "low";
  }
}

const char* aircraftTypeLabel(uint8_t aircraftType) {
  switch (aircraftType) {
    case FANET_AIRCRAFT_OTHER:
      return "OTHER";
    case FANET_AIRCRAFT_WALKING:
      return "WALK";
    case FANET_AIRCRAFT_PARAGLIDER:
      return "PG";
    case FANET_AIRCRAFT_HANGGLIDER:
      return "HG";
    case FANET_AIRCRAFT_BALLOON:
      return "BAL";
    case FANET_AIRCRAFT_GLIDER:
      return "GLIDER";
    case FANET_AIRCRAFT_POWERED_AIRCRAFT:
      return "PWR";
    case FANET_AIRCRAFT_HELICOPTER:
      return "HELI";
    default:
      return "?";
  }
}

void recalculatePilotDistance(PilotStatus& pilot) {
  if (!pilot.used) {
    return;
  }
  if (gpsOk()) {
    pilot.distanceKm = haversineKm(gps.location.lat(), gps.location.lng(), pilot.latitude, pilot.longitude);
    pilot.distanceValid = isfinite(pilot.distanceKm) && pilot.distanceKm >= 0.0f;
    if (!pilot.distanceValid) {
      pilot.distanceKm = 0.0f;
    }
  } else {
    pilot.distanceValid = false;
    pilot.distanceKm = 0.0f;
  }

  if (!pilot.distanceValid) {
    pilot.sortDistanceValid = false;
    pilot.sortDistanceKm = 0.0f;
  } else if (!pilot.sortDistanceValid ||
             fabsf(pilot.distanceKm - pilot.sortDistanceKm) >= PILOT_SORT_HYSTERESIS_KM) {
    pilot.sortDistanceKm = pilot.distanceKm;
    pilot.sortDistanceValid = true;
  }
}

void recalculatePilotDistances() {
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    recalculatePilotDistance(displayState.pilots[i]);
  }
}

void refreshPilotDistancesIfNeeded() {
  if (gpsOk()) {
    const float lat = gps.location.lat();
    const float lon = gps.location.lng();
    if (displayState.lastGpsDistanceValid &&
        fabsf(lat - displayState.lastGpsDistanceLat) <= 0.00001f &&
        fabsf(lon - displayState.lastGpsDistanceLon) <= 0.00001f) {
      return;
    }

    recalculatePilotDistances();
    displayState.lastGpsDistanceValid = true;
    displayState.lastGpsDistanceLat = lat;
    displayState.lastGpsDistanceLon = lon;
    return;
  }

  if (!displayState.lastGpsDistanceValid) {
    return;
  }

  recalculatePilotDistances();
  displayState.lastGpsDistanceValid = false;
}

int ensurePilotEntry(uint8_t vendor, uint16_t address) {
  int slot = findPilotEntry(vendor, address);
  if (slot >= 0) {
    return slot;
  }

  const uint32_t now = millis();
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (!displayState.pilots[i].used) {
      displayState.pilots[i].used = true;
      displayState.pilots[i].vendor = vendor;
      displayState.pilots[i].address = address;
      displayState.pilots[i].name = lookupDeviceName(vendor, address);
      displayState.pilots[i].distanceKm = 0.0f;
      displayState.pilots[i].distanceValid = false;
      displayState.pilots[i].altitudeM = 0;
      displayState.pilots[i].aircraftType = 0;
      displayState.pilots[i].lastUpdateMs = now;
      return (int)i;
    }
  }

  uint32_t oldestUpdateMs = UINT32_MAX;
  size_t oldestSlot = 0;
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (displayState.pilots[i].lastUpdateMs <= oldestUpdateMs) {
      oldestUpdateMs = displayState.pilots[i].lastUpdateMs;
      oldestSlot = i;
    }
  }

  displayState.pilots[oldestSlot] = PilotStatus{};
  displayState.pilots[oldestSlot].used = true;
  displayState.pilots[oldestSlot].vendor = vendor;
  displayState.pilots[oldestSlot].address = address;
  displayState.pilots[oldestSlot].name = lookupDeviceName(vendor, address);
  displayState.pilots[oldestSlot].lastUpdateMs = now;
  return (int)oldestSlot;
}

void expireStalePilots(uint32_t now) {
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    PilotStatus& pilot = displayState.pilots[i];
    if (pilot.used &&
        pilot.lastUpdateMs != 0 &&
        (uint32_t)(now - pilot.lastUpdateMs) >= PILOT_HOLD_MS) {
      pilot = PilotStatus{};
    }
  }
}

void rememberDeviceName(uint8_t vendor, uint16_t address, const String& name) {
  if (name.isEmpty()) {
    return;
  }

  int slot = findNameCacheEntry(vendor, address);
  if (slot < 0) {
    for (size_t i = 0; i < NAME_CACHE_SIZE; ++i) {
      if (!displayState.nameCache[i].used) {
        slot = (int)i;
        displayState.nameCache[i].used = true;
        displayState.nameCache[i].vendor = vendor;
        displayState.nameCache[i].address = address;
        break;
      }
    }
  }

  if (slot < 0) {
    slot = 0;
    displayState.nameCache[slot].used = true;
    displayState.nameCache[slot].vendor = vendor;
    displayState.nameCache[slot].address = address;
  }

  displayState.nameCache[slot].name = name;

  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (displayState.pilots[i].used &&
        displayState.pilots[i].vendor == vendor &&
        displayState.pilots[i].address == address) {
      displayState.pilots[i].name = name;
    }
  }
}

String lookupDeviceName(uint8_t vendor, uint16_t address) {
  const int slot = findNameCacheEntry(vendor, address);
  if (slot >= 0 && !displayState.nameCache[slot].name.isEmpty()) {
    return displayState.nameCache[slot].name;
  }
  return "-";
}

bool rememberKnownPilot(uint8_t vendor, uint16_t address, uint32_t now) {
  int slot = findKnownPilotEntry(vendor, address);
  if (slot >= 0) {
    displayState.knownPilots[slot].lastSeenMs = now;
    return false;
  }

  for (size_t i = 0; i < KNOWN_PILOT_CACHE_SIZE; ++i) {
    if (!displayState.knownPilots[i].used) {
      displayState.knownPilots[i].used = true;
      displayState.knownPilots[i].vendor = vendor;
      displayState.knownPilots[i].address = address;
      displayState.knownPilots[i].lastSeenMs = now;
      return true;
    }
  }

  size_t oldestSlot = 0;
  uint32_t oldestSeenMs = UINT32_MAX;
  for (size_t i = 0; i < KNOWN_PILOT_CACHE_SIZE; ++i) {
    if (displayState.knownPilots[i].lastSeenMs <= oldestSeenMs) {
      oldestSeenMs = displayState.knownPilots[i].lastSeenMs;
      oldestSlot = i;
    }
  }

  displayState.knownPilots[oldestSlot].used = true;
  displayState.knownPilots[oldestSlot].vendor = vendor;
  displayState.knownPilots[oldestSlot].address = address;
  displayState.knownPilots[oldestSlot].lastSeenMs = now;
  return true;
}

bool gpsOk() {
  return gps.location.isValid() && gps.location.age() < 10000;
}

bool gpsTimeOk() {
  return gps.date.isValid() &&
         gps.date.age() < 10000 &&
         gps.time.isValid() &&
         gps.time.age() < 10000;
}

bool weatherRxOk() {
  uint8_t freshWeatherIndices[WEATHER_CACHE_SIZE];
  return collectFreshWeatherIndices(freshWeatherIndices, WEATHER_CACHE_SIZE, millis()) > 0;
}

bool hasUsableDeviceName(const String& name) {
  return !name.isEmpty() && name != "-";
}

void formatWeatherDeviceLabel(uint8_t vendor, uint16_t address, char* out, size_t outLen) {
  if (outLen == 0) {
    return;
  }

  const String cachedName = lookupDeviceName(vendor, address);
  if (hasUsableDeviceName(cachedName)) {
    cachedName.toCharArray(out, outLen);
    return;
  }

  snprintf(out, outLen, "V%02X-%04X", vendor, address);
}

void formatWeatherTemperatureLabel(const WeatherStatus& weather, char* out, size_t outLen) {
  if (outLen == 0) {
    return;
  }

  if (!weather.temperatureValid) {
    snprintf(out, outLen, "--.-%cC", OLED_DEGREE_SYMBOL);
    return;
  }

  const int16_t tempTenthsC = weather.temperatureTenthsC;
  const long tempAbsTenthsC = labs((long)tempTenthsC);
  snprintf(out,
           outLen,
           "%s%ld.%ld%cC",
           tempTenthsC < 0 ? "-" : "",
           tempAbsTenthsC / 10L,
           tempAbsTenthsC % 10L,
           OLED_DEGREE_SYMBOL);
}

void updateWeatherDisplayMode(uint32_t now) {
  if (displayState.nextWeatherToggleMs == 0) {
    displayState.nextWeatherToggleMs = now + WX_LINE_ALTERNATE_MS;
    return;
  }

  if (!deadlineReached(now, displayState.nextWeatherToggleMs)) {
    return;
  }

  const uint32_t elapsed = now - displayState.nextWeatherToggleMs;
  const uint32_t toggles = 1 + (elapsed / WX_LINE_ALTERNATE_MS);
  uint8_t freshWeatherIndices[WEATHER_CACHE_SIZE];
  const size_t freshCount = collectFreshWeatherIndices(freshWeatherIndices, WEATHER_CACHE_SIZE, now);
  if (freshCount == 0) {
    displayState.weatherShowTemperature = false;
    displayState.currentWeatherStation = 0;
  } else {
    for (uint32_t i = 0; i < toggles; ++i) {
      if (!displayState.weatherShowTemperature) {
        displayState.weatherShowTemperature = true;
      } else {
        displayState.weatherShowTemperature = false;
        displayState.currentWeatherStation = (uint8_t)((displayState.currentWeatherStation + 1u) % freshCount);
      }
    }
  }
  displayState.nextWeatherToggleMs += toggles * WX_LINE_ALTERNATE_MS;
}

void setNewPilotPopupInversion(bool inverted) {
  if (!displayReady || displayState.newPilotPopupInverted == inverted) {
    return;
  }

  display.invertDisplay(inverted);
  displayState.newPilotPopupInverted = inverted;
}

void stopNewPilotPopup() {
  setNewPilotPopupInversion(false);
  displayState.newPilotPopupActive = false;
  displayState.newPilotPopupBlinkTogglesRemaining = 0;
}

void refreshNewPilotPopupLabel(uint8_t vendor, uint16_t address) {
  if (!displayState.newPilotPopupActive ||
      displayState.newPilotPopupVendor != vendor ||
      displayState.newPilotPopupAddress != address) {
    return;
  }

  formatWeatherDeviceLabel(vendor,
                           address,
                           displayState.newPilotPopupLabel,
                           sizeof(displayState.newPilotPopupLabel));
  displayState.lastDisplayRefreshMs = 0;
}

void startNewPilotPopup(uint8_t vendor, uint16_t address) {
#if ENABLE_NEW_PILOT_POPUP
  if (!displayReady) {
    return;
  }

  const uint32_t now = millis();
  if (displayState.lastNewPilotPopupMs != 0 &&
      (uint32_t)(now - displayState.lastNewPilotPopupMs) < NEW_PILOT_EVENT_COOLDOWN_MS) {
    return;
  }

  displayState.newPilotPopupActive = true;
  displayState.newPilotPopupVendor = vendor;
  displayState.newPilotPopupAddress = address;
  displayState.newPilotPopupUntilMs = now + NEW_PILOT_POPUP_MS;
  displayState.nextNewPilotPopupBlinkMs = now;
  displayState.newPilotPopupBlinkTogglesRemaining = (uint8_t)(NEW_PILOT_BLINK_COUNT * 2u);
  displayState.lastNewPilotPopupMs = now;
  formatWeatherDeviceLabel(vendor,
                           address,
                           displayState.newPilotPopupLabel,
                           sizeof(displayState.newPilotPopupLabel));
  display.dim(false);
  display.ssd1306_command(SSD1306_DISPLAYON);
  setNewPilotPopupInversion(false);
  displayState.lastDisplayRefreshMs = 0;
#else
  (void)vendor;
  (void)address;
#endif
}

bool updateNewPilotPopupState(uint32_t now) {
  if (!displayState.newPilotPopupActive) {
    return false;
  }

  while (displayState.newPilotPopupBlinkTogglesRemaining > 0 &&
         deadlineReached(now, displayState.nextNewPilotPopupBlinkMs)) {
    setNewPilotPopupInversion(!displayState.newPilotPopupInverted);
    displayState.newPilotPopupBlinkTogglesRemaining--;
    displayState.nextNewPilotPopupBlinkMs += NEW_PILOT_BLINK_STEP_MS;
  }

  if (deadlineReached(now, displayState.newPilotPopupUntilMs)) {
    stopNewPilotPopup();
    return false;
  }

  return true;
}

uint16_t decodeWeatherHeadingDegrees(uint8_t headingByte) {
  return (uint16_t)lroundf((headingByte * 360.0f) / 256.0f) % 360u;
}

uint16_t decodeWeatherSpeedKmh(uint8_t speedByte) {
  uint16_t speed = (uint16_t)(speedByte & 0x7Fu);
  if (speedByte & 0x80u) {
    speed = (uint16_t)(speed * 5u);
  }
  return (uint16_t)((speed + 2u) / 5u);
}

bool decodeWeatherPacket(const uint8_t* data, size_t len, WeatherStatus& weather) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) ||
      fanetPacketType(data, len) != FANET_TYPE_WEATHER ||
      len < (sizeof(FanetHeader) + 7u)) {
    return false;
  }

  size_t idx = sizeof(FanetHeader);
  const uint8_t flags = data[idx++];
  idx += 6u;  // latitude + longitude

  weather = WeatherStatus{};

  if (flags & 0x40u) {
    if ((idx + 1u) > len) {
      return false;
    }
    const int8_t rawTemp = (int8_t)data[idx++];
    weather.temperatureValid = true;
    weather.temperatureTenthsC = (int16_t)rawTemp * 5;
  }

  if ((flags & 0x20u) == 0) {
    return false;
  }
  if ((idx + 3u) > len) {
    return false;
  }

  const uint8_t headingByte = data[idx++];
  const uint8_t speedByte = data[idx++];
  const uint8_t gustByte = data[idx++];

  weather.valid = true;
  weather.vendor = header.vendor;
  weather.address = header.address;
  weather.windDirectionDeg = decodeWeatherHeadingDegrees(headingByte);
  weather.windSpeedKmh = decodeWeatherSpeedKmh(speedByte);
  weather.gustKmh = decodeWeatherSpeedKmh(gustByte);
  return true;
}

uint16_t measureRowSuffixWidth(const char* suffix) {
  if (suffix[0] == '\0') {
    return 0;
  }

  char suffixWithGap[40];
  snprintf(suffixWithGap, sizeof(suffixWithGap), " %s", suffix);
  return measurePilotRowTextWidth(suffixWithGap);
}

bool suffixLeavesMeaningfulLabelSpace(const char* label, const char* suffix) {
  const uint16_t suffixWidth = measureRowSuffixWidth(suffix);
  if (suffixWidth > OLED_WIDTH) {
    return false;
  }

  const uint16_t availableLabelWidth = OLED_WIDTH - suffixWidth;
  return measurePilotRowTextWidth(label) <= availableLabelWidth ||
         availableLabelWidth >= (uint16_t)(MIN_VISIBLE_NAME_CHARS_FOR_ELLIPSIS *
                                           OLED_TEXT_CHAR_WIDTH *
                                           OLED_PILOT_TEXT_SIZE);
}

void formatWeatherSuffix(const WeatherStatus& weather, const char* label, char* suffix, size_t suffixLen) {
  if (suffixLen == 0) {
    return;
  }

  char verboseSuffix[40];
  char mediumSuffix[40];
  char compactSuffix[40];

  snprintf(verboseSuffix,
           sizeof(verboseSuffix),
           "%u%c %ukm/h %ukm/h",
           weather.windDirectionDeg,
           OLED_DEGREE_SYMBOL,
           weather.windSpeedKmh,
           weather.gustKmh);
  snprintf(mediumSuffix,
           sizeof(mediumSuffix),
           "%u%c %u/%ukm",
           weather.windDirectionDeg,
           OLED_DEGREE_SYMBOL,
           weather.windSpeedKmh,
           weather.gustKmh);
  snprintf(compactSuffix,
           sizeof(compactSuffix),
           "%u%c%u/%u",
           weather.windDirectionDeg,
           OLED_DEGREE_SYMBOL,
           weather.windSpeedKmh,
           weather.gustKmh);

  if (suffixLeavesMeaningfulLabelSpace(label, verboseSuffix)) {
    snprintf(suffix, suffixLen, "%s", verboseSuffix);
    return;
  }
  if (suffixLeavesMeaningfulLabelSpace(label, mediumSuffix)) {
    snprintf(suffix, suffixLen, "%s", mediumSuffix);
    return;
  }

  snprintf(suffix,
           suffixLen,
           "%s",
           measureRowSuffixWidth(compactSuffix) <= OLED_WIDTH ? compactSuffix : mediumSuffix);
}

const WeatherStatus* activeWeatherEntry(uint32_t now) {
  uint8_t freshWeatherIndices[WEATHER_CACHE_SIZE];
  const size_t freshCount = collectFreshWeatherIndices(freshWeatherIndices, WEATHER_CACHE_SIZE, now);
  if (freshCount == 0) {
    displayState.currentWeatherStation = 0;
    return nullptr;
  }

  if (displayState.currentWeatherStation >= freshCount) {
    displayState.currentWeatherStation = 0;
  }
  return &displayState.weatherStations[freshWeatherIndices[displayState.currentWeatherStation]];
}

void formatWeatherLineForEntry(const WeatherStatus& weather, char* out, size_t outLen) {
  if (outLen == 0) {
    return;
  }

  char name[FANET_NAME_MAX_LEN + 1] = "-";
  char truncatedName[FANET_NAME_MAX_LEN + 1] = "-";
  char suffix[40];
  formatWeatherDeviceLabel(weather.vendor, weather.address, name, sizeof(name));
  formatWeatherSuffix(weather, name, suffix, sizeof(suffix));
  truncateWeatherLabelForRow(name, suffix, truncatedName, sizeof(truncatedName));
  if (truncatedName[0] != '\0') {
    snprintf(out, outLen, "%s %s", truncatedName, suffix);
  } else {
    snprintf(out, outLen, "%s", suffix);
  }
}

void formatWeatherLine(char* out, size_t outLen) {
  if (outLen == 0) {
    return;
  }
  const WeatherStatus* activeWeather = activeWeatherEntry(millis());
  if (activeWeather == nullptr) {
    snprintf(out, outLen, "WX RX: NO");
    return;
  }

  formatWeatherLineForEntry(*activeWeather, out, outLen);
}

bool deadlineReached(uint32_t now, uint32_t deadline) {
  return (uint32_t)(now - deadline) < 0x80000000UL;
}

uint16_t measureTextWidth(const char* text) {
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t textWidth = 0;
  uint16_t textHeight = 0;
  if (displayReady) {
    display.getTextBounds(text, 0, 0, &x1, &y1, &textWidth, &textHeight);
  } else {
    textWidth = (uint16_t)(strlen(text) * OLED_TEXT_CHAR_WIDTH);
  }
  return textWidth;
}

uint16_t measurePilotRowTextWidth(const char* text) {
  return (uint16_t)(strlen(text) * OLED_TEXT_CHAR_WIDTH * OLED_PILOT_TEXT_SIZE);
}

uint16_t measureScaledTextWidth(const char* text, uint8_t textSize) {
  if (displayReady) {
    int16_t x1 = 0;
    int16_t y1 = 0;
    uint16_t textWidth = 0;
    uint16_t textHeight = 0;
    display.setTextSize(textSize);
    display.getTextBounds(text, 0, 0, &x1, &y1, &textWidth, &textHeight);
    return textWidth;
  }

  return (uint16_t)(strlen(text) * OLED_TEXT_CHAR_WIDTH * textSize);
}

void drawTextRow(uint8_t row, const char* text) {
  if (!displayReady || row >= OLED_TEXT_ROWS) {
    return;
  }
  display.setCursor(0, row * 8);
  display.print(text);
}

void drawHeaderRow(uint8_t row, const char* leftText, const char* rightText) {
  if (!displayReady || row >= OLED_TEXT_ROWS) {
    return;
  }

  const uint8_t textSize = 1;
  const uint16_t gapWidth = OLED_TEXT_CHAR_WIDTH;
  const uint16_t rightWidth = measureScaledTextWidth(rightText, textSize);
  const uint16_t leftMaxWidth = rightWidth + gapWidth >= OLED_WIDTH ? 0 : (OLED_WIDTH - rightWidth - gapWidth);

  char leftBuffer[FANET_NAME_MAX_LEN + 1];
  truncateTextToWidth(leftText, textSize, leftMaxWidth, leftBuffer, sizeof(leftBuffer));

  display.setCursor(0, row * 8);
  display.print(leftBuffer);

  display.setCursor(OLED_WIDTH - rightWidth, row * 8);
  display.print(rightText);
}

void truncateTextToWidth(const char* input, uint8_t textSize, uint16_t maxWidth, char* output, size_t outputLen) {
  if (outputLen == 0) {
    return;
  }

  if (measureScaledTextWidth(input, textSize) <= maxWidth) {
    snprintf(output, outputLen, "%s", input);
    return;
  }

  size_t inputLen = 0;
  while (input[inputLen] != '\0' && inputLen < FANET_NAME_MAX_LEN) {
    ++inputLen;
  }

  const uint16_t ellipsisWidth = measureScaledTextWidth("...", textSize);
  if (ellipsisWidth > maxWidth) {
    output[0] = '\0';
    return;
  }

  char candidate[FANET_NAME_MAX_LEN + 1];
  for (size_t visibleChars = inputLen; visibleChars > 0; --visibleChars) {
    memcpy(candidate, input, visibleChars);
    memcpy(candidate + visibleChars, "...", 4);
    if (measureScaledTextWidth(candidate, textSize) <= maxWidth) {
      snprintf(output, outputLen, "%s", candidate);
      return;
    }
  }

  snprintf(output, outputLen, "...");
}

void truncateRowLabelToWidth(const char* input,
                             uint16_t maxWidth,
                             size_t minVisibleCharsForEllipsis,
                             char* output,
                             size_t outputLen) {
  if (outputLen == 0) {
    return;
  }

  if (measurePilotRowTextWidth(input) <= maxWidth) {
    snprintf(output, outputLen, "%s", input);
    return;
  }

  size_t inputLen = 0;
  while (input[inputLen] != '\0' && inputLen < FANET_NAME_MAX_LEN) {
    ++inputLen;
  }

  char candidate[FANET_NAME_MAX_LEN + 1];
  const uint16_t ellipsisWidth = measurePilotRowTextWidth("...");
  if (maxWidth >= ellipsisWidth) {
    for (size_t visibleChars = inputLen; visibleChars >= minVisibleCharsForEllipsis; --visibleChars) {
      memcpy(candidate, input, visibleChars);
      memcpy(candidate + visibleChars, "...", 4);
      if (measurePilotRowTextWidth(candidate) <= maxWidth) {
        snprintf(output, outputLen, "%s", candidate);
        return;
      }
      if (visibleChars == minVisibleCharsForEllipsis) {
        break;
      }
    }
  }

  for (size_t visibleChars = inputLen; visibleChars > 0; --visibleChars) {
    memcpy(candidate, input, visibleChars);
    candidate[visibleChars] = '\0';
    if (measurePilotRowTextWidth(candidate) <= maxWidth) {
      snprintf(output, outputLen, "%s", candidate);
      return;
    }
  }

  if (measurePilotRowTextWidth("-") <= maxWidth) {
    snprintf(output, outputLen, "-");
  } else {
    output[0] = '\0';
  }
}

void truncatePilotNameForRow(const char* input, const char* suffix, char* output, size_t outputLen) {
  if (outputLen == 0) {
    return;
  }

  char suffixWithGap[40];
  if (suffix[0] != '\0') {
    snprintf(suffixWithGap, sizeof(suffixWithGap), " %s", suffix);
  } else {
    suffixWithGap[0] = '\0';
  }

  const uint16_t suffixWidth = measurePilotRowTextWidth(suffixWithGap);
  if (suffixWidth > OLED_WIDTH) {
    output[0] = '\0';
    return;
  }

  const uint16_t availableNameWidth = OLED_WIDTH - suffixWidth;
  truncateRowLabelToWidth(input,
                          availableNameWidth,
                          MIN_VISIBLE_NAME_CHARS_FOR_ELLIPSIS,
                          output,
                          outputLen);
}

void truncateWeatherLabelForRow(const char* input, const char* suffix, char* output, size_t outputLen) {
  if (outputLen == 0) {
    return;
  }

  char suffixWithGap[40];
  if (suffix[0] != '\0') {
    snprintf(suffixWithGap, sizeof(suffixWithGap), " %s", suffix);
  } else {
    suffixWithGap[0] = '\0';
  }

  const uint16_t suffixWidth = measurePilotRowTextWidth(suffixWithGap);
  if (suffixWidth > OLED_WIDTH) {
    output[0] = '\0';
    return;
  }

  const uint16_t availableLabelWidth = OLED_WIDTH - suffixWidth;
  truncateRowLabelToWidth(input,
                          availableLabelWidth,
                          MIN_VISIBLE_NAME_CHARS_FOR_ELLIPSIS,
                          output,
                          outputLen);
}

void formatGpsTimeText(char* out, size_t outLen) {
  if (outLen == 0) {
    return;
  }

  if (!gpsTimeOk()) {
    snprintf(out, outLen, "--:--");
    return;
  }

  // TinyGPSPlus reports UTC, so apply the fixed local display offset here while
  // keeping the invalid/freshness guard above as the shared `--:--` fallback.
  const int16_t displayHour = (gps.time.hour() + DISPLAY_TIME_OFFSET_HOURS + 24) % 24;
  snprintf(out, outLen, "%02d:%02d", displayHour, gps.time.minute());
}

void formatPilotSuffix(const PilotStatus& pilot,
                       const char* label,
                       char* distanceText,
                       size_t distanceLen,
                       char* altitudeText,
                       size_t altitudeLen,
                       char* suffixText,
                       size_t suffixLen) {
  const uint16_t distanceKm = pilot.distanceKm < 0.0f ? 0U : (uint16_t)lroundf(pilot.distanceKm);

  if (pilot.distanceValid) {
    snprintf(distanceText, distanceLen, "%ukm", distanceKm);
  } else {
    snprintf(distanceText, distanceLen, "--km");
  }
  snprintf(altitudeText, altitudeLen, "%dm", pilot.altitudeM);
  char verboseSuffix[32];
  char compactSuffix[32];
  snprintf(verboseSuffix, sizeof(verboseSuffix), "%s %s", distanceText, altitudeText);
  if (measureRowSuffixWidth(verboseSuffix) <= OLED_WIDTH &&
      suffixLeavesMeaningfulLabelSpace(label, verboseSuffix)) {
    snprintf(suffixText, suffixLen, "%s", verboseSuffix);
    return;
  }

  if (pilot.distanceValid) {
    snprintf(distanceText, distanceLen, "%u", distanceKm);
  } else {
    snprintf(distanceText, distanceLen, "--");
  }
  snprintf(altitudeText, altitudeLen, "%d", pilot.altitudeM);
  // Compact exact fallback to preserve both values when the normal suffix is too wide.
  snprintf(compactSuffix, sizeof(compactSuffix), "%s/%s", distanceText, altitudeText);
  snprintf(suffixText, suffixLen, "%s", compactSuffix);
}

void formatPilotLine(const PilotStatus& pilot, char* out, size_t outLen) {
  char safeName[FANET_NAME_MAX_LEN + 1] = "-";
  char truncatedName[FANET_NAME_MAX_LEN + 1] = "-";
  char distanceText[12];
  char altitudeText[16];
  char suffixText[32];
  if (!pilot.name.isEmpty()) {
    pilot.name.toCharArray(safeName, sizeof(safeName));
  }

  formatPilotSuffix(pilot,
                    safeName,
                    distanceText,
                    sizeof(distanceText),
                    altitudeText,
                    sizeof(altitudeText),
                    suffixText,
                    sizeof(suffixText));
  truncatePilotNameForRow(safeName, suffixText, truncatedName, sizeof(truncatedName));
  if (truncatedName[0] != '\0') {
    snprintf(out, outLen, "%s %s", truncatedName, suffixText);
  } else {
    snprintf(out, outLen, "%s", suffixText);
  }
}

uint16_t pilotDisplayDistanceKm(const PilotStatus& pilot) {
    return pilot.distanceKm < 0.0f ? 0U : (uint16_t)lroundf(pilot.distanceKm);
}

bool pilotShouldSortBefore(const PilotStatus& lhs, const PilotStatus& rhs) {
  const uint8_t lhsPriority = pilotDisplayPriority(lhs);
  const uint8_t rhsPriority = pilotDisplayPriority(rhs);
  if (lhsPriority != rhsPriority) {
    return lhsPriority < rhsPriority;
  }

  if (lhs.sortDistanceValid != rhs.sortDistanceValid) {
    return lhs.sortDistanceValid;
  }

  if (!lhs.sortDistanceValid) {
    return lhs.lastUpdateMs > rhs.lastUpdateMs;
  }

  if (lhs.sortDistanceKm < rhs.sortDistanceKm) {
    return true;
  }
  if (lhs.sortDistanceKm > rhs.sortDistanceKm) {
    return false;
  }

  const uint16_t lhsDisplayDistanceKm = pilotDisplayDistanceKm(lhs);
  const uint16_t rhsDisplayDistanceKm = pilotDisplayDistanceKm(rhs);
  if (lhsDisplayDistanceKm < rhsDisplayDistanceKm) {
    return true;
  }
  if (lhsDisplayDistanceKm > rhsDisplayDistanceKm) {
    return false;
  }

  return lhs.lastUpdateMs > rhs.lastUpdateMs;
}

size_t collectActivePilotIndices(uint8_t* indices, size_t maxCount) {
  size_t count = 0;
  for (size_t i = 0; i < PILOT_CACHE_SIZE && count < maxCount; ++i) {
    if (displayState.pilots[i].used &&
        shouldDisplayAircraftType(displayState.pilots[i].aircraftType)) {
      indices[count++] = (uint8_t)i;
    }
  }

  for (size_t i = 0; i < count; ++i) {
    size_t best = i;
    for (size_t j = i + 1; j < count; ++j) {
      const PilotStatus& lhs = displayState.pilots[indices[j]];
      const PilotStatus& rhs = displayState.pilots[indices[best]];
      if (pilotShouldSortBefore(lhs, rhs)) {
        best = j;
      }
    }
    if (best != i) {
      const uint8_t tmp = indices[i];
      indices[i] = indices[best];
      indices[best] = tmp;
    }
  }

  return count;
}

uint32_t computeActivePilotSignature(const uint8_t* indices, size_t count) {
  uint32_t signature = (uint32_t)count;
  for (size_t i = 0; i < count; ++i) {
    const PilotStatus& pilot = displayState.pilots[indices[i]];
    const uint32_t key = ((uint32_t)pilot.vendor << 16) | pilot.address;
    signature ^= key * 16777619UL;
    signature += key;
  }
  return signature;
}

DisplayRowLayout computeDisplayRowLayout(size_t activePilots, size_t freshWeatherCount) {
  DisplayRowLayout layout{};
  layout.headerRows = activePilots <= 1 ? 2 : 0;

  if (activePilots > 2) {
    layout.pilotRows = OLED_TEXT_ROWS;
    return layout;
  }

  uint8_t reservedRows = layout.headerRows;
  const uint8_t availableWeatherRows = reservedRows >= OLED_TEXT_ROWS ? 0 : (OLED_TEXT_ROWS - reservedRows);
  if (availableWeatherRows == 0) {
    layout.pilotRows = reservedRows >= OLED_TEXT_ROWS ? 0 : (OLED_TEXT_ROWS - reservedRows);
    return layout;
  }

  // In the low-traffic layouts we keep the existing multi-row weather block,
  // then hand every remaining OLED text row to the pilot pager so extra pilot
  // entries can fill the screen instead of leaving unused rows behind.
  if (freshWeatherCount == 0) {
    layout.weatherRows = availableWeatherRows > 0 ? 1 : 0;
  } else {
    layout.weatherRows = (uint8_t)min(freshWeatherCount,
                                      (size_t)min((size_t)availableWeatherRows,
                                                  (size_t)WEATHER_DISPLAY_MAX_ROWS));
  }

  reservedRows += layout.weatherRows;
  layout.pilotRows = reservedRows >= OLED_TEXT_ROWS ? 0 : (OLED_TEXT_ROWS - reservedRows);
  return layout;
}

void updatePilotPage(size_t activePilots, uint8_t pilotRows, uint32_t activeSignatureValue, uint32_t now) {
  if (displayState.nextPilotPageMs == 0) {
    displayState.nextPilotPageMs = now + PILOT_PAGE_MS;
  }

  const size_t pageSize = pilotRows == 0 ? 1 : pilotRows;
  const size_t pageCount = activePilots == 0 ? 1 : ((activePilots + pageSize - 1) / pageSize);
  if (displayState.activePilotSignature != activeSignatureValue || displayState.pilotPageCount != pageCount) {
    displayState.activePilotSignature = activeSignatureValue;
    displayState.pilotPageCount = pageCount;
    displayState.nextPilotPageMs = now + PILOT_PAGE_MS;
    displayState.currentPilotPage = 0;
  }
  if (pageCount <= 1) {
    displayState.currentPilotPage = 0;
    if (deadlineReached(now, displayState.nextPilotPageMs)) {
      displayState.nextPilotPageMs = now + PILOT_PAGE_MS;
    }
    return;
  }

  if (displayState.currentPilotPage >= pageCount ||
      ((size_t)displayState.currentPilotPage * pageSize) >= activePilots) {
    displayState.currentPilotPage = 0;
    displayState.nextPilotPageMs = now + PILOT_PAGE_MS;
  }
  if (deadlineReached(now, displayState.nextPilotPageMs)) {
    const uint32_t elapsed = now - displayState.nextPilotPageMs;
    const uint32_t advances = 1 + (elapsed / PILOT_PAGE_MS);
    const size_t nextPage = ((size_t)displayState.currentPilotPage + (size_t)advances) % pageCount;
    displayState.currentPilotPage = (uint8_t)nextPage;
    displayState.nextPilotPageMs += advances * PILOT_PAGE_MS;
  }
}

void renderStatusDisplay() {
  if (!displayReady) {
    return;
  }
  const uint32_t now = millis();
  const bool wifiConnected = WiFi.status() == WL_CONNECTED;
  uint8_t freshWeatherIndices[WEATHER_CACHE_SIZE];
  const size_t freshWeatherCount = collectFreshWeatherIndices(freshWeatherIndices, WEATHER_CACHE_SIZE, now);
  char wifiIpText[16];
  if (wifiConnected) {
    snprintf(wifiIpText, sizeof(wifiIpText), "%s", WiFi.localIP().toString().c_str());
  } else {
    const IPAddress apIp = WiFi.softAPIP();
    if ((apIp[0] | apIp[1] | apIp[2] | apIp[3]) != 0) {
      snprintf(wifiIpText, sizeof(wifiIpText), "%s", apIp.toString().c_str());
    } else {
      snprintf(wifiIpText, sizeof(wifiIpText), "--");
    }
  }
  expireStalePilots(now);
  refreshPilotDistancesIfNeeded();

  uint8_t pilotIndices[PILOT_CACHE_SIZE];
  const size_t activePilots = collectActivePilotIndices(pilotIndices, PILOT_CACHE_SIZE);
  const uint32_t activeSignatureValue = computeActivePilotSignature(pilotIndices, activePilots);
  const DisplayRowLayout layout = computeDisplayRowLayout(activePilots, freshWeatherCount);
  updatePilotPage(activePilots, layout.pilotRows, activeSignatureValue, now);

  display.clearDisplay();
  display.setFont();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);

  uint8_t row = 0;
  if (activePilots <= 1) {
    char gpsTimeText[6];
    formatGpsTimeText(gpsTimeText, sizeof(gpsTimeText));
    drawHeaderRow(row++, gpsOk() ? "GPS: OK" : "GPS: NO", gpsTimeText);
    drawHeaderRow(row++, wifiConnected ? "WIFI: OK" : "WIFI: NO", wifiIpText);
  }

  if (layout.weatherRows > 0) {
    if (freshWeatherCount == 0) {
      drawTextRow(row++, "WX RX: NO");
    } else {
      for (size_t i = 0; i < layout.weatherRows && i < freshWeatherCount && row < OLED_TEXT_ROWS; ++i) {
        char weatherLine[96];
        formatWeatherLineForEntry(displayState.weatherStations[freshWeatherIndices[i]], weatherLine, sizeof(weatherLine));
        drawTextRow(row++, weatherLine);
      }
    }
  }

  if (activePilots > 0 && layout.pilotRows > 0) {
    const size_t pageSize = layout.pilotRows;
    const size_t start = displayState.currentPilotPage * pageSize;
    const size_t end = min(activePilots, start + pageSize);
    for (size_t i = start; i < end && row < OLED_TEXT_ROWS; ++i) {
      char line[96];
      formatPilotLine(displayState.pilots[pilotIndices[i]], line, sizeof(line));
      drawTextRow(row++, line);
    }
  }

  display.display();
}

void updateMarqueeTextWidth() {
  if (!displayReady) {
    displayState.marqueeTextWidth = 0;
    return;
  }
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t textHeight = 0;
  display.setTextSize(BGSC_TEXT_SIZE);
  display.getTextBounds(BGSC_TEXT, 0, 0, &x1, &y1, &displayState.marqueeTextWidth, &textHeight);
}

void beginMarquee() {
  const uint32_t now = millis();
  displayState.marqueeActive = true;
  displayState.pilotPageWasDueAtMarqueeStart = deadlineReached(now, displayState.nextPilotPageMs);
  displayState.pilotPageRemainingMs = displayState.pilotPageWasDueAtMarqueeStart
                                          ? 0
                                          : (displayState.nextPilotPageMs - now);
  updateMarqueeTextWidth();
  displayState.nextMarqueeMs += BGSC_MARQUEE_PERIOD_MS;
  while (deadlineReached(now, displayState.nextMarqueeMs)) {
    displayState.nextMarqueeMs += BGSC_MARQUEE_PERIOD_MS;
  }
  displayState.marqueeX = OLED_WIDTH;
  displayState.lastMarqueeStepMs = 0;
}

void renderMarquee() {
  if (!displayReady) {
    return;
  }

  const uint32_t now = millis();
  if (!displayState.marqueeActive) {
    if (deadlineReached(now, displayState.nextMarqueeMs)) {
      beginMarquee();
    } else {
      return;
    }
  }

  if ((now - displayState.lastMarqueeStepMs) < BGSC_MARQUEE_STEP_MS) {
    return;
  }
  displayState.lastMarqueeStepMs = now;

  display.clearDisplay();
  display.setTextSize(BGSC_TEXT_SIZE);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(displayState.marqueeX, (OLED_HEIGHT - (BGSC_TEXT_SIZE * 8)) / 2);
  display.print(BGSC_TEXT);
  display.display();

  displayState.marqueeX -= BGSC_MARQUEE_STEP_PX;
  if (displayState.marqueeX < -(int16_t)displayState.marqueeTextWidth) {
    displayState.marqueeActive = false;
    displayState.nextPilotPageMs = displayState.pilotPageWasDueAtMarqueeStart
                                       ? now
                                       : (now + displayState.pilotPageRemainingMs);
    renderStatusDisplay();
  }
}

void updateDisplay() {
  if (!displayReady) {
    return;
  }

  const uint32_t now = millis();
  if (updateNewPilotPopupState(now)) {
    if ((now - displayState.lastDisplayRefreshMs) < DISPLAY_REFRESH_MS) {
      return;
    }

    displayState.lastDisplayRefreshMs = now;
    renderNewPilotPopup();
    return;
  }

  if (displayState.marqueeActive || deadlineReached(now, displayState.nextMarqueeMs)) {
    renderMarquee();
    return;
  }

  if ((now - displayState.lastDisplayRefreshMs) < DISPLAY_REFRESH_MS) {
    return;
  }

  displayState.lastDisplayRefreshMs = now;
  renderStatusDisplay();
}

void initDisplay() {
  displayReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDRESS);
  if (!displayReady) {
    displayState.marqueeActive = false;
    displayState.marqueeTextWidth = 0;
    displayState.nextMarqueeMs = 0;
    displayState.nextPilotPageMs = 0;
    Serial.println("[OLED] init failed; headless mode active, RX/JSON continue");
    return;
  }

  display.clearDisplay();
  display.setFont();
  display.cp437(true);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(0, 0);
  display.println("xiao-breezeGS");
  display.println("T-Beam OLED OK");
  display.display();

  updateMarqueeTextWidth();
  displayState.nextMarqueeMs = millis() + BGSC_MARQUEE_PERIOD_MS;
  displayState.nextPilotPageMs = millis() + PILOT_PAGE_MS;
  displayState.nextWeatherToggleMs = millis() + WX_LINE_ALTERNATE_MS;
  renderStatusDisplay();
}

void handleWeatherPacket(const uint8_t* data, size_t len) {
  WeatherStatus decodedWeather = {};
  if (!decodeWeatherPacket(data, len, decodedWeather)) {
    return;
  }

  const uint32_t now = millis();
  const int slot = ensureWeatherEntry(decodedWeather.vendor, decodedWeather.address);
  if (slot < 0) {
    return;
  }

  const WeatherStatus& currentWeather = displayState.weatherStations[slot];
  const bool changed = !currentWeather.valid ||
                       currentWeather.vendor != decodedWeather.vendor ||
                       currentWeather.address != decodedWeather.address ||
                       currentWeather.temperatureValid != decodedWeather.temperatureValid ||
                       currentWeather.temperatureTenthsC != decodedWeather.temperatureTenthsC ||
                       currentWeather.windDirectionDeg != decodedWeather.windDirectionDeg ||
                       currentWeather.windSpeedKmh != decodedWeather.windSpeedKmh ||
                       currentWeather.gustKmh != decodedWeather.gustKmh;
  decodedWeather.lastUpdateMs = now;
  displayState.weatherStations[slot] = decodedWeather;

  if (changed &&
      (displayState.lastWeatherDebugMs == 0 ||
       (uint32_t)(now - displayState.lastWeatherDebugMs) >= WX_DEBUG_INTERVAL_MS)) {
    char line[96];
    formatWeatherLineForEntry(decodedWeather, line, sizeof(line));
    Serial.printf("[WX] %s\n", line);
    displayState.lastWeatherDebugMs = now;
  }
}

void handleNamePacket(const uint8_t* data, size_t len) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) ||
      fanetPacketType(data, len) != FANET_TYPE_NAME ||
      len <= sizeof(FanetHeader)) {
    return;
  }

  const size_t rawLen = len - sizeof(FanetHeader);
  if (rawLen == 0 || rawLen > FANET_NAME_MAX_LEN) {
    return;
  }

  String cleanName;
  cleanName.reserve(rawLen);
  for (size_t i = 0; i < rawLen; ++i) {
    const char c = (char)data[sizeof(FanetHeader) + i];
    if (c < 32 || c > 126) {
      return;
    }
    cleanName += c;
  }

  rememberDeviceName(header.vendor, header.address, cleanName);
  refreshNewPilotPopupLabel(header.vendor, header.address);
}

void handleTrackingPacket(const uint8_t* data, size_t len) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) || len < (sizeof(FanetHeader) + 8u)) {
    return;
  }

  const float lat = (float)decodeSigned24(data + sizeof(FanetHeader)) / 93206.0f;
  const float lon = (float)decodeSigned24(data + sizeof(FanetHeader) + 3u) / 46603.0f;
  const uint16_t altitudeWord = (uint16_t)data[sizeof(FanetHeader) + 6u] |
                                ((uint16_t)data[sizeof(FanetHeader) + 7u] << 8);
  const int altitudeM = (int)(altitudeWord & 0x07FFu) * ((altitudeWord & 0x0800u) ? 4 : 1);
  const uint8_t aircraftType = (uint8_t)((altitudeWord >> 12) & 0x07u);

  const uint32_t now = millis();
  const bool isNewPilotIdentity = rememberKnownPilot(header.vendor, header.address, now);
  const bool isNewPilot = findPilotEntry(header.vendor, header.address) < 0;
  const int slot = ensurePilotEntry(header.vendor, header.address);
  if (slot < 0) {
    return;
  }

  PilotStatus& pilot = displayState.pilots[slot];
  const uint8_t previousAircraftType = pilot.aircraftType;
  pilot.used = true;
  pilot.vendor = header.vendor;
  pilot.address = header.address;
  pilot.latitude = lat;
  pilot.longitude = lon;
  pilot.altitudeM = altitudeM;
  pilot.aircraftType = aircraftType;
  pilot.lastUpdateMs = now;
  pilot.name = lookupDeviceName(header.vendor, header.address);
  recalculatePilotDistance(pilot);

  if (isNewPilotIdentity) {
    startNewPilotPopup(header.vendor, header.address);
  }

  if (isNewPilot || previousAircraftType != aircraftType) {
    Serial.printf("[PILOT] V%02X-%04X type=%s priority=%s display=%s\n",
                  header.vendor,
                  header.address,
                  aircraftTypeLabel(aircraftType),
                  pilotPriorityLabel(pilot),
                  shouldDisplayAircraftType(aircraftType) ? "on" : "off");
  }
}

void updateDisplayStateFromPacket(const uint8_t* data, size_t len) {
  switch (fanetPacketType(data, len)) {
    case FANET_TYPE_WEATHER:
      handleWeatherPacket(data, len);
      break;
    case FANET_TYPE_NAME:
      handleNamePacket(data, len);
      break;
    case FANET_TYPE_TRACKING:
      handleTrackingPacket(data, len);
      break;
    default:
      break;
  }
}

void pumpGps() {
  const uint32_t start = millis();
  while (GPSSerial.available() && (millis() - start) < GPS_PUMP_BUDGET_MS) {
    gps.encode(static_cast<char>(GPSSerial.read()));
  }
}

bool startReceive() {
  rxFlag = false;
  const int state = radio.startReceive();
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] startReceive failed: %d\n", state);
    return false;
  }
  return true;
}

void setRadioIrqAction() {
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
  radio.setDio0Action(onRadioIrq, RISING);
#else
  radio.setDio1Action(onRadioIrq);
#endif
}

bool applyProfile(size_t index) {
  if (index >= PROFILE_COUNT) {
    return false;
  }

  activeProfile = index;
  profileStartMs = millis();
  const RadioProfile& profile = profiles[activeProfile];

  pulseRadioReset();
  setFrontendRx();
  waitForBusyLow(25, "radio reset");
  printRadioPreflight(profile);

  const int state = radio.begin(profile.frequencyMhz,
                                profile.bandwidthKhz,
                                profile.spreadingFactor,
                                profile.codingRate,
                                profile.syncWord,
                                2);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] radio.begin failed on profile %s: %d (%s)\n",
                  profile.name,
                  state,
                  radioStateToText(state));
    Serial.printf("[LoRa] Hint: verify %s and ACTIVE_BOARD_PROFILE near the top of this sketch.\n",
                  LORA_CHIP_SELECTOR_TEXT);
    Serial.printf("[LoRa] Current chip=%s board profile=%s.\n",
                  LORA_CHIP_NAME,
                  BOARD_PROFILE_NAME);
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1276
    Serial.println("[LoRa] SX1276 mode expects DIO0 on the IRQ pin and leaves BUSY/RXEN/TXEN unused.");
#else
    Serial.println("[LoRa] SX1262 mode expects DIO1 plus BUSY; try another board profile if your board uses different frontend control.");
#endif
    return false;
  }

  radio.setCRC(profile.crcEnabled);
#if ACTIVE_LORA_CHIP == LORA_CHIP_SX1262
  radio.setRxBoostedGainMode(true);
#endif
  setRadioIrqAction();

  Serial.printf("[LoRa] profile=%s freq=%.1f bw=%.1f sf=%u cr=4/%u sw=0x%02X crc=%s\n",
                profile.name,
                profile.frequencyMhz,
                profile.bandwidthKhz,
                profile.spreadingFactor,
                profile.codingRate,
                profile.syncWord,
                profile.crcEnabled ? "on" : "off");

  return startReceive();
}

void emitRxJson(const uint8_t* data, size_t len, const char* source) {
  JsonDocument doc;
  JsonObject profile = doc["profile"].to<JsonObject>();
  JsonObject counters = doc["counters"].to<JsonObject>();
  JsonObject gpsObj;

  doc["event"] = "rx";
  doc["ms"] = millis();
  doc["source"] = source;

  profile["index"] = activeProfile;
  profile["name"] = profiles[activeProfile].name;
  profile["freq_mhz"] = profiles[activeProfile].frequencyMhz;
  profile["bw_khz"] = profiles[activeProfile].bandwidthKhz;
  profile["sf"] = profiles[activeProfile].spreadingFactor;
  profile["cr"] = profiles[activeProfile].codingRate;
  profile["sync_word"] = profiles[activeProfile].syncWord;
  profile["crc"] = profiles[activeProfile].crcEnabled;

  doc["len"] = len;
  doc["hex"] = payloadToHex(data, len);
  doc["rssi"] = lastRssi;
  doc["snr"] = lastSnr;

  counters["irq"] = irqCount;
  counters["poll"] = rxPoll;
  counters["ok"] = rxOk;
  counters["crc"] = rxCrc;
  counters["err"] = rxErr;
  counters["profile_switches"] = profileSwitches;

  doc["gps_fix"] = gps.location.isValid();
  if (gps.location.isValid()) {
    gpsObj = doc["gps"].to<JsonObject>();
    gpsObj["lat"] = gps.location.lat();
    gpsObj["lon"] = gps.location.lng();
    if (gps.altitude.isValid()) {
      gpsObj["alt_m"] = gps.altitude.meters();
    }
    if (gps.speed.isValid()) {
      gpsObj["speed_kmph"] = gps.speed.kmph();
    }
    if (gps.course.isValid()) {
      gpsObj["course_deg"] = gps.course.deg();
    }
    if (gps.satellites.isValid()) {
      gpsObj["sats"] = gps.satellites.value();
    }
    if (gps.hdop.isValid()) {
      gpsObj["hdop"] = gps.hdop.hdop();
    }
  }

  serializeJson(doc, Serial);
  Serial.println();
}

void handleReceive(const char* source) {
  uint8_t buffer[255];
  const int len = radio.getPacketLength();

  if (len <= 0 || len > static_cast<int>(sizeof(buffer))) {
    rxErr++;
    Serial.printf("[RX] invalid packet length via %s: %d\n", source, len);
    startReceive();
    return;
  }

  const int state = radio.readData(buffer, len);
  if (state == RADIOLIB_ERR_NONE) {
    rxOk++;
    lastRxMs = millis();
    lastRssi = radio.getRSSI();
    lastSnr = radio.getSNR();
    setLed(true);
    emitRxJson(buffer, static_cast<size_t>(len), source);
    updateDisplayStateFromPacket(buffer, static_cast<size_t>(len));
    setLed(false);
  } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
    rxCrc++;
    Serial.printf("[RX] CRC mismatch via %s on %s\n", source, profiles[activeProfile].name);
  } else {
    rxErr++;
    Serial.printf("[RX] readData failed via %s: %d\n", source, state);
  }

  setFrontendRx();
  startReceive();
}

void initWiFi() {
  WiFi.mode(WIFI_STA);
  wifiConnected = false;
  wifiApStarted = false;
  wifiLastAttempt = 0;
  lastWiFiCheckMs = 0;
  wifiConnectErrorCount = 0;
}

void runWiFi() {
  const uint32_t now = millis();
  if ((now - lastWiFiCheckMs) < WIFI_CHECK_INTERVAL_MS) {
    return;
  }
  lastWiFiCheckMs = now;

  const bool staConfigured = strlen(Config::WIFI_SSID) > 0;
  const wl_status_t staStatus = WiFi.status();
  const bool staConnected = staStatus == WL_CONNECTED;
  const bool keepAp = Config::KEEP_AP || !staConfigured || !staConnected;
  const wifi_mode_t targetMode = keepAp ? WIFI_MODE_APSTA : WIFI_MODE_STA;

  if (WiFi.getMode() != targetMode) {
    Serial.printf("[WiFi] Switching mode to %s\n", keepAp ? "AP+STA" : "STA");
    WiFi.mode(targetMode);
    if (!keepAp) {
      wifiApStarted = false;
    }
  }

  if (keepAp && !wifiApStarted) {
    if (WiFi.softAP(Config::AP_SSID, Config::AP_PASSWORD)) {
      wifiApStarted = true;
      Serial.printf("[WiFi] AP started: %s (IP: %s)\n",
                    Config::AP_SSID, WiFi.softAPIP().toString().c_str());
    } else {
      Serial.println("[WiFi] Failed to start AP");
      wifiApStarted = true;
    }
  }

  if (!staConfigured) {
    wifiConnected = false;
    return;
  }

  if (!staConnected) {
    const uint32_t retryInterval = (wifiConnectErrorCount < 3) ? WIFI_RETRY_INTERVAL_MS : WIFI_RETRY_BACKOFF_MS;
    if (wifiLastAttempt == 0 || (now - wifiLastAttempt) >= retryInterval) {
      wifiLastAttempt = now;
      if (wifiConnectErrorCount < 3) {
        wifiConnectErrorCount++;
      }
      Serial.printf("[WiFi] Connecting to %s ...\n", Config::WIFI_SSID);
      WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
    }
    wifiConnected = false;
    return;
  }

  if (!wifiConnected) {
    wifiConnected = true;
    wifiConnectErrorCount = 0;
    Serial.printf("[WiFi] Connected. IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.println("GS_IP:" + WiFi.localIP().toString());
  }
}

void maybeScanProfile() {
#if ENABLE_PROFILE_SCAN
  if ((millis() - lastRxMs) < PROFILE_SCAN_IDLE_MS) {
    return;
  }
  if ((millis() - profileStartMs) < PROFILE_SCAN_IDLE_MS) {
    return;
  }

  const size_t nextProfile = (activeProfile + 1) % PROFILE_COUNT;
  profileSwitches++;
  Serial.printf("[SCAN] switching profile %s -> %s\n",
                profiles[activeProfile].name,
                profiles[nextProfile].name);
  applyProfile(nextProfile);
#endif
}

void printDebugLine() {
  Serial.printf("[DBG] profile=%s %s=%d BUSY=%d irq=%lu poll=%lu ok=%lu crc=%lu err=%lu gpsFix=%d sats=%lu chars=%lu\n",
                profiles[activeProfile].name,
                LORA_IRQ_LABEL,
                readPinOrNc(PIN_LORA_IRQ),
                readPinOrNc(PIN_LORA_BUSY),
                static_cast<unsigned long>(irqCount),
                static_cast<unsigned long>(rxPoll),
                static_cast<unsigned long>(rxOk),
                static_cast<unsigned long>(rxCrc),
                static_cast<unsigned long>(rxErr),
                gps.location.isValid() ? 1 : 0,
                gps.satellites.isValid() ? static_cast<unsigned long>(gps.satellites.value()) : 0UL,
                static_cast<unsigned long>(gps.charsProcessed()));
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_LED, OUTPUT);
  setLed(false);

  pinMode(PIN_LORA_CS, OUTPUT);
  digitalWrite(PIN_LORA_CS, HIGH);
  configureInputPin(PIN_LORA_IRQ, LORA_IRQ_LABEL);
  configureInputPin(PIN_LORA_BUSY, "BUSY");

  Serial.println();
  Serial.println("=== T-Beam / TTGO FANET RX ===");
  Serial.printf("[LoRa] chip: %s\n", LORA_CHIP_NAME);
  Serial.printf("[LoRa] selector: %s\n", LORA_CHIP_SELECTOR_TEXT);
  Serial.printf("[BOARD] Default-select via ACTIVE_BOARD_PROFILE; current=%s (%s)\n",
                BOARD_PROFILE_NAME,
                BOARD_PROFILE_LABEL);
  Serial.printf("[BOARD] %s\n", BOARD_PROFILE_NOTE);
  printBoardPinMap();

  setupPeripheralPower();
  delay(100);
  initDisplay();
  initWiFi();

  GPSSerial.begin(GPS_BAUD_RATE, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_CS);
  SPI.setFrequency(LORA_SPI_FREQUENCY_HZ);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);

  setFrontendRx();
  lastRxMs = millis();
  lastDebugMs = millis();

  if (!applyProfile(0)) {
    Serial.printf("[FATAL] profile init failed with board profile %s\n", BOARD_PROFILE_NAME);
    while (true) {
      setLed(true);
      delay(150);
      setLed(false);
      delay(150);
    }
  }

  Serial.println("[OK] RX started");
}

void loop() {
  pumpGps();
  runWiFi();

  if (rxFlag) {
    rxFlag = false;
    handleReceive("irq");
  } else if (readPinOrNc(PIN_LORA_IRQ) == HIGH) {
    rxPoll++;
    handleReceive("poll-irq");
  }

  maybeScanProfile();

  if ((millis() - lastDebugMs) >= DEBUG_INTERVAL_MS) {
    lastDebugMs = millis();
    printDebugLine();
  }

  updateDisplay();
}
