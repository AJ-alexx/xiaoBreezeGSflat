/*
 * =============================================================================
 *  tbeam_full_sx1262_868.ino
 * =============================================================================
 *  Receive-focused FANET LoRa sketch for the LILYGO T-Beam Meshtastic LoRa32
 *  868 MHz board with ESP32, AXP2101, GPS NEO-6M and SX1262.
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
// Pin definitions - typical for T-Beam v1.2; adjust if needed
// -----------------------------------------------------------------------------
#define PIN_I2C_SDA         21
#define PIN_I2C_SCL         22

#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_RESET_PIN      -1
#define OLED_I2C_ADDRESS    0x3C

#define PIN_GPS_RX          34  // GPS TX -> ESP32 RX
#define PIN_GPS_TX          12  // ESP32 TX -> GPS RX
#define GPS_BAUD_RATE       9600

#define PIN_LED             4
#define LED_ON              LOW

#define PIN_LORA_SCK        5
#define PIN_LORA_MISO       19
#define PIN_LORA_MOSI       27
#define PIN_LORA_CS         18
#define PIN_LORA_DIO1       33
#define PIN_LORA_RST        23
#define PIN_LORA_BUSY       32
#define PIN_LORA_RXEN       26
#define PIN_LORA_TXEN       25

// -----------------------------------------------------------------------------
// LoRa receive configuration
// -----------------------------------------------------------------------------
#define ENABLE_PROFILE_SCAN     1
#define DEBUG_INTERVAL_MS       5000UL
#define PROFILE_SCAN_IDLE_MS    20000UL
#define GPS_PUMP_BUDGET_MS      8UL
#define DISPLAY_REFRESH_MS      250UL
#define WX_RX_HOLD_MS           60000UL
#define BGSC_MARQUEE_PERIOD_MS  180000UL
#define BGSC_MARQUEE_STEP_MS    30UL
#define BGSC_MARQUEE_STEP_PX    2
#define BGSC_TEXT               "1.BGSC"
#define BGSC_TEXT_SIZE          5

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
SX1262 radio = new Module(PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY);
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

struct FanetHeader {
  uint8_t typeAndFlags;
  uint8_t vendor;
  uint16_t address;
} __attribute__((packed));

struct FlightStatus {
  uint8_t vendor = 0;
  uint16_t address = 0;
  String name = "-";
  float distanceKm = 0.0f;
  int altitudeM = 0;
  bool valid = false;
  bool preferredAircraft = false;
};

struct NameCacheEntry {
  bool used = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  String name;
};

constexpr uint8_t FANET_TYPE_TRACKING = 0x01;
constexpr uint8_t FANET_TYPE_NAME = 0x02;
constexpr uint8_t FANET_TYPE_WEATHER = 0x04;
constexpr uint8_t FANET_AIRCRAFT_PARAGLIDER = 0x01;
constexpr uint8_t FANET_AIRCRAFT_HANGGLIDER = 0x02;
constexpr size_t FANET_NAME_MAX_LEN = 64;
constexpr size_t NAME_CACHE_SIZE = 12;

struct DisplayState {
  NameCacheEntry nameCache[NAME_CACHE_SIZE];
  FlightStatus latestFlightStatus;
  char flightLine[32] = "FLUG: - 0km 0m";
  uint32_t lastWeatherRxMs = 0;
  uint32_t lastDisplayRefreshMs = 0;
  uint32_t nextMarqueeMs = BGSC_MARQUEE_PERIOD_MS;
  bool marqueeActive = false;
  int16_t marqueeX = OLED_WIDTH;
  uint16_t marqueeTextWidth = sizeof(BGSC_TEXT) - 1;
  uint32_t lastMarqueeStepMs = 0;
};

DisplayState displayState;

void IRAM_ATTR onRadioIrq() {
  rxFlag = true;
  irqCount++;
}

void setLed(bool on) {
  digitalWrite(PIN_LED, on ? LED_ON : !LED_ON);
}

void setFrontendRx() {
  pinMode(PIN_LORA_RXEN, OUTPUT);
  pinMode(PIN_LORA_TXEN, OUTPUT);
  digitalWrite(PIN_LORA_RXEN, HIGH);
  digitalWrite(PIN_LORA_TXEN, LOW);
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

  if (displayState.latestFlightStatus.valid &&
      displayState.latestFlightStatus.vendor == vendor &&
      displayState.latestFlightStatus.address == address) {
    displayState.latestFlightStatus.name = name;
    refreshFlightLine();
  }
}

String lookupDeviceName(uint8_t vendor, uint16_t address) {
  const int slot = findNameCacheEntry(vendor, address);
  if (slot >= 0 && !displayState.nameCache[slot].name.isEmpty()) {
    return displayState.nameCache[slot].name;
  }
  return "-";
}

bool gpsOk() {
  return gps.location.isValid() && gps.location.age() < 10000;
}

bool weatherRxOk() {
  return displayState.lastWeatherRxMs != 0 && (millis() - displayState.lastWeatherRxMs) <= WX_RX_HOLD_MS;
}

uint16_t measureTextWidth(const char* text) {
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t textWidth = 0;
  uint16_t textHeight = 0;
  if (displayReady) {
    display.getTextBounds(text, 0, 0, &x1, &y1, &textWidth, &textHeight);
  } else {
    textWidth = (uint16_t)(strlen(text) * 6u);
  }
  return textWidth;
}

void refreshFlightLine() {
  char safeName[FANET_NAME_MAX_LEN + 1] = "-";
  if (!displayState.latestFlightStatus.name.isEmpty()) {
    displayState.latestFlightStatus.name.toCharArray(safeName, sizeof(safeName));
  }

  const uint16_t distanceKm = displayState.latestFlightStatus.distanceKm < 0.0f ? 0U : (uint16_t)lroundf(displayState.latestFlightStatus.distanceKm);
  snprintf(displayState.flightLine, sizeof(displayState.flightLine), "FLUG: %s %ukm %dm",
           safeName, distanceKm, displayState.latestFlightStatus.altitudeM);

  while (measureTextWidth(displayState.flightLine) > OLED_WIDTH && strlen(safeName) > 1) {
    safeName[strlen(safeName) - 1] = '\0';
    snprintf(displayState.flightLine, sizeof(displayState.flightLine), "FLUG: %s %ukm %dm",
             safeName, distanceKm, displayState.latestFlightStatus.altitudeM);
  }
}

void renderStatusDisplay() {
  if (!displayReady) {
    return;
  }
  const bool wifiConnected = WiFi.status() == WL_CONNECTED;
  const bool wifiConnected = WiFi.status() == WL_CONNECTED;

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  display.setCursor(0, 0);
  display.print("GPS: ");
  display.println(gpsOk() ? "OK" : "NO");
  display.print("WIFI: ");
  display.println(wifiConnected ? "OK" : "NO");
  display.print("WX RX: ");
  display.println(weatherRxOk() ? "OK" : "NO");
  display.println(displayState.flightLine);
  display.display();
}

void updateMarqueeTextWidth() {
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t textHeight = 0;
  display.setTextSize(BGSC_TEXT_SIZE);
  display.getTextBounds(BGSC_TEXT, 0, 0, &x1, &y1, &displayState.marqueeTextWidth, &textHeight);
}

void beginMarquee() {
  displayState.marqueeActive = true;
  updateMarqueeTextWidth();
  displayState.nextMarqueeMs += BGSC_MARQUEE_PERIOD_MS;
  while ((int32_t)(millis() - displayState.nextMarqueeMs) >= 0) {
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
    if ((int32_t)(now - displayState.nextMarqueeMs) >= 0) {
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
    renderStatusDisplay();
  }
}

void updateDisplay() {
  if (!displayReady) {
    return;
  }

  const uint32_t now = millis();
  if (displayState.marqueeActive || (int32_t)(now - displayState.nextMarqueeMs) >= 0) {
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
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  displayReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDRESS);
  if (!displayReady) {
    Serial.println("[OLED] init failed, continuing headless");
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(0, 0);
  display.println("xiao-breezeGS");
  display.println("T-Beam OLED OK");
  display.display();

  updateMarqueeTextWidth();
  displayState.nextMarqueeMs = millis() + BGSC_MARQUEE_PERIOD_MS;
  refreshFlightLine();
  renderStatusDisplay();
}

void handleWeatherPacket() {
  displayState.lastWeatherRxMs = millis();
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
  const bool preferredAircraft = aircraftType == FANET_AIRCRAFT_PARAGLIDER ||
                                 aircraftType == FANET_AIRCRAFT_HANGGLIDER;
  const bool sameDevice = displayState.latestFlightStatus.valid &&
                          displayState.latestFlightStatus.vendor == header.vendor &&
                          displayState.latestFlightStatus.address == header.address;

  if (!sameDevice &&
      displayState.latestFlightStatus.valid &&
      displayState.latestFlightStatus.preferredAircraft &&
      !preferredAircraft) {
    return;
  }

  displayState.latestFlightStatus.vendor = header.vendor;
  displayState.latestFlightStatus.address = header.address;
  displayState.latestFlightStatus.altitudeM = altitudeM;
  displayState.latestFlightStatus.preferredAircraft = preferredAircraft;
  displayState.latestFlightStatus.valid = true;

  if (gpsOk()) {
    displayState.latestFlightStatus.distanceKm = haversineKm(gps.location.lat(), gps.location.lng(), lat, lon);
  } else {
    displayState.latestFlightStatus.distanceKm = 0.0f;
  }

  displayState.latestFlightStatus.name = lookupDeviceName(header.vendor, header.address);
  refreshFlightLine();
}

void updateDisplayStateFromPacket(const uint8_t* data, size_t len) {
  switch (fanetPacketType(data, len)) {
    case FANET_TYPE_WEATHER:
      handleWeatherPacket();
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

bool applyProfile(size_t index) {
  if (index >= PROFILE_COUNT) {
    return false;
  }

  activeProfile = index;
  profileStartMs = millis();
  const RadioProfile& profile = profiles[activeProfile];

  pulseRadioReset();
  setFrontendRx();

  const int state = radio.begin(profile.frequencyMhz,
                                profile.bandwidthKhz,
                                profile.spreadingFactor,
                                profile.codingRate,
                                profile.syncWord,
                                2);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] radio.begin failed on profile %s: %d\n", profile.name, state);
    return false;
  }

  radio.setCRC(profile.crcEnabled);
  radio.setRxBoostedGainMode(true);
  radio.setDio1Action(onRadioIrq);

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
  Serial.printf("[DBG] profile=%s DIO1=%d BUSY=%d irq=%lu poll=%lu ok=%lu crc=%lu err=%lu gpsFix=%d sats=%lu chars=%lu\n",
                profiles[activeProfile].name,
                digitalRead(PIN_LORA_DIO1),
                digitalRead(PIN_LORA_BUSY),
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

  pinMode(PIN_LORA_DIO1, INPUT);
  pinMode(PIN_LORA_BUSY, INPUT);

  Serial.println();
  Serial.println("=== T-Beam AXP2101 v1.2 SX1262 RX ===");
  Serial.println("Pins are typical for T-Beam v1.2; adjust if needed.");
  Serial.printf("[PINS] CS=%d DIO1=%d RST=%d BUSY=%d RXEN=%d TXEN=%d MOSI=%d MISO=%d SCK=%d GPS_RX=%d GPS_TX=%d LED=%d\n",
                PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY,
                PIN_LORA_RXEN, PIN_LORA_TXEN, PIN_LORA_MOSI, PIN_LORA_MISO,
                PIN_LORA_SCK, PIN_GPS_RX, PIN_GPS_TX, PIN_LED);

  setupPeripheralPower();
  delay(100);
  initDisplay();

  GPSSerial.begin(GPS_BAUD_RATE, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_CS);
  SPI.setFrequency(4000000);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);

  setFrontendRx();
  lastRxMs = millis();
  lastDebugMs = millis();

  if (!applyProfile(0)) {
    Serial.println("[FATAL] profile init failed");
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

  if (rxFlag) {
    rxFlag = false;
    handleReceive("irq");
  } else if (digitalRead(PIN_LORA_DIO1) == HIGH) {
    rxPoll++;
    handleReceive("poll-dio1");
  }

  maybeScanProfile();

  if ((millis() - lastDebugMs) >= DEBUG_INTERVAL_MS) {
    lastDebugMs = millis();
    printDebugLine();
  }

  updateDisplay();
}
