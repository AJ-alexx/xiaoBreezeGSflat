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
#include <RadioLib.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>

#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>

// -----------------------------------------------------------------------------
// Pin definitions - typical for T-Beam v1.2; adjust if needed
// -----------------------------------------------------------------------------
#define PIN_I2C_SDA         21
#define PIN_I2C_SCL         22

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
}
