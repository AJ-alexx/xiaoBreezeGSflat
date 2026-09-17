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
#include <HTTPClient.h>
#include <Preferences.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <FS.h>
#include <LittleFS.h>
#include <Update.h>
#include <esp_partition.h>
#include <RadioLib.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>

#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>

#ifndef FW_VERSION
#define FW_VERSION "lilygo-standalone"
#endif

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

#define DEFAULT_STA_SSID    "MyWiFi SSID"
#define DEFAULT_STA_PASSWD  "mywifipassword"
#define DEFAULT_APRS_SERVER "aprs.glidernet.org"

namespace Config {
  // Runtime-persisted defaults aligned with BreezedudeGS placeholder values.
  const char* WIFI_SSID         = DEFAULT_STA_SSID;
  const char* WIFI_PASSWORD     = DEFAULT_STA_PASSWD;
  const char* AP_SSID           = "BD-Groundstation";
  const char* AP_PASSWORD       = "configureme";
  const bool KEEP_AP            = true;
  const char* DEVICE_NAME       = "MyGS";
  const float GS_LATITUDE       = 47.0f;
  const float GS_LONGITUDE      = 12.0f;
  const int GS_ELEVATION_M      = 400;
  const bool SEND_APRS          = false;
  const bool SEND_BREEZEDUDE    = true;
  const char* APRS_SERVER       = DEFAULT_APRS_SERVER;
  const int APRS_PORT           = 14580;
  const char* NTP_SERVER        = "pool.ntp.org";
  const char* BREEZEDUDE_URL    = "http://fanet.breezedude.de/submit_weather";
  const char* BREEZEDUDE_HWINFO_URL = "http://fanet.breezedude.de/submit_hwinfo";
}

static constexpr uint32_t EXPECTED_FS_OFFSET = 0x290000;
static constexpr uint32_t EXPECTED_FS_SIZE = 0x160000;
static constexpr int UPDATE_TYPE_SPIFFS = 100;  // U_SPIFFS

const char FALLBACK_FS_UPDATER_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8"/>
  <meta name="viewport" content="width=device-width,initial-scale=1"/>
  <title>Breezedude Recovery</title>
  <style>
    body{font-family:sans-serif;margin:1.5rem;background:#f7f7f7;color:#111}
    .card{max-width:560px;margin:0 auto;background:#fff;padding:1rem 1.2rem;border-radius:10px;box-shadow:0 2px 10px rgba(0,0,0,.08)}
    h1{margin-top:0;font-size:1.2rem}
    h2{margin:.9rem 0 .4rem 0;font-size:1rem}
    .row{display:flex;align-items:center;gap:.5rem;margin:.4rem 0;font-size:.9rem}
    .dot{width:10px;height:10px;border-radius:50%;flex-shrink:0}
    .ok{background:#22c55e}.bad{background:#ef4444}.unkn{background:#94a3b8}
    label{display:block;margin-top:.5rem;font-size:.9rem;color:#444}
    input[type=file]{display:block;margin:.3rem 0 .5rem;width:100%;padding:.5rem;box-sizing:border-box;font-size:1rem}
    input[type=text],input[type=password]{display:block;margin:.25rem 0 .4rem;width:100%;padding:.5rem;box-sizing:border-box;font-size:1rem}
    button{margin-top:.4rem;width:100%;padding:.65rem;font-size:1rem;cursor:pointer}
    .secondary{background:#f0f0f0;border:1px solid #cfcfcf}
    .wifi{background:#f8fafc;border:1px solid #e2e8f0;border-radius:8px;padding:.7rem .8rem;margin:.6rem 0}
    .hint{font-size:.82rem;color:#4b5563;line-height:1.3}
    progress{width:100%;height:18px;margin-top:.6rem;display:none}
    #pct{font-size:.85rem;color:#555;display:none}
    #status{margin-top:.6rem;font-weight:600;font-size:.95rem}
    #wifiStatus{margin-top:.45rem;font-size:.9rem;font-weight:600}
    hr{border:none;border-top:1px solid #e5e7eb;margin:.8rem 0}
  </style>
</head>
<body>
<div class="card">
  <h1>Breezedude Recovery (LilyGO T-Beam)</h1>
  <div class="row"><div class="dot unkn" id="ptDot"></div><span id="ptText">Checking partition table...</span></div>

  <div class="wifi">
    <h2>WiFi STA Setup</h2>
    <div class="hint">Set STA credentials</div>
    <label for="staSsid">STA SSID</label>
    <input id="staSsid" type="text" autocomplete="off"/>
    <label for="staPass">STA Password</label>
    <input id="staPass" type="password" autocomplete="off"/>
    <button id="wifiSaveBtn" type="button">Save WiFi and Reconnect STA</button>
    <div id="wifiStatus"></div>
  </div>

  <hr>
  <h2>LittleFS Upload</h2>
  <label for="file">Upload <strong>littlefs.bin</strong> to restore the web UI:</label>
  <input id="file" type="file" accept=".bin"/>
  <button id="upbtn" type="button">Upload littlefs.bin</button>
  <progress id="prog" value="0" max="100"></progress>
  <div id="pct">0%</div>
  <div id="status"></div>
  <hr>
  <button id="rebootBtn" class="secondary" type="button">Reboot Device</button>
</div>
<script>
  const wifiStatus=document.getElementById('wifiStatus');
  const staSsid=document.getElementById('staSsid');
  const staPass=document.getElementById('staPass');
  const wifiState={ap_ssid:'BD-Groundstation',ap_password:'configureme',keepAP:true,sta_ssid:'',sta_password:''};
  let ws=null;
  function setWifiStatus(t){wifiStatus.textContent=t;}
  function connectWs(){
    const proto=(location.protocol==='https:')?'wss':'ws';
    ws=new WebSocket(proto+'://'+location.host+'/ws');
    ws.onopen=()=>{setWifiStatus('WS connected');ws.send(JSON.stringify({cmd:'get_wifi'}));};
    ws.onmessage=(ev)=>{
      let d=null;
      try{d=JSON.parse(ev.data);}catch(e){return;}
      if(d && typeof d==='object'){
        if(typeof d.ap_ssid==='string') wifiState.ap_ssid=d.ap_ssid;
        if(typeof d.ap_password==='string') wifiState.ap_password=d.ap_password;
        if(typeof d.keepAP==='boolean') wifiState.keepAP=d.keepAP;
        if(typeof d.sta_ssid==='string'){wifiState.sta_ssid=d.sta_ssid;staSsid.value=d.sta_ssid;}
        if(typeof d.sta_password==='string'){wifiState.sta_password=d.sta_password;staPass.value=d.sta_password;}
        if(typeof d.msg==='string') setWifiStatus(d.msg);
      }
    };
    ws.onclose=()=>{setWifiStatus('WS disconnected - retrying...');setTimeout(connectWs,1500);};
    ws.onerror=()=>{setWifiStatus('WS error');};
  }
  document.getElementById('wifiSaveBtn').addEventListener('click',()=>{
    if(!ws || ws.readyState!==WebSocket.OPEN){setWifiStatus('WS not connected yet');return;}
    const ssid=staSsid.value||'';
    const pass=staPass.value||'';
    wifiState.sta_ssid=ssid;
    wifiState.sta_password=pass;
    ws.send(JSON.stringify({cmd:'save_wifi',sta_ssid:ssid,sta_password:pass,ap_ssid:wifiState.ap_ssid,ap_password:wifiState.ap_password,keepAP:wifiState.keepAP}));
    setWifiStatus('Saving WiFi...');
  });
  connectWs();

  fetch('/partition_status').then(r=>r.json()).then(d=>{
    const dot=document.getElementById('ptDot');
    const txt=document.getElementById('ptText');
    if(d.correct){
      dot.className='dot ok';
      txt.textContent='Partition table: OK (LittleFS @'+d.fs_addr+', '+d.fs_size+')';
    } else {
      dot.className='dot bad';
      txt.textContent='Partition table: MISMATCH (FS @'+(d.fs_addr||'?')+', expected @'+d.expected_addr+')';
    }
  }).catch(()=>{document.getElementById('ptText').textContent='Partition status unavailable';});

  const fileEl=document.getElementById('file');
  const statusEl=document.getElementById('status');
  const prog=document.getElementById('prog');
  const pct=document.getElementById('pct');
  document.getElementById('upbtn').addEventListener('click',()=>{
    const file=fileEl.files&&fileEl.files[0];
    if(!file){statusEl.textContent='Please select littlefs.bin';return;}
    if(file.name.toLowerCase()!=='littlefs.bin'){statusEl.textContent='Invalid filename - select littlefs.bin';return;}
    statusEl.textContent='';
    prog.style.display='block';prog.value=0;
    pct.style.display='block';pct.textContent='0%';
    const fd=new FormData();fd.append('update',file,file.name);
    const xhr=new XMLHttpRequest();
    xhr.open('POST','/update');
    xhr.upload.onprogress=e=>{
      if(e.lengthComputable){
        const p=Math.round(e.loaded/e.total*100);
        prog.value=p;pct.textContent=p+'%';
      }
    };
    xhr.onload=()=>{prog.value=100;pct.textContent='100%';statusEl.textContent=xhr.responseText;};
    xhr.onerror=()=>{statusEl.textContent='Upload failed (connection error)';};
    xhr.send(fd);
  });

  document.getElementById('rebootBtn').addEventListener('click',async()=>{
    statusEl.textContent='Rebooting...';
    try{await fetch('/reboot',{method:'POST'});}catch(e){}
  });
</script>
</body>
</html>
)rawliteral";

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

struct Settings {
  char wifi_ssid[64];
  char wifi_password[64];
  char ap_ssid[64];
  char ap_password[64];
  bool sendAPRS;
  int aprsPort;
  char aprsServer[64];
  int elevation;
  float longitude;
  float latitude;
  char deviceName[12];
  bool keepAP;
  bool sendBreezedude;

  Settings() : sendAPRS(Config::SEND_APRS),
               aprsPort(Config::APRS_PORT),
               elevation(Config::GS_ELEVATION_M),
               longitude(Config::GS_LONGITUDE),
               latitude(Config::GS_LATITUDE),
               keepAP(Config::KEEP_AP),
               sendBreezedude(Config::SEND_BREEZEDUDE) {
    memset(wifi_ssid, 0, sizeof(wifi_ssid));
    memset(wifi_password, 0, sizeof(wifi_password));
    memset(ap_ssid, 0, sizeof(ap_ssid));
    memset(ap_password, 0, sizeof(ap_password));
    memset(aprsServer, 0, sizeof(aprsServer));
    memset(deviceName, 0, sizeof(deviceName));
    strncpy(wifi_ssid, Config::WIFI_SSID, sizeof(wifi_ssid) - 1);
    strncpy(wifi_password, Config::WIFI_PASSWORD, sizeof(wifi_password) - 1);
    strncpy(ap_ssid, Config::AP_SSID, sizeof(ap_ssid) - 1);
    strncpy(ap_password, Config::AP_PASSWORD, sizeof(ap_password) - 1);
    strncpy(aprsServer, Config::APRS_SERVER, sizeof(aprsServer) - 1);
    strncpy(deviceName, Config::DEVICE_NAME, sizeof(deviceName) - 1);
  }
};

enum TrackState : uint8_t {
  state_Other = 0,
  state_Walking = 1,
  state_Vehicle = 2,
  state_Bike = 3,
  state_Boot = 4,
  state_NeedRide = 8,
  state_LandedWell = 9,
  state_NeedTechnicalSupport = 12,
  state_NeedMedicalHelp = 13,
  state_DistressCall = 14,
  state_DistressCallAutomatically = 15,
  state_Flying = 16
};

constexpr size_t TRACK_STATE_COUNT = 17;
const char* const TRACK_STATE_NAMES[TRACK_STATE_COUNT] = {
  "Other", "Walking", "Vehicle", "Bike", "Boot", "5", "6", "7",
  "Need a ride", "Landed well", "10", "11", "Need technical support",
  "Need medical help", "Distress call", "Distress call automatically", "Flying"
};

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
  uint8_t trackState = state_Flying;
  float speedKmh = 0.0f;
  float climbMs = 0.0f;
  float headingDeg = 0.0f;
  bool onlineTracking = false;
  float rssi = NAN;
  float snr = NAN;
  time_t timestamp = 0;
  uint32_t lastUpdateMs = 0;
  uint32_t lastForwardMs = 0;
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
  float latitude = 0.0f;
  float longitude = 0.0f;
  bool temperatureValid = false;
  int16_t temperatureTenthsC = 0;
  uint16_t windDirectionDeg = 0;
  uint16_t windSpeedKmh = 0;
  uint16_t gustKmh = 0;
  bool humidityValid = false;
  float humidity = 0.0f;
  bool baroValid = false;
  float baroHpa = 0.0f;
  bool chargeValid = false;
  float chargePct = 0.0f;
  float rssi = NAN;
  float snr = NAN;
  time_t timestamp = 0;
  uint32_t lastUpdateMs = 0;
  uint32_t lastForwardMs = 0;
};

struct HwInfoStatus {
  bool used = false;
  uint8_t vendor = 0;
  uint16_t address = 0;
  uint8_t subHeader = 0;
  bool pingPongRequest = false;
  bool hasSubtypeBuildDate = false;
  bool hasIcaoAddress = false;
  bool hasUptime = false;
  bool hasRxRssi = false;
  bool hasExtendedHeader = false;
  uint8_t deviceType = 0;
  bool isDevelopmentBuild = false;
  uint16_t buildYear = 0;
  uint8_t buildMonth = 0;
  uint8_t buildDay = 0;
  uint32_t icaoAddress = 0;
  uint16_t uptimeMinutes = 0;
  int8_t rxRssiDbm = 0;
  uint8_t rxRssiSourceVendor = 0;
  uint16_t rxRssiSourceAddress = 0;
  uint8_t extHeader = 0;
  uint8_t rawLen = 0;
  uint8_t rawAfterBuildDate[20] = {};
  float rssi = NAN;
  float snr = NAN;
  time_t timestamp = 0;
  uint32_t lastUpdateMs = 0;
  uint32_t lastForwardMs = 0;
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
constexpr uint8_t FANET_TYPE_GROUND_TRACKING = 0x07;
constexpr uint8_t FANET_TYPE_HW_INFO = 0x0A;
// BreezedudeGS / FANET aircraft type mapping for type 0x01 flying tracking.
constexpr uint8_t FANET_AIRCRAFT_OTHER = 0x00;
constexpr uint8_t FANET_AIRCRAFT_PARAGLIDER = 0x01;
constexpr uint8_t FANET_AIRCRAFT_HANGGLIDER = 0x02;
constexpr uint8_t FANET_AIRCRAFT_BALLOON = 0x03;
constexpr uint8_t FANET_AIRCRAFT_GLIDER = 0x04;
constexpr uint8_t FANET_AIRCRAFT_POWERED_AIRCRAFT = 0x05;
constexpr uint8_t FANET_AIRCRAFT_HELICOPTER = 0x06;
constexpr uint8_t FANET_AIRCRAFT_UAV = 0x07;
constexpr size_t FANET_NAME_MAX_LEN = 64;
constexpr size_t NAME_CACHE_SIZE = 12;
constexpr size_t PILOT_CACHE_SIZE = 12;
constexpr size_t WEATHER_CACHE_SIZE = 8;
constexpr size_t HWINFO_CACHE_SIZE = 8;
constexpr size_t KNOWN_PILOT_CACHE_SIZE = 32;
constexpr uint8_t OLED_TEXT_ROWS = OLED_HEIGHT / 8;
constexpr float PILOT_SORT_HYSTERESIS_KM = 0.05f;
constexpr uint32_t TRACKING_APRS_DEDUP_MS = 800UL;
constexpr uint32_t NAME_APRS_DEDUP_MS = 3000UL;
constexpr uint32_t HWINFO_FORWARD_DEDUP_MS = 3000UL;

struct DisplayState {
  NameCacheEntry nameCache[NAME_CACHE_SIZE];
  PilotStatus pilots[PILOT_CACHE_SIZE];
  KnownPilotEntry knownPilots[KNOWN_PILOT_CACHE_SIZE];
  WeatherStatus weatherStations[WEATHER_CACHE_SIZE];
  HwInfoStatus hwInfo[HWINFO_CACHE_SIZE];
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
Settings settings;
Preferences preferences;
DNSServer dnsServer;
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
bool forceReconnectSTA = true;
bool restartAP = false;
bool webServerStarted = false;
bool dnsServerActive = false;
bool ntpConfigured = false;
bool littlefsMounted = false;
bool littlefsHasDashboard = false;
bool littlefsEmpty = true;
volatile bool otaUploadInProgress = false;
volatile bool otaUploadRejected = false;
String otaUploadResultMessage = "";
size_t otaUploadPartitionSize = 0;
size_t otaUploadBytesWritten = 0;
String internetStatusCache = "not avaliable";
uint32_t internetStatusLastCheckMs = 0;
uint32_t internetLastOkMs = 0;
bool internetEverConnected = false;
constexpr uint32_t INTERNET_WATCHDOG_MS = 5UL * 60UL * 1000UL;
constexpr size_t FORWARD_QUEUE_CAPACITY = 12;
constexpr uint32_t FORWARD_SEND_MIN_INTERVAL_MS = 20UL;
String breezedudeUrl = Config::BREEZEDUDE_URL;
String breezedudeHwInfoUrl = Config::BREEZEDUDE_HWINFO_URL;

struct ForwardQueueItem {
  String url;
  String payload;
};

ForwardQueueItem forwardQueue[FORWARD_QUEUE_CAPACITY];
size_t forwardQueueHead = 0;
size_t forwardQueueCount = 0;
uint32_t lastForwardSendMs = 0;

class Aprs {
 public:
  enum aircraft_t : uint8_t {
    UNKNOWN = 0,
    GLIDER_MOTOR_GLIDER = 1,
    TOW_PLANE = 2,
    HELICOPTER_ROTORCRAFT = 3,
    SKYDIVER = 4,
    DROP_PLANE_SKYDIVER = 5,
    HANG_GLIDER = 6,
    PARA_GLIDER = 7,
    AIRCRAFT_RECIPROCATING_ENGINE = 8,
    AIRCRAFT_JET_TURBO_ENGINE = 9,
    UFO = 10,
    BALLOON = 11,
    AIRSHIP = 12,
    UAV = 13,
    GROUND_SUPPORT = 14,
    STATIC_OBJECT = 15
  };

  bool begin(const String& user, const String& version);
  void end();
  void run(bool networkOk);
  void setAirMode(bool airMode);
  void setGPS(float lat, float lon, float alt, float speed, float heading);
  void setAprsServer(const String& server, uint32_t port);
  void sendTrackingData(PilotStatus& pilot);
  void sendGroundTrackingData(PilotStatus& pilot);
  void sendNameData(const String& devId, const String& name, float snr);
  bool sendWeatherData(const WeatherStatus& weather);
  bool sendSystemStatus(const String& note = "");
  bool connected() const { return aprsConnected; }

 private:
  void connectToServer(uint32_t now);
  void checkClientConnected(uint32_t now);
  void readClient();
  void checkLine(const String& line);
  void sendLoginMsg();
  void sendStatus(uint32_t now);
  void sendReceiverBeacon(const String& timeStr);
  void sendReceiverStatus(const String& timeStr, const String& note);
  String buildReceiverStatusBody(const String& note);
  static String calcPass(const String& user);
  static String timeStringFromTimestamp(time_t timestamp);
  static String currentTimeString();
  static uint8_t getSenderDetails(bool onlineTracking, aircraft_t aircraftType);
  static uint8_t getFANETAircraftType(uint8_t aircraftType);
  static String fanetOriginPrefix();

  WiFiClient client;
  String user;
  String version;
  String serverName;
  char aprsServer[90] = "";
  const char* aprsTag = "OGNFNT";
  uint32_t aprsPort = 0;
  bool aprsConnected = false;
  float lat = NAN;
  float lon = NAN;
  float alt = NAN;
  float speed = NAN;
  float heading = NAN;
  uint32_t statusAtMs = 0;
  uint32_t receiverBeaconAtMs = 0;
  bool gpsReady = false;
  bool airMode = false;
  uint8_t initState = 0;
};

Aprs aprs;

bool gpsOk();
bool gpsTimeOk();
String lookupDeviceName(uint8_t vendor, uint16_t address);
String fanetDeviceId(uint8_t vendor, uint16_t address);
bool wifiStaConfigured();
bool settingsReadyForForwarding();
time_t nowUnix();
int findHwInfoEntry(uint8_t vendor, uint16_t address);
int ensureHwInfoEntry(uint8_t vendor, uint16_t address);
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
void saveSettings();
void loadSettings();
void updateAprsSettings();
void initLittleFs();
bool jsonVariantToFloat(JsonVariantConst value, float& out);
bool jsonVariantToInt(JsonVariantConst value, int& out);
void ensureWebServerStarted();
const esp_partition_t* getLittleFsPartition();
bool hasLittleFsDashboard();
void updateInternetConnectionStatus();
void processForwardQueueTick();
bool enqueueForwardPayload(const String& url, const String& payload);
void broadcastStatus();
void broadcastTrackingUpdate(const PilotStatus& pilot);
void broadcastWeatherUpdate(const WeatherStatus& weather);
void broadcastHwInfoUpdate(const HwInfoStatus& hwInfo);
void broadcastSnapshot(AsyncWebSocketClient* client = nullptr, uint32_t maxAgeSeconds = 0);
String packTrackingJson(const PilotStatus& pilot);
String packWeatherJson(const WeatherStatus& weather);
String packHwInfoJson(const HwInfoStatus& hwInfo);
String packStatusJson();
String packSnapshotJson();
void handleWebSocketEvent(AsyncWebSocket *server,
                          AsyncWebSocketClient *client,
                          AwsEventType type,
                          void *arg,
                          uint8_t *data,
                          size_t len);
bool decodeGroundTrackingPacket(const uint8_t* data, size_t len, PilotStatus& pilot);
bool decodeHwInfoPacket(const uint8_t* data, size_t len, HwInfoStatus& hwInfo);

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



time_t nowUnix() {
  const time_t now = time(nullptr);
  return now > 100000 ? now : 0;
}

bool wifiStaConfigured() {
  return settings.wifi_ssid[0] != '\0' &&
         strcmp(settings.wifi_ssid, DEFAULT_STA_SSID) != 0;
}

bool settingsReadyForForwarding() {
  return settings.deviceName[0] != '\0' &&
         strcmp(settings.deviceName, Config::DEVICE_NAME) != 0 &&
         fabsf(settings.latitude - Config::GS_LATITUDE) > 0.00001f &&
         fabsf(settings.longitude - Config::GS_LONGITUDE) > 0.00001f;
}

String fanetDeviceId(uint8_t vendor, uint16_t address) {
  char devId[10];
  snprintf(devId, sizeof(devId), "%02X%04X", vendor, address);
  return String(devId);
}

static const char* fanetTypeToText(uint8_t type) {
  switch (type) {
    case FANET_TYPE_TRACKING:
      return "tracking";
    case FANET_TYPE_NAME:
      return "name";
    case FANET_TYPE_WEATHER:
      return "weather";
    case FANET_TYPE_GROUND_TRACKING:
      return "ground-tracking";
    case FANET_TYPE_HW_INFO:
      return "hw-info";
    default:
      return "other";
  }
}

bool Aprs::begin(const String& userValue, const String& versionValue) {
  user = userValue;
  version = versionValue;
  aprsConnected = false;
  gpsReady = false;
  statusAtMs = 0;
  receiverBeaconAtMs = 0;
  initState = 0;
  return true;
}

void Aprs::end() {
  client.stop();
  aprsConnected = false;
  initState = 0;
}

void Aprs::setAirMode(bool airModeValue) {
  airMode = airModeValue;
}

void Aprs::setGPS(float latValue, float lonValue, float altValue, float speedValue, float headingValue) {
  lat = latValue;
  lon = lonValue;
  alt = altValue;
  speed = speedValue;
  heading = headingValue;
  gpsReady = isfinite(lat) && isfinite(lon);
}

void Aprs::setAprsServer(const String& server, uint32_t port) {
  strncpy(aprsServer, server.c_str(), sizeof(aprsServer) - 1);
  aprsServer[sizeof(aprsServer) - 1] = '\0';
  aprsPort = port;
}

String Aprs::calcPass(const String& userValue) {
  String normalized = userValue.substring(0, 10);
  normalized.toUpperCase();
  uint16_t hash = 0x73e2;
  for (size_t i = 0; i < normalized.length(); i += 2) {
    hash ^= (uint16_t)(uint8_t)normalized[i] << 8;
    if (i + 1 < normalized.length()) {
      hash ^= (uint8_t)normalized[i + 1];
    }
  }
  hash &= 0x7fff;
  return String(hash);
}

String Aprs::timeStringFromTimestamp(time_t timestamp) {
  if (timestamp == 0) {
    return String();
  }
  struct tm info = {};
  gmtime_r(&timestamp, &info);
  char out[7];
  snprintf(out, sizeof(out), "%02d%02d%02d", info.tm_hour, info.tm_min, info.tm_sec);
  return String(out);
}

String Aprs::currentTimeString() {
  return timeStringFromTimestamp(nowUnix());
}

uint8_t Aprs::getSenderDetails(bool onlineTracking, aircraft_t aircraftType) {
  return 0x60u | ((onlineTracking ? 1u : 0u) << 4) | (aircraftType & 0x0Fu);
}

uint8_t Aprs::getFANETAircraftType(uint8_t aircraftType) {
  switch (aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER:
      return 1;
    case FANET_AIRCRAFT_HANGGLIDER:
      return 2;
    case FANET_AIRCRAFT_BALLOON:
      return 3;
    case FANET_AIRCRAFT_GLIDER:
      return 4;
    case FANET_AIRCRAFT_POWERED_AIRCRAFT:
      return 5;
    case FANET_AIRCRAFT_HELICOPTER:
      return 6;
    case FANET_AIRCRAFT_UAV:
      return 7;
    default:
      return 0;
  }
}

String Aprs::fanetOriginPrefix() {
  return String("FNT");
}

void Aprs::sendLoginMsg() {
  String login = "user " + user + " pass " + calcPass(user) + " vers " + version + "\r\n";
  client.print(login);
  client.flush();
}

void Aprs::connectToServer(uint32_t now) {
  static uint32_t lastRetryMs = 0;
  aprsConnected = false;
  initState = 0;
  if (aprsPort == 0 || aprsServer[0] == '\0') {
    return;
  }
  if (lastRetryMs != 0 && (uint32_t)(now - lastRetryMs) < 5000UL) {
    return;
  }
  lastRetryMs = now;
  client.stop();
  if (client.connect(aprsServer, aprsPort)) {
    sendLoginMsg();
    aprsConnected = true;
    Serial.println(F("[APRS] Connected to APRS server"));
  } else {
    Serial.println(F("[APRS] connect failed"));
  }
}

void Aprs::checkLine(const String& line) {
  if (initState != 0) {
    return;
  }
  const int serverPos = line.indexOf("server ");
  const int lineEnd = line.indexOf("\r\n", serverPos);
  if (serverPos >= 0) {
    serverName = line.substring(serverPos + 7, lineEnd >= 0 ? lineEnd : line.length());
    receiverBeaconAtMs = millis() - APRSSTATUSINTERVALL;
    statusAtMs = 0;
    initState = 1;
  }
}

void Aprs::readClient() {
  String line;
  while (client.available()) {
    const char c = (char)client.read();
    line += c;
    if (c == '\n') {
      checkLine(line);
      line = "";
    }
  }
}

String Aprs::buildReceiverStatusBody(const String& note) {
  String body = "BDGS:" + version + " UP:" + String(millis() / 60000UL) + "min";
  if (note.length() > 0) {
    body += " ";
    body += note;
  }
  return body;
}

void Aprs::sendReceiverBeacon(const String& timeStr) {
  if (!gpsReady) {
    return;
  }
  const float absLat = fabsf(lat);
  const float absLon = fabsf(lon);
  const int latDeg = (int)absLat;
  const int latMin = (int)lroundf((absLat - latDeg) * 60.0f * 1000.0f);
  const int lonDeg = (int)absLon;
  const int lonMin = (int)lroundf((absLon - lonDeg) * 60.0f * 1000.0f);
  char buff[220];
  if (airMode) {
    snprintf(buff, sizeof(buff),
             "%s>%s,TCPIP*,qAC,%s:/%sh%02d%02d.%02d%cI%03d%02d.%02d%c&%03d/%03d/A=%06d !W%01d%01d!\r\n",
             user.c_str(), aprsTag, serverName.c_str(), timeStr.c_str(),
             latDeg, latMin / 1000, (latMin / 10) % 100, lat < 0 ? 'S' : 'N',
             lonDeg, lonMin / 1000, (lonMin / 10) % 100, lon < 0 ? 'W' : 'E',
             (int)heading, (int)(speed * 0.53996f), (int)(alt * 3.28084f), latMin % 10, latMin % 10);
  } else {
    snprintf(buff, sizeof(buff),
             "%s>%s,TCPIP*,qAC,%s:/%sh%02d%02d.%02d%cI%03d%02d.%02d%c&/A=%06d\r\n",
             user.c_str(), aprsTag, serverName.c_str(), timeStr.c_str(),
             latDeg, latMin / 1000, (latMin / 10) % 100, lat < 0 ? 'S' : 'N',
             lonDeg, lonMin / 1000, (lonMin / 10) % 100, lon < 0 ? 'W' : 'E',
             (int)(alt * 3.28084f));
  }
  client.print(buff);
  client.flush();
  if (initState < 2) {
    initState = 2;
  }
}

void Aprs::sendReceiverStatus(const String& timeStr, const String& note) {
  const String msg = user + ">" + aprsTag + ",TCPIP*,qAC," + serverName + ":>" + timeStr + "h " + buildReceiverStatusBody(note) + "\r\n";
  client.print(msg);
  client.flush();
  if (initState < 3) {
    initState = 3;
  }
}

bool Aprs::sendSystemStatus(const String& note) {
  if (!aprsConnected || !gpsReady) {
    return false;
  }
  String timeStr = currentTimeString();
  if (timeStr.isEmpty()) {
    return false;
  }
  if (initState < 2) {
    sendReceiverBeacon(timeStr);
  }
  sendReceiverStatus(timeStr, note);
  return true;
}

void Aprs::sendStatus(uint32_t now) {
  if (initState == 0 || !gpsReady) {
    return;
  }
  if (receiverBeaconAtMs == 0 || (uint32_t)(now - receiverBeaconAtMs) >= APRSSTATUSINTERVALL) {
    const String timeStr = currentTimeString();
    if (!timeStr.isEmpty()) {
      receiverBeaconAtMs = now;
      statusAtMs = now;
      sendReceiverBeacon(timeStr);
    }
  }
  if (statusAtMs != 0 && (uint32_t)(now - statusAtMs) >= 5000UL) {
    const String timeStr = currentTimeString();
    if (!timeStr.isEmpty()) {
      sendReceiverStatus(timeStr, "");
    }
    statusAtMs = 0;
  }
}

void Aprs::checkClientConnected(uint32_t now) {
  static uint32_t lastCheckMs = 0;
  if (lastCheckMs != 0 && (uint32_t)(now - lastCheckMs) < 5000UL) {
    return;
  }
  lastCheckMs = now;
  if (!client.connected()) {
    aprsConnected = false;
  }
}

void Aprs::run(bool networkOk) {
  const uint32_t now = millis();
  if (!networkOk) {
    aprsConnected = false;
    return;
  }
  checkClientConnected(now);
  if (aprsConnected) {
    readClient();
    sendStatus(now);
  } else {
    connectToServer(now);
  }
}

void Aprs::sendNameData(const String& devId, const String& name, float snrValue) {
  if (initState < 3) {
    return;
  }
  const String timeStr = currentTimeString();
  if (timeStr.isEmpty()) {
    return;
  }
  char buff[220];
  snprintf(buff, sizeof(buff), "%s%s>%s,qAS,%s:>%sh Name=\"%s\" %0.1fdB\r\n",
           "FNT", devId.c_str(), aprsTag, user.c_str(), timeStr.c_str(), name.c_str(), snrValue);
  client.print(buff);
  client.flush();
}

bool Aprs::sendWeatherData(const WeatherStatus& weather) {
  if (initState < 3) {
    return false;
  }
  const String timeStr = timeStringFromTimestamp(weather.timestamp);
  if (timeStr.isEmpty()) {
    return false;
  }
  const float absLat = fabsf(weather.latitude);
  const float absLon = fabsf(weather.longitude);
  const int latDeg = (int)absLat;
  const int latMin = (int)lroundf((absLat - latDeg) * 60.0f * 1000.0f);
  const int lonDeg = (int)absLon;
  const int lonMin = (int)lroundf((absLon - lonDeg) * 60.0f * 1000.0f);
  int humidity = (int)weather.humidity;
  if (humidity >= 100) {
    humidity = 0;
  } else if (humidity == 0) {
    humidity = 1;
  }
  char buff[220];
  String send;
  snprintf(buff, sizeof(buff),
           "FNT%s>%s,qAS,%s:/%sh%02d%02d.%02d%c/%03d%02d.%02d%c_%03d/%03dg%03d",
           fanetDeviceId(weather.vendor, weather.address).c_str(), aprsTag, user.c_str(), timeStr.c_str(),
           latDeg, latMin / 1000, (latMin / 10) % 100, weather.latitude < 0 ? 'S' : 'N',
           lonDeg, lonMin / 1000, (lonMin / 10) % 100, weather.longitude < 0 ? 'W' : 'E',
           (int)weather.windDirectionDeg, (int)(weather.windSpeedKmh / 1.609f), (int)(weather.gustKmh / 1.609f));
  send += buff;
  if (weather.temperatureValid) {
    snprintf(buff, sizeof(buff), "t%03d", (int)(((weather.temperatureTenthsC / 10.0f) * 9.0f / 5.0f) + 32.0f));
    send += buff;
  }
  if (weather.humidityValid) {
    snprintf(buff, sizeof(buff), "h%02d", humidity);
    send += buff;
  }
  if (weather.baroValid) {
    snprintf(buff, sizeof(buff), "b%05d", (int)lroundf(weather.baroHpa * 10.0f));
    send += buff;
  }
  snprintf(buff, sizeof(buff), " %0.1fdB\r\n", weather.snr);
  send += buff;
  const size_t written = client.print(send);
  client.flush();
  return written > 0;
}

void Aprs::sendTrackingData(PilotStatus& pilot) {
  if (initState < 3) {
    return;
  }
  static const char* APRS_ICONS[16] = {
    "/z", "/'", "/'", "/X", "/g", "\\^", "/g", "/g",
    "\\^", "/^", "/z", "/O", "/O", "/'", "/z", "\\n"
  };
  uint8_t aprsAircraft = UNKNOWN;
  switch (pilot.aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER: aprsAircraft = PARA_GLIDER; break;
    case FANET_AIRCRAFT_HANGGLIDER: aprsAircraft = HANG_GLIDER; break;
    case FANET_AIRCRAFT_BALLOON: aprsAircraft = BALLOON; break;
    case FANET_AIRCRAFT_GLIDER: aprsAircraft = GLIDER_MOTOR_GLIDER; break;
    case FANET_AIRCRAFT_POWERED_AIRCRAFT: aprsAircraft = TOW_PLANE; break;
    case FANET_AIRCRAFT_HELICOPTER: aprsAircraft = HELICOPTER_ROTORCRAFT; break;
    case FANET_AIRCRAFT_UAV: aprsAircraft = UAV; break;
    default: aprsAircraft = STATIC_OBJECT; break;
  }
  const String timeStr = timeStringFromTimestamp(pilot.timestamp);
  if (timeStr.isEmpty()) {
    return;
  }
  const float absLat = fabsf(pilot.latitude);
  const float absLon = fabsf(pilot.longitude);
  const int latDeg = (int)absLat;
  const int latMin = (int)lroundf((absLat - latDeg) * 60.0f * 1000.0f);
  const int lonDeg = (int)absLon;
  const int lonMin = (int)lroundf((absLon - lonDeg) * 60.0f * 1000.0f);
  char buff[255];
  int pos = 0;
  const String devId = fanetDeviceId(pilot.vendor, pilot.address);
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "FNT%s>%s,qAS,%s:/", devId.c_str(), aprsTag, user.c_str());
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "%sh%02d%02d.%02d%c", timeStr.c_str(), latDeg, latMin / 1000, (latMin / 10) % 100, pilot.latitude < 0 ? 'S' : 'N');
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "%c%03d%02d.%02d%c%c", APRS_ICONS[aprsAircraft][0], lonDeg, lonMin / 1000, (lonMin / 10) % 100, pilot.longitude < 0 ? 'W' : 'E', APRS_ICONS[aprsAircraft][1]);
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "%03d/%03d/A=%06d", (int)pilot.headingDeg, (int)(pilot.speedKmh * 0.53996f), (int)(pilot.altitudeM * 3.28084f));
  pos += snprintf(&buff[pos], sizeof(buff) - pos, " !W%01d%01d! ", latMin % 10, latMin % 10);
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "id%02X%s ", getSenderDetails(pilot.onlineTracking, (aircraft_t)aprsAircraft), devId.c_str());
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "%+04.0ffpm ", pilot.climbMs * 196.85f);
  pos += snprintf(&buff[pos], sizeof(buff) - pos, "FNT1%d %0.1fdB\r\n", getFANETAircraftType(pilot.aircraftType), pilot.snr);
  client.print(buff);
  client.flush();
}

void Aprs::sendGroundTrackingData(PilotStatus& pilot) {
  if (initState < 3) {
    return;
  }
  const String timeStr = timeStringFromTimestamp(pilot.timestamp);
  if (timeStr.isEmpty()) {
    return;
  }
  const float absLat = fabsf(pilot.latitude);
  const float absLon = fabsf(pilot.longitude);
  const int latDeg = (int)absLat;
  const int latMin = (int)lroundf((absLat - latDeg) * 60.0f * 1000.0f);
  const int lonDeg = (int)absLon;
  const int lonMin = (int)lroundf((absLon - lonDeg) * 60.0f * 1000.0f);
  const String devId = fanetDeviceId(pilot.vendor, pilot.address);
  char altBuff[20];
  if (pilot.altitudeM > 0) {
    snprintf(altBuff, sizeof(altBuff), "/A=%06d", (int)(pilot.altitudeM * 3.28084f));
  } else {
    altBuff[0] = '\0';
  }
  char buff[255];
  snprintf(buff, sizeof(buff),
           "%s%s>%s,qAS,%s:/%sh%02d%02d.%02d%c\\%03d%02d.%02d%cn%s !W%01d%01d! id%02X%s FNT%X %0.1fdB\r\n",
           fanetOriginPrefix().c_str(), devId.c_str(), aprsTag, user.c_str(), timeStr.c_str(),
           latDeg, latMin / 1000, (latMin / 10) % 100, pilot.latitude < 0 ? 'S' : 'N',
           lonDeg, lonMin / 1000, (lonMin / 10) % 100, pilot.longitude < 0 ? 'W' : 'E',
           altBuff, latMin % 10, latMin % 10,
           getSenderDetails(true, STATIC_OBJECT), devId.c_str(), pilot.trackState & 0x0Fu, pilot.snr);
  client.print(buff);
  client.flush();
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

bool isAssistanceOrDistressState(uint8_t trackState) {
  return trackState == state_NeedRide ||
         trackState == state_LandedWell ||
         trackState == state_NeedTechnicalSupport ||
         trackState == state_NeedMedicalHelp ||
         trackState == state_DistressCall ||
         trackState == state_DistressCallAutomatically;
}

bool isPrimaryDisplayPilot(const PilotStatus& pilot) {
  if (pilot.trackState != state_Flying) {
    return pilot.trackState == state_Walking || isAssistanceOrDistressState(pilot.trackState);
  }
  return pilot.aircraftType == FANET_AIRCRAFT_PARAGLIDER ||
         pilot.aircraftType == FANET_AIRCRAFT_HANGGLIDER;
}

bool shouldDisplayPilot(const PilotStatus& pilot) {
#if ALLOW_NON_FLYING_WHEN_SPACE
  (void)pilot;
  return true;
#else
  return isPrimaryDisplayPilot(pilot);
#endif
}

uint8_t pilotDisplayPriority(const PilotStatus& pilot) {
  if (pilot.trackState != state_Flying) {
    if (isAssistanceOrDistressState(pilot.trackState)) {
      return 0u;
    }
    if (pilot.trackState == state_Walking) {
      return 1u;
    }
    return 3u;
  }

  switch (pilot.aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER:
      return 1u;
    case FANET_AIRCRAFT_HANGGLIDER:
      return 2u;
    default:
      return 4u;
  }
}

const char* pilotPriorityLabel(const PilotStatus& pilot) {
  if (pilot.trackState != state_Flying) {
    return isAssistanceOrDistressState(pilot.trackState) ? "ground-alert" : "ground";
  }
  switch (pilot.aircraftType) {
    case FANET_AIRCRAFT_PARAGLIDER:
      return "pg";
    case FANET_AIRCRAFT_HANGGLIDER:
      return "hg";
    default:
      return "air";
  }
}

const char* aircraftTypeLabel(uint8_t aircraftType) {
  switch (aircraftType) {
    case FANET_AIRCRAFT_OTHER:
      return "OTHER";
    case FANET_AIRCRAFT_PARAGLIDER:
      return "PG";
    case FANET_AIRCRAFT_HANGGLIDER:
      return "HG";
    case FANET_AIRCRAFT_BALLOON:
      return "BAL";
    case FANET_AIRCRAFT_GLIDER:
      return "GLD";
    case FANET_AIRCRAFT_POWERED_AIRCRAFT:
      return "PWR";
    case FANET_AIRCRAFT_HELICOPTER:
      return "HELI";
    case FANET_AIRCRAFT_UAV:
      return "UAV";
    default:
      return "?";
  }
}

const char* groundStateShortLabel(uint8_t trackState) {
  switch (trackState) {
    case state_Walking:
      return "WALK";
    case state_Vehicle:
      return "VEH";
    case state_Bike:
      return "BIKE";
    case state_Boot:
      return "BOOT";
    case state_NeedRide:
      return "RIDE";
    case state_LandedWell:
      return "LAND";
    case state_NeedTechnicalSupport:
      return "TECH";
    case state_NeedMedicalHelp:
      return "MED";
    case state_DistressCall:
      return "SOS";
    case state_DistressCallAutomatically:
      return "AUTO";
    default:
      return "GND";
  }
}

const char* pilotTypeLabel(const PilotStatus& pilot) {
  return pilot.trackState == state_Flying ? aircraftTypeLabel(pilot.aircraftType)
                                          : groundStateShortLabel(pilot.trackState);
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
      displayState.pilots[i].aircraftType = FANET_AIRCRAFT_OTHER;
      displayState.pilots[i].trackState = state_Flying;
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
  displayState.pilots[oldestSlot].aircraftType = FANET_AIRCRAFT_OTHER;
  displayState.pilots[oldestSlot].trackState = state_Flying;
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
  const float lat = (float)decodeSigned24(data + idx) / 93206.0f;
  const float lon = (float)decodeSigned24(data + idx + 3u) / 46603.0f;
  idx += 6u;  // latitude + longitude

  weather = WeatherStatus{};
  weather.vendor = header.vendor;
  weather.address = header.address;
  weather.latitude = lat;
  weather.longitude = lon;
  weather.rssi = lastRssi;
  weather.snr = lastSnr;
  weather.timestamp = nowUnix();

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
  weather.windDirectionDeg = decodeWeatherHeadingDegrees(headingByte);
  weather.windSpeedKmh = decodeWeatherSpeedKmh(speedByte);
  weather.gustKmh = decodeWeatherSpeedKmh(gustByte);
  if (flags & 0x10u) {
    if ((idx + 1u) > len) {
      return false;
    }
    weather.humidityValid = true;
    weather.humidity = data[idx++] * 4.0f / 10.0f;
  }
  if (flags & 0x08u) {
    if ((idx + 2u) > len) {
      return false;
    }
    const uint16_t raw = (uint16_t)data[idx] | ((uint16_t)data[idx + 1] << 8);
    idx += 2u;
    weather.baroValid = true;
    weather.baroHpa = (raw / 10.0f) + 430.0f;
  }
  if (flags & 0x02u) {
    if ((idx + 1u) > len) {
      return false;
    }
    weather.chargeValid = true;
    weather.chargePct = (data[idx++] & 0x0Fu) * 100.0f / 15.0f;
  }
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
  const char* typeLabel = pilotTypeLabel(pilot);

  if (pilot.distanceValid) {
    snprintf(distanceText, distanceLen, "%ukm", distanceKm);
  } else {
    snprintf(distanceText, distanceLen, "--km");
  }
  if (pilot.trackState == state_Flying) {
    snprintf(altitudeText, altitudeLen, "%dm", pilot.altitudeM);
  } else {
    altitudeText[0] = '\0';
  }
  char verboseSuffix[40];
  char compactSuffix[32];
  if (pilot.trackState == state_Flying) {
    snprintf(verboseSuffix, sizeof(verboseSuffix), "%s %s %s", typeLabel, distanceText, altitudeText);
  } else {
    snprintf(verboseSuffix, sizeof(verboseSuffix), "%s %s", typeLabel, distanceText);
  }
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
  if (pilot.trackState == state_Flying) {
    snprintf(altitudeText, altitudeLen, "%d", pilot.altitudeM);
    snprintf(compactSuffix, sizeof(compactSuffix), "%s %s/%s", typeLabel, distanceText, altitudeText);
  } else {
    snprintf(compactSuffix, sizeof(compactSuffix), "%s %s", typeLabel, distanceText);
  }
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
        shouldDisplayPilot(displayState.pilots[i])) {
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
  if (availableWeatherRows > 0) {
    // In the low-traffic layouts we keep the existing multi-row weather block
    // (or the single WX RX: NO fallback row), then hand every remaining OLED
    // text row to the pilot pager so extra pilot entries can fill the screen
    // instead of leaving unused rows behind.
    if (freshWeatherCount == 0) {
      layout.weatherRows = 1;
    } else {
      layout.weatherRows = (uint8_t)min(freshWeatherCount,
                                        (size_t)min((size_t)availableWeatherRows,
                                                    (size_t)WEATHER_DISPLAY_MAX_ROWS));
    }
    reservedRows += layout.weatherRows;
  }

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

int findHwInfoEntry(uint8_t vendor, uint16_t address) {
  for (size_t i = 0; i < HWINFO_CACHE_SIZE; ++i) {
    if (displayState.hwInfo[i].used &&
        displayState.hwInfo[i].vendor == vendor &&
        displayState.hwInfo[i].address == address) {
      return (int)i;
    }
  }
  return -1;
}

int ensureHwInfoEntry(uint8_t vendor, uint16_t address) {
  const int existing = findHwInfoEntry(vendor, address);
  if (existing >= 0) {
    return existing;
  }
  for (size_t i = 0; i < HWINFO_CACHE_SIZE; ++i) {
    if (!displayState.hwInfo[i].used) {
      return (int)i;
    }
  }
  size_t oldestSlot = 0;
  uint32_t oldestUpdateMs = UINT32_MAX;
  for (size_t i = 0; i < HWINFO_CACHE_SIZE; ++i) {
    if (displayState.hwInfo[i].lastUpdateMs <= oldestUpdateMs) {
      oldestUpdateMs = displayState.hwInfo[i].lastUpdateMs;
      oldestSlot = i;
    }
  }
  return (int)oldestSlot;
}

bool decodeGroundTrackingPacket(const uint8_t* data, size_t len, PilotStatus& pilot) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) ||
      fanetPacketType(data, len) != FANET_TYPE_GROUND_TRACKING ||
      len < (sizeof(FanetHeader) + 7u)) {
    return false;
  }
  const uint8_t* payload = data + sizeof(FanetHeader);
  pilot = PilotStatus{};
  pilot.used = true;
  pilot.vendor = header.vendor;
  pilot.address = header.address;
  pilot.name = lookupDeviceName(header.vendor, header.address);
  pilot.latitude = (float)decodeSigned24(payload) / 93206.0f;
  pilot.longitude = (float)decodeSigned24(payload + 3u) / 46603.0f;
  pilot.trackState = (uint8_t)((payload[6] >> 4) & 0x0Fu);
  pilot.onlineTracking = (payload[6] & 0x01u) != 0;
  pilot.aircraftType = FANET_AIRCRAFT_OTHER;
  pilot.altitudeM = 0;
  pilot.speedKmh = 0.0f;
  pilot.climbMs = 0.0f;
  pilot.headingDeg = 0.0f;
  pilot.rssi = lastRssi;
  pilot.snr = lastSnr;
  pilot.timestamp = nowUnix();
  pilot.lastUpdateMs = millis();
  return true;
}

bool decodeHwInfoPacket(const uint8_t* data, size_t len, HwInfoStatus& hwInfo) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) ||
      fanetPacketType(data, len) != FANET_TYPE_HW_INFO ||
      len < (sizeof(FanetHeader) + 1u)) {
    return false;
  }
  hwInfo = HwInfoStatus{};
  hwInfo.used = true;
  hwInfo.vendor = header.vendor;
  hwInfo.address = header.address;
  hwInfo.rssi = lastRssi;
  hwInfo.snr = lastSnr;
  hwInfo.timestamp = nowUnix();
  hwInfo.lastUpdateMs = millis();
  size_t idx = sizeof(FanetHeader);
  hwInfo.subHeader = data[idx++];
  hwInfo.pingPongRequest = (hwInfo.subHeader & 0x80u) != 0;
  hwInfo.hasSubtypeBuildDate = (hwInfo.subHeader & 0x40u) != 0;
  hwInfo.hasIcaoAddress = (hwInfo.subHeader & 0x20u) != 0;
  hwInfo.hasUptime = (hwInfo.subHeader & 0x10u) != 0;
  hwInfo.hasRxRssi = (hwInfo.subHeader & 0x08u) != 0;
  hwInfo.hasExtendedHeader = (hwInfo.subHeader & 0x01u) != 0;
  if (hwInfo.hasSubtypeBuildDate) {
    if (len < idx + 3u) {
      return false;
    }
    hwInfo.deviceType = data[idx++];
    const uint16_t buildRaw = (uint16_t)data[idx] | ((uint16_t)data[idx + 1] << 8);
    idx += 2u;
    hwInfo.isDevelopmentBuild = ((buildRaw >> 15) & 0x01u) != 0;
    hwInfo.buildYear = 2019 + ((buildRaw >> 9) & 0x3Fu);
    hwInfo.buildMonth = (buildRaw >> 5) & 0x0Fu;
    hwInfo.buildDay = buildRaw & 0x1Fu;
  }
  if (hwInfo.hasIcaoAddress) {
    if (len < idx + 3u) {
      return false;
    }
    hwInfo.icaoAddress = (uint32_t)data[idx] |
                         ((uint32_t)data[idx + 1] << 8) |
                         ((uint32_t)data[idx + 2] << 16);
    idx += 3u;
  }
  if (hwInfo.hasUptime) {
    if (len < idx + 2u) {
      return false;
    }
    hwInfo.uptimeMinutes = (uint16_t)data[idx] | ((uint16_t)data[idx + 1] << 8);
    idx += 2u;
  }
  if (hwInfo.hasRxRssi) {
    if (len < idx + 4u) {
      return false;
    }
    hwInfo.rxRssiDbm = (int8_t)data[idx] - 50;
    idx += 1u;
    hwInfo.rxRssiSourceVendor = data[idx++];
    hwInfo.rxRssiSourceAddress = (uint16_t)data[idx] | ((uint16_t)data[idx + 1] << 8);
    idx += 2u;
  }
  if (hwInfo.hasExtendedHeader) {
    if (len < idx + 1u) {
      return false;
    }
    hwInfo.extHeader = data[idx++];
  }
  hwInfo.rawLen = (uint8_t)min((size_t)20, len > idx ? (len - idx) : 0u);
  for (uint8_t i = 0; i < hwInfo.rawLen; ++i) {
    hwInfo.rawAfterBuildDate[i] = data[idx + i];
  }
  return true;
}

String packTrackingJson(const PilotStatus& pilot) {
  JsonDocument doc;
  JsonArray array = doc["tracking"].to<JsonArray>();
  JsonObject t = array.add<JsonObject>();
  t["vid"] = pilot.vendor;
  t["name"] = pilot.name;
  t["fanet_id"] = pilot.address;
  t["rssi"] = pilot.rssi;
  t["snr"] = pilot.snr;
  t["lat"] = pilot.latitude;
  t["lon"] = pilot.longitude;
  t["track"] = pilot.onlineTracking;
  t["tLastMsg"] = (uint32_t)pilot.timestamp;
  t["state"] = (pilot.trackState < TRACK_STATE_COUNT) ? TRACK_STATE_NAMES[pilot.trackState] : "-";
  if (pilot.trackState == state_Flying) {
    t["alt"] = pilot.altitudeM;
    t["acft"] = aircraftTypeLabel(pilot.aircraftType);
    t["spd"] = pilot.speedKmh;
    t["climb"] = pilot.climbMs;
    t["heading"] = pilot.headingDeg;
  } else {
    t["alt"] = "-";
    t["acft"] = "-";
    t["spd"] = "-";
    t["climb"] = "-";
    t["heading"] = "-";
  }
  String out;
  serializeJson(doc, out);
  return out;
}

String packWeatherJson(const WeatherStatus& weather) {
  JsonDocument doc;
  JsonArray array = doc["weather"].to<JsonArray>();
  JsonObject w = array.add<JsonObject>();
  w["vid"] = weather.vendor;
  w["fanet_id"] = weather.address;
  w["name"] = lookupDeviceName(weather.vendor, weather.address);
  w["rssi"] = weather.rssi;
  w["snr"] = weather.snr;
  w["lat"] = weather.latitude;
  w["lon"] = weather.longitude;
  w["tLastMsg"] = (uint32_t)weather.timestamp;
  if (weather.temperatureValid) {
    w["temp"] = weather.temperatureTenthsC / 10.0f;
  }
  w["wHeading"] = weather.windDirectionDeg;
  w["wSpeed"] = weather.windSpeedKmh;
  w["wGust"] = weather.gustKmh;
  if (weather.humidityValid) {
    w["humidity"] = weather.humidity;
  }
  if (weather.baroValid) {
    w["baro"] = weather.baroHpa;
  }
  if (weather.chargeValid) {
    w["charge"] = weather.chargePct;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

String packHwInfoJson(const HwInfoStatus& hwInfo) {
  JsonDocument doc;
  JsonArray array = doc["hwinfo"].to<JsonArray>();
  JsonObject h = array.add<JsonObject>();
  h["vid"] = hwInfo.vendor;
  h["fanet_id"] = hwInfo.address;
  h["name"] = lookupDeviceName(hwInfo.vendor, hwInfo.address);
  h["devId"] = fanetDeviceId(hwInfo.vendor, hwInfo.address);
  h["rssi"] = hwInfo.rssi;
  h["snr"] = hwInfo.snr;
  h["tLastMsg"] = (uint32_t)hwInfo.timestamp;
  h["tNewestHwInfo"] = (uint32_t)hwInfo.timestamp;
  h["subHeader"] = hwInfo.subHeader;
  h["pingPongRequest"] = hwInfo.pingPongRequest;
  h["hasSubtypeBuildDate"] = hwInfo.hasSubtypeBuildDate;
  h["hasIcaoAddress"] = hwInfo.hasIcaoAddress;
  h["hasUptime"] = hwInfo.hasUptime;
  h["hasRxRssi"] = hwInfo.hasRxRssi;
  h["hasExtendedHeader"] = hwInfo.hasExtendedHeader;
  h["deviceType"] = hwInfo.deviceType;
  h["isDevelopmentBuild"] = hwInfo.isDevelopmentBuild;
  h["buildYear"] = hwInfo.buildYear;
  h["buildMonth"] = hwInfo.buildMonth;
  h["buildDay"] = hwInfo.buildDay;
  if (hwInfo.hasIcaoAddress) {
    h["icaoAddress"] = hwInfo.icaoAddress;
  }
  if (hwInfo.hasUptime) {
    h["uptimeMinutes"] = hwInfo.uptimeMinutes;
  }
  if (hwInfo.hasRxRssi) {
    h["rxRssiDbm"] = hwInfo.rxRssiDbm;
    h["rxRssiSourceVendor"] = hwInfo.rxRssiSourceVendor;
    h["rxRssiSourceAddress"] = hwInfo.rxRssiSourceAddress;
  }
  if (hwInfo.hasExtendedHeader) {
    h["extHeader"] = hwInfo.extHeader;
  }
  String rawHex;
  rawHex.reserve(hwInfo.rawLen * 2);
  for (uint8_t i = 0; i < hwInfo.rawLen; ++i) {
    char byteHex[3];
    snprintf(byteHex, sizeof(byteHex), "%02X", hwInfo.rawAfterBuildDate[i]);
    rawHex += byteHex;
  }
  h["rawLen"] = hwInfo.rawLen;
  h["rawHex"] = rawHex;
  JsonArray rawBytes = h["rawBytes"].to<JsonArray>();
  for (uint8_t i = 0; i < hwInfo.rawLen; ++i) {
    rawBytes.add(hwInfo.rawAfterBuildDate[i]);
  }
  String out;
  serializeJson(doc, out);
  return out;
}

String packStatusJson() {
  JsonDocument doc;
  const esp_partition_t* fs = getLittleFsPartition();
  doc["uptime"] = millis() / 1000UL;
  doc["freeHeap"] = ESP.getFreeHeap();
  doc["maxDevices"] = PILOT_CACHE_SIZE;
  doc["maxDevicesLimit"] = PILOT_CACHE_SIZE;
  doc["sta_ip"] = WiFi.localIP().toString();
  doc["sta_rssi"] = WiFi.RSSI();
  doc["sta_status"] = (WiFi.status() == WL_CONNECTED) ? "connected" : "disconnected";
  if (WiFi.getMode() == WIFI_AP_STA) {
    doc["sta_status"] = String(doc["sta_status"].as<const char*>()) + "+ AP";
  }
  doc["aprs_status"] = !settings.sendAPRS ? "disabled" : (aprs.connected() ? "connected" : "disconnected");
  doc["internet_connection"] = internetStatusCache;
  doc["littlefs_mounted"] = littlefsMounted;
  doc["dashboard_found"] = littlefsHasDashboard;
  doc["littlefs_empty"] = littlefsEmpty;
  doc["fs_partition_present"] = fs != nullptr;
  doc["fs_partition_ok"] = (fs != nullptr) &&
                           (fs->address == EXPECTED_FS_OFFSET) &&
                           (fs->size == EXPECTED_FS_SIZE);
  doc["update_available"] = false;
  doc["update_version"] = "";
  doc["fanet_rx"] = rxOk;
  String out;
  serializeJson(doc, out);
  return out;
}

String packSnapshotJson() {
  expireStalePilots(millis());
  JsonDocument doc;
  JsonArray pilots = doc["pilots"].to<JsonArray>();
  JsonArray weather = doc["weather"].to<JsonArray>();
  JsonArray hwinfo = doc["hwinfo"].to<JsonArray>();
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (!displayState.pilots[i].used) {
      continue;
    }
    JsonObject p = pilots.add<JsonObject>();
    p["vid"] = displayState.pilots[i].vendor;
    p["fanet_id"] = displayState.pilots[i].address;
    p["name"] = displayState.pilots[i].name;
    p["state"] = (displayState.pilots[i].trackState < TRACK_STATE_COUNT) ? TRACK_STATE_NAMES[displayState.pilots[i].trackState] : "-";
  }
  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (!displayState.weatherStations[i].valid) {
      continue;
    }
    JsonObject w = weather.add<JsonObject>();
    w["vid"] = displayState.weatherStations[i].vendor;
    w["fanet_id"] = displayState.weatherStations[i].address;
    w["name"] = lookupDeviceName(displayState.weatherStations[i].vendor, displayState.weatherStations[i].address);
  }
  for (size_t i = 0; i < HWINFO_CACHE_SIZE; ++i) {
    if (!displayState.hwInfo[i].used) {
      continue;
    }
    JsonObject h = hwinfo.add<JsonObject>();
    h["vid"] = displayState.hwInfo[i].vendor;
    h["fanet_id"] = displayState.hwInfo[i].address;
    h["deviceType"] = displayState.hwInfo[i].deviceType;
  }
  JsonObject status = doc["status"].to<JsonObject>();
  status["sta_status"] = (WiFi.status() == WL_CONNECTED) ? "connected" : "disconnected";
  status["aprs_status"] = !settings.sendAPRS ? "disabled" : (aprs.connected() ? "connected" : "disconnected");
  status["fanet_rx"] = rxOk;
  String out;
  serializeJson(doc, out);
  return out;
}

bool enqueueForwardPayload(const String& url, const String& payload) {
  if (payload.isEmpty()) {
    return false;
  }
  if (forwardQueueCount >= FORWARD_QUEUE_CAPACITY) {
    forwardQueueHead = (forwardQueueHead + 1u) % FORWARD_QUEUE_CAPACITY;
    forwardQueueCount--;
  }
  const size_t idx = (forwardQueueHead + forwardQueueCount) % FORWARD_QUEUE_CAPACITY;
  forwardQueue[idx].url = url;
  forwardQueue[idx].payload = payload;
  forwardQueueCount++;
  return true;
}

void processForwardQueueTick() {
  if (forwardQueueCount == 0 || WiFi.status() != WL_CONNECTED) {
    return;
  }
  if ((millis() - lastForwardSendMs) < FORWARD_SEND_MIN_INTERVAL_MS) {
    return;
  }
  ForwardQueueItem item = forwardQueue[forwardQueueHead];
  forwardQueueHead = (forwardQueueHead + 1u) % FORWARD_QUEUE_CAPACITY;
  forwardQueueCount--;
  lastForwardSendMs = millis();
  HTTPClient http;
  http.setTimeout(1500);
  WiFiClient client;
  if (http.begin(client, item.url)) {
    http.addHeader("Content-Type", "application/json");
    http.addHeader("ID", settings.deviceName);
    http.POST(item.payload);
    http.end();
  }
}

void broadcastStatus() {
  if (ws.availableForWriteAll()) {
    ws.textAll(packStatusJson());
  }
}

void broadcastTrackingUpdate(const PilotStatus& pilot) {
  if (ws.availableForWriteAll()) {
    ws.textAll(packTrackingJson(pilot));
  }
}

void broadcastWeatherUpdate(const WeatherStatus& weather) {
  if (ws.availableForWriteAll()) {
    ws.textAll(packWeatherJson(weather));
  }
}

void broadcastHwInfoUpdate(const HwInfoStatus& hwInfo) {
  if (ws.availableForWriteAll()) {
    ws.textAll(packHwInfoJson(hwInfo));
  }
}

void broadcastSnapshot(AsyncWebSocketClient* client, uint32_t maxAgeSeconds) {
  expireStalePilots(millis());
  auto sendText = [&](const String& msg) {
    if (client != nullptr) {
      client->text(msg);
    } else if (ws.availableForWriteAll()) {
      ws.textAll(msg);
    }
  };
  sendText(packStatusJson());
  const time_t now = nowUnix();
  for (size_t i = 0; i < WEATHER_CACHE_SIZE; ++i) {
    if (displayState.weatherStations[i].valid &&
        (maxAgeSeconds == 0 || (displayState.weatherStations[i].timestamp != 0 &&
         (uint32_t)(now - displayState.weatherStations[i].timestamp) < maxAgeSeconds))) {
      sendText(packWeatherJson(displayState.weatherStations[i]));
    }
  }
  for (size_t i = 0; i < PILOT_CACHE_SIZE; ++i) {
    if (displayState.pilots[i].used &&
        (maxAgeSeconds == 0 || (displayState.pilots[i].timestamp != 0 &&
         (uint32_t)(now - displayState.pilots[i].timestamp) < maxAgeSeconds))) {
      sendText(packTrackingJson(displayState.pilots[i]));
    }
  }
  for (size_t i = 0; i < HWINFO_CACHE_SIZE; ++i) {
    if (displayState.hwInfo[i].used &&
        (maxAgeSeconds == 0 || (displayState.hwInfo[i].timestamp != 0 &&
         (uint32_t)(now - displayState.hwInfo[i].timestamp) < maxAgeSeconds))) {
      sendText(packHwInfoJson(displayState.hwInfo[i]));
    }
  }
}

void updateInternetConnectionStatus() {
  if (internetStatusLastCheckMs != 0 &&
      (millis() - internetStatusLastCheckMs) <= 15000UL) {
    return;
  }
  internetStatusLastCheckMs = millis();
  if (WiFi.status() != WL_CONNECTED) {
    internetStatusCache = "not avaliable";
    return;
  }
  HTTPClient http;
  WiFiClient client;
  http.setTimeout(1200);
  if (!http.begin(client, "http://fanet.breezedude.de/")) {
    internetStatusCache = "not avaliable";
    return;
  }
  const int code = http.GET();
  http.end();
  if (code > 0) {
    internetStatusCache = "ok";
    internetLastOkMs = millis();
    internetEverConnected = true;
  } else {
    internetStatusCache = "not avaliable";
    if (internetEverConnected &&
        (millis() - internetLastOkMs) > INTERNET_WATCHDOG_MS) {
      ESP.restart();
    }
  }
}

void saveSettings() {
  preferences.begin("lilygo_gs", false);
  preferences.putBytes("Settings", &settings, sizeof(settings));
  preferences.end();
}

void loadSettings() {
  preferences.begin("lilygo_gs", true);
  if (preferences.isKey("Settings")) {
    preferences.getBytes("Settings", &settings, sizeof(settings));
    settings.wifi_ssid[sizeof(settings.wifi_ssid) - 1] = '\0';
    settings.wifi_password[sizeof(settings.wifi_password) - 1] = '\0';
    settings.ap_ssid[sizeof(settings.ap_ssid) - 1] = '\0';
    settings.ap_password[sizeof(settings.ap_password) - 1] = '\0';
    settings.aprsServer[sizeof(settings.aprsServer) - 1] = '\0';
    settings.deviceName[sizeof(settings.deviceName) - 1] = '\0';
  }
  preferences.end();
}

void updateAprsSettings() {
  if (!settings.sendAPRS) {
    aprs.end();
    return;
  }
  aprs.begin(settings.deviceName, FW_VERSION);
  aprs.setAprsServer(settings.aprsServer, settings.aprsPort);
  aprs.setGPS(settings.latitude, settings.longitude, settings.elevation, 0.0f, 0.0f);
}

bool jsonVariantToFloat(JsonVariantConst value, float& out) {
  if (value.is<float>() || value.is<double>() || value.is<int>() || value.is<long>()) {
    out = value.as<float>();
    return true;
  }
  if (value.is<const char*>()) {
    const char* text = value.as<const char*>();
    if (text != nullptr && text[0] != '\0') {
      out = String(text).toFloat();
      return true;
    }
  }
  return false;
}

bool jsonVariantToInt(JsonVariantConst value, int& out) {
  if (value.is<int>() || value.is<long>() || value.is<float>() || value.is<double>()) {
    out = value.as<int>();
    return true;
  }
  if (value.is<const char*>()) {
    const char* text = value.as<const char*>();
    if (text != nullptr && text[0] != '\0') {
      out = atoi(text);
      return true;
    }
  }
  return false;
}

void handleWebSocketEvent(AsyncWebSocket *serverRef,
                          AsyncWebSocketClient *client,
                          AwsEventType type,
                          void *arg,
                          uint8_t *data,
                          size_t len) {
  (void)serverRef;
  (void)arg;
  if (type == WS_EVT_CONNECT) {
    broadcastSnapshot(client, 5UL * 60UL);
    return;
  }
  if (type != WS_EVT_DATA || client == nullptr) {
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, (const char*)data, len)) {
    client->text("{\"error\":\"Invalid JSON\"}");
    return;
  }
  const char* cmd = doc["cmd"] | "";
  if (strcmp(cmd, "get_info") == 0) {
    JsonDocument resp;
    resp["version"] = FW_VERSION;
    resp["compileTime"] = __DATE__ " " __TIME__;
    String out;
    serializeJson(resp, out);
    client->text(out);
  } else if (strcmp(cmd, "get_info_update") == 0) {
    client->text(packStatusJson());
  } else if (strcmp(cmd, "get_fanet") == 0) {
    const uint32_t minutes = doc["min"].is<uint32_t>() ? doc["min"].as<uint32_t>() : 5UL;
    broadcastSnapshot(client, minutes * 60UL);
  } else if (strcmp(cmd, "get_settings") == 0) {
    JsonDocument resp;
    resp["deviceName"] = settings.deviceName;
    resp["lon"] = settings.longitude;
    resp["lat"] = settings.latitude;
    resp["elevation"] = settings.elevation;
    resp["batteryPowered"] = false;
    resp["sleepScheduleEnabled"] = false;
    resp["sleepOffTime"] = "23:00";
    resp["sleepOnTime"] = "06:00";
    resp["sendAPRS"] = settings.sendAPRS;
    resp["aprsServer"] = settings.aprsServer;
    resp["aprsPort"] = settings.aprsPort;
    resp["sendBreezedude"] = settings.sendBreezedude;
    resp["autoUpdate"] = false;
    resp["updateBranch"] = "main";
    resp["enableLoRaRemoteTx"] = false;
    String out;
    serializeJson(resp, out);
    client->text(out);
  } else if (strcmp(cmd, "get_wifi") == 0) {
    JsonDocument resp;
    resp["ap_ssid"] = settings.ap_ssid;
    resp["ap_password"] = settings.ap_password;
    resp["sta_ssid"] = settings.wifi_ssid;
    resp["sta_password"] = settings.wifi_password;
    resp["keepAP"] = settings.keepAP;
    String out;
    serializeJson(resp, out);
    client->text(out);
  } else if (strcmp(cmd, "save_wifi") == 0) {
    strncpy(settings.wifi_ssid, doc["sta_ssid"] | "", sizeof(settings.wifi_ssid) - 1);
    strncpy(settings.wifi_password, doc["sta_password"] | "", sizeof(settings.wifi_password) - 1);
    strncpy(settings.ap_ssid, doc["ap_ssid"] | "", sizeof(settings.ap_ssid) - 1);
    strncpy(settings.ap_password, doc["ap_password"] | "", sizeof(settings.ap_password) - 1);
    settings.keepAP = doc["keepAP"].is<bool>() ? doc["keepAP"].as<bool>() : settings.keepAP;
    settings.wifi_ssid[sizeof(settings.wifi_ssid) - 1] = '\0';
    settings.wifi_password[sizeof(settings.wifi_password) - 1] = '\0';
    settings.ap_ssid[sizeof(settings.ap_ssid) - 1] = '\0';
    settings.ap_password[sizeof(settings.ap_password) - 1] = '\0';
    saveSettings();
    forceReconnectSTA = true;
    restartAP = true;
    client->text("{\"msg\":\"WiFi settings saved\"}");
  } else if (strcmp(cmd, "save_settings") == 0) {
    strncpy(settings.deviceName, doc["deviceName"] | settings.deviceName, sizeof(settings.deviceName) - 1);
    strncpy(settings.aprsServer, doc["aprsServer"] | settings.aprsServer, sizeof(settings.aprsServer) - 1);
    settings.deviceName[sizeof(settings.deviceName) - 1] = '\0';
    settings.aprsServer[sizeof(settings.aprsServer) - 1] = '\0';
    float updatedFloat = 0.0f;
    int updatedInt = 0;
    if (jsonVariantToFloat(doc["lat"], updatedFloat)) {
      settings.latitude = updatedFloat;
    }
    if (jsonVariantToFloat(doc["lon"], updatedFloat)) {
      settings.longitude = updatedFloat;
    }
    if (jsonVariantToInt(doc["elevation"], updatedInt)) {
      settings.elevation = updatedInt;
    }
    settings.sendAPRS = doc["sendAPRS"].is<bool>() ? doc["sendAPRS"].as<bool>() : settings.sendAPRS;
    settings.sendBreezedude = doc["sendBreezedude"].is<bool>() ? doc["sendBreezedude"].as<bool>() : settings.sendBreezedude;
    if (jsonVariantToInt(doc["aprsPort"], updatedInt)) {
      settings.aprsPort = updatedInt;
    }
    saveSettings();
    updateAprsSettings();
    client->text("{\"msg\":\"Settings saved\"}");
  } else if (strcmp(cmd, "reboot") == 0) {
    client->text("{\"msg\":\"Rebooting\"}");
    delay(50);
    ESP.restart();
  } else {
    client->text("{\"error\":\"Unknown command\"}");
  }
}

const esp_partition_t* getLittleFsPartition() {
  return esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA,
      ESP_PARTITION_SUBTYPE_DATA_SPIFFS,
      nullptr);
}

bool hasLittleFsDashboard() {
  return LittleFS.exists("/index.html") || LittleFS.exists("/index.html.gz");
}

bool isLittleFsEmpty() {
  if (!littlefsMounted) {
    return true;
  }
  File root = LittleFS.open("/");
  if (!root || !root.isDirectory()) {
    return true;
  }
  File entry = root.openNextFile();
  const bool empty = !entry;
  if (entry) {
    entry.close();
  }
  root.close();
  return empty;
}

void initLittleFs() {
  littlefsMounted = LittleFS.begin(false);
  if (!littlefsMounted) {
    littlefsHasDashboard = false;
    littlefsEmpty = true;
    Serial.println("[FS] LittleFS mount failed - recovery page enabled");
    return;
  }
  littlefsHasDashboard = hasLittleFsDashboard();
  littlefsEmpty = isLittleFsEmpty();
  if (littlefsHasDashboard) {
    Serial.println("[FS] LittleFS mounted with dashboard assets");
  } else if (littlefsEmpty) {
    Serial.println("[FS] LittleFS mounted but filesystem is empty - recovery page enabled");
  } else {
    Serial.println("[FS] LittleFS mounted but dashboard files missing - recovery page enabled");
  }
}

void sendDashboardOrFallback(AsyncWebServerRequest* request) {
  if (littlefsMounted && LittleFS.exists("/index.html")) {
    request->send(LittleFS, "/index.html", "text/html");
    return;
  }
  if (littlefsMounted && LittleFS.exists("/index.html.gz")) {
    AsyncWebServerResponse* resp = request->beginResponse(LittleFS, "/index.html.gz", "text/html");
    resp->addHeader("Content-Encoding", "gzip");
    request->send(resp);
    return;
  }
  request->send(200, "text/html", FALLBACK_FS_UPDATER_HTML);
}

void sendCompressedDashboardIndexOrFallback(AsyncWebServerRequest* request) {
  if (littlefsMounted && LittleFS.exists("/index.html.gz")) {
    AsyncWebServerResponse* resp = request->beginResponse(LittleFS, "/index.html.gz", "text/html");
    resp->addHeader("Content-Encoding", "gzip");
    request->send(resp);
    return;
  }
  request->send(404, "text/plain", "Not found");
}

void ensureWebServerStarted() {
  if (webServerStarted) {
    return;
  }
  ws.onEvent(handleWebSocketEvent);
  server.addHandler(&ws);
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(200, "application/json", packStatusJson());
  });
  server.on("/api/snapshot", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(200, "application/json", packSnapshotJson());
  });
  server.on("/partition_status", HTTP_GET, [](AsyncWebServerRequest* request) {
    const esp_partition_t* fs = getLittleFsPartition();
    const bool correct = (fs != nullptr) &&
                         (fs->address == EXPECTED_FS_OFFSET) &&
                         (fs->size == EXPECTED_FS_SIZE);
    char json[320];
    if (fs != nullptr) {
      snprintf(json, sizeof(json),
               "{\"correct\":%s,\"fs_addr\":\"0x%06lX\",\"fs_size\":\"0x%06lX\","
               "\"expected_addr\":\"0x%06lX\",\"expected_size\":\"0x%06lX\","
               "\"littlefs_mounted\":%s,\"dashboard_found\":%s,\"littlefs_empty\":%s}",
               correct ? "true" : "false",
               (unsigned long)fs->address, (unsigned long)fs->size,
               (unsigned long)EXPECTED_FS_OFFSET, (unsigned long)EXPECTED_FS_SIZE,
               littlefsMounted ? "true" : "false",
               littlefsHasDashboard ? "true" : "false",
               littlefsEmpty ? "true" : "false");
    } else {
      snprintf(json, sizeof(json),
               "{\"correct\":false,\"fs_addr\":null,\"fs_size\":null,"
               "\"expected_addr\":\"0x%06lX\",\"expected_size\":\"0x%06lX\","
               "\"littlefs_mounted\":%s,\"dashboard_found\":false,\"littlefs_empty\":true}",
               (unsigned long)EXPECTED_FS_OFFSET, (unsigned long)EXPECTED_FS_SIZE,
               littlefsMounted ? "true" : "false");
    }
    request->send(200, "application/json", json);
  });
  server.on("/reboot", HTTP_POST, [](AsyncWebServerRequest* request) {
    request->send(200, "text/plain", "Rebooting...");
    delay(200);
    ESP.restart();
  });
  server.on(
      "/update",
      HTTP_POST,
      [](AsyncWebServerRequest* request) {
        const bool shouldReboot = !Update.hasError() && !otaUploadRejected;
        const String responseText = shouldReboot
                                        ? "Update Success. Rebooting..."
                                        : (otaUploadResultMessage.isEmpty() ? "Update Failed!" : otaUploadResultMessage);
        AsyncWebServerResponse* response = request->beginResponse(
            shouldReboot ? 200 : 400, "text/plain", responseText);
        response->addHeader("Connection", "close");
        request->send(response);
        if (shouldReboot) {
          otaUploadResultMessage = "Update Success. Rebooting...";
          Serial.println("[FS] LittleFS update finished successfully - rebooting");
          delay(300);
          ESP.restart();
        } else {
          Serial.printf("[FS] LittleFS update failed: %s\n", otaUploadResultMessage.c_str());
          otaUploadInProgress = false;
          otaUploadRejected = false;
          otaUploadPartitionSize = 0;
          otaUploadBytesWritten = 0;
          initLittleFs();
        }
      },
      [](AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool final) {
        if (!index) {
          otaUploadInProgress = true;
          otaUploadRejected = false;
          otaUploadResultMessage = "";
          otaUploadPartitionSize = 0;
          otaUploadBytesWritten = 0;
          if (!filename.equalsIgnoreCase("littlefs.bin")) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update rejected: select littlefs.bin";
            Serial.printf("[FS] Rejecting upload filename: %s\n", filename.c_str());
            Update.abort();
            return;
          }
          const esp_partition_t* fs = getLittleFsPartition();
          if (fs == nullptr) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update rejected: no LittleFS partition found";
            Serial.println("[FS] Rejecting LittleFS upload: no filesystem partition found");
            Update.abort();
            return;
          }
          if ((fs->address != EXPECTED_FS_OFFSET) || (fs->size != EXPECTED_FS_SIZE)) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update rejected: incompatible partition layout";
            Serial.printf("[FS] Rejecting LittleFS upload: fs@0x%06lX size=0x%06lX expected@0x%06lX size=0x%06lX\n",
                          (unsigned long)fs->address,
                          (unsigned long)fs->size,
                          (unsigned long)EXPECTED_FS_OFFSET,
                          (unsigned long)EXPECTED_FS_SIZE);
            Update.abort();
            return;
          }
          otaUploadPartitionSize = fs->size;
          if (request->contentLength() == 0) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update rejected: empty upload";
            Serial.println("[FS] Rejecting LittleFS upload: empty request body");
            Update.abort();
            return;
          }
          if (littlefsMounted) {
            LittleFS.end();
            littlefsMounted = false;
            littlefsHasDashboard = false;
            littlefsEmpty = true;
          }
          if (!Update.begin(UPDATE_SIZE_UNKNOWN, UPDATE_TYPE_SPIFFS)) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update init failed";
            Update.printError(Serial);
            otaUploadInProgress = false;
            return;
          }
          Serial.printf("[FS] LittleFS upload started: %s (%u-byte partition)\n",
                        filename.c_str(),
                        (unsigned int)otaUploadPartitionSize);
        }
        if (otaUploadRejected || Update.hasError()) {
          if (final) {
            otaUploadInProgress = false;
          }
          return;
        }
        if ((otaUploadBytesWritten + len) > otaUploadPartitionSize) {
          otaUploadRejected = true;
          otaUploadResultMessage = "Update rejected: image exceeds LittleFS partition size";
          Serial.printf("[FS] Rejecting LittleFS upload: %u bytes exceed %u-byte partition\n",
                        (unsigned int)(otaUploadBytesWritten + len),
                        (unsigned int)otaUploadPartitionSize);
          Update.abort();
          otaUploadInProgress = false;
          return;
        }
        const size_t written = Update.write(data, len);
        if (written != len) {
          otaUploadRejected = true;
          otaUploadResultMessage = "Update write failed";
          Update.printError(Serial);
          Update.abort();
          otaUploadInProgress = false;
          return;
        }
        otaUploadBytesWritten += written;
        if (final) {
          if (otaUploadBytesWritten != otaUploadPartitionSize) {
            otaUploadRejected = true;
            otaUploadResultMessage = String("Update rejected: image size ") +
                                     String(otaUploadBytesWritten) +
                                     " does not match LittleFS partition size " +
                                     String(otaUploadPartitionSize);
            Serial.printf("[FS] Rejecting LittleFS upload: image size %u does not match %u-byte partition\n",
                          (unsigned int)otaUploadBytesWritten,
                          (unsigned int)otaUploadPartitionSize);
            Update.abort();
            otaUploadInProgress = false;
            return;
          }
          if (!Update.end(true)) {
            otaUploadRejected = true;
            otaUploadResultMessage = "Update finalize failed";
            Update.printError(Serial);
          } else {
            otaUploadResultMessage = "Update Success. Rebooting...";
            Serial.printf("[FS] LittleFS image written: %u bytes\n", (unsigned int)otaUploadBytesWritten);
          }
        }
      });
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) { sendDashboardOrFallback(request); });
  server.on("/index.html", HTTP_GET, [](AsyncWebServerRequest* request) { sendDashboardOrFallback(request); });
  server.on("/index.html.gz", HTTP_GET, [](AsyncWebServerRequest* request) { sendCompressedDashboardIndexOrFallback(request); });
  if (littlefsMounted) {
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  }
  server.begin();
  webServerStarted = true;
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
                       currentWeather.latitude != decodedWeather.latitude ||
                       currentWeather.longitude != decodedWeather.longitude ||
                       currentWeather.temperatureValid != decodedWeather.temperatureValid ||
                       currentWeather.temperatureTenthsC != decodedWeather.temperatureTenthsC ||
                       currentWeather.windDirectionDeg != decodedWeather.windDirectionDeg ||
                       currentWeather.windSpeedKmh != decodedWeather.windSpeedKmh ||
                       currentWeather.gustKmh != decodedWeather.gustKmh ||
                       currentWeather.humidityValid != decodedWeather.humidityValid ||
                       currentWeather.baroValid != decodedWeather.baroValid ||
                       currentWeather.chargeValid != decodedWeather.chargeValid;
  decodedWeather.lastUpdateMs = now;
  decodedWeather.lastForwardMs = currentWeather.lastForwardMs;
  displayState.weatherStations[slot] = decodedWeather;

  if (changed &&
      (displayState.lastWeatherDebugMs == 0 ||
       (uint32_t)(now - displayState.lastWeatherDebugMs) >= WX_DEBUG_INTERVAL_MS)) {
    char line[96];
    formatWeatherLineForEntry(decodedWeather, line, sizeof(line));
    Serial.printf("[WX] %s\n", line);
    displayState.lastWeatherDebugMs = now;
  }

  broadcastWeatherUpdate(displayState.weatherStations[slot]);
  if (settings.sendBreezedude &&
      WiFi.status() == WL_CONNECTED &&
      haversineKm(settings.latitude, settings.longitude, decodedWeather.latitude, decodedWeather.longitude) < 300.0f &&
      (now - displayState.weatherStations[slot].lastForwardMs) > 3000UL) {
    displayState.weatherStations[slot].lastForwardMs = now;
    enqueueForwardPayload(breezedudeUrl, packWeatherJson(displayState.weatherStations[slot]));
    if (settings.sendAPRS && aprs.connected()) {
      aprs.sendWeatherData(displayState.weatherStations[slot]);
    }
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
  if (settings.sendAPRS && aprs.connected()) {
    static uint8_t lastVendor[NAME_CACHE_SIZE] = {};
    static uint16_t lastAddress[NAME_CACHE_SIZE] = {};
    static uint32_t lastSentAt[NAME_CACHE_SIZE] = {};
    const uint32_t now = millis();
    int slot = -1;
    for (size_t i = 0; i < NAME_CACHE_SIZE; ++i) {
      if (lastSentAt[i] != 0 &&
          lastVendor[i] == header.vendor &&
          lastAddress[i] == header.address) {
        slot = (int)i;
        break;
      }
      if (slot < 0 && lastSentAt[i] == 0) {
        slot = (int)i;
      }
    }
    if (slot >= 0 &&
        (lastSentAt[slot] == 0 || (now - lastSentAt[slot]) >= NAME_APRS_DEDUP_MS)) {
      lastVendor[slot] = header.vendor;
      lastAddress[slot] = header.address;
      lastSentAt[slot] = now;
      aprs.sendNameData(fanetDeviceId(header.vendor, header.address), cleanName, lastSnr);
    }
  }
}

void handleTrackingPacket(const uint8_t* data, size_t len) {
  FanetHeader header = {};
  if (!parseFanetHeader(data, len, header) || len < (sizeof(FanetHeader) + 11u)) {
    return;
  }

  const uint8_t* payload = data + sizeof(FanetHeader);
  const float lat = (float)decodeSigned24(payload) / 93206.0f;
  const float lon = (float)decodeSigned24(payload + 3u) / 46603.0f;
  const uint16_t altitudeWord = (uint16_t)payload[6] | ((uint16_t)payload[7] << 8);
  const int altitudeM = (int)(altitudeWord & 0x07FFu) * ((altitudeWord & 0x0800u) ? 4 : 1);
  const uint8_t aircraftType = (uint8_t)((altitudeWord >> 12) & 0x07u);
  uint16_t speed = (uint16_t)(payload[8] & 0x7Fu);
  if (payload[8] & 0x80u) {
    speed *= 5u;
  }
  const float speedKmh = speed * 0.5f;
  if (speedKmh > 315.0f) {
    return;
  }
  int8_t climbRaw = (int8_t)(payload[9] & 0x7Fu);
  if (climbRaw & 0x40) {
    climbRaw |= (int8_t)0x80;
  }
  const float climbMs = (payload[9] & 0x80u) ? (climbRaw * 0.5f) : (climbRaw * 0.1f);
  const float headingDeg = payload[10] * (360.0f / 256.0f);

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
  pilot.trackState = state_Flying;
  pilot.speedKmh = speedKmh;
  pilot.climbMs = climbMs;
  pilot.headingDeg = headingDeg;
  pilot.onlineTracking = (altitudeWord & 0x8000u) != 0;
  pilot.rssi = lastRssi;
  pilot.snr = lastSnr;
  pilot.timestamp = nowUnix();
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
                  shouldDisplayPilot(pilot) ? "on" : "off");
  }

  broadcastTrackingUpdate(pilot);
  if (settings.sendAPRS &&
      aprs.connected() &&
      (now - pilot.lastForwardMs) >= TRACKING_APRS_DEDUP_MS) {
    pilot.lastForwardMs = now;
    aprs.sendTrackingData(pilot);
  }
}

void handleGroundTrackingPacket(const uint8_t* data, size_t len) {
  PilotStatus decodedPilot = {};
  if (!decodeGroundTrackingPacket(data, len, decodedPilot)) {
    return;
  }
  const uint32_t now = millis();
  const bool isNewPilotIdentity = rememberKnownPilot(decodedPilot.vendor, decodedPilot.address, now);
  const int slot = ensurePilotEntry(decodedPilot.vendor, decodedPilot.address);
  if (slot < 0) {
    return;
  }
  decodedPilot.name = lookupDeviceName(decodedPilot.vendor, decodedPilot.address);
  decodedPilot.lastUpdateMs = now;
  PilotStatus& pilot = displayState.pilots[slot];
  pilot = decodedPilot;
  recalculatePilotDistance(pilot);
  if (isNewPilotIdentity) {
    startNewPilotPopup(decodedPilot.vendor, decodedPilot.address);
  }
  Serial.printf("[PILOT] V%02X-%04X state=%s priority=%s display=%s\n",
                pilot.vendor,
                pilot.address,
                pilotTypeLabel(pilot),
                pilotPriorityLabel(pilot),
                shouldDisplayPilot(pilot) ? "on" : "off");
  broadcastTrackingUpdate(pilot);
  if (settings.sendAPRS &&
      aprs.connected() &&
      (now - pilot.lastForwardMs) >= TRACKING_APRS_DEDUP_MS) {
    pilot.lastForwardMs = now;
    aprs.sendGroundTrackingData(pilot);
  }
}

void handleHwInfoPacket(const uint8_t* data, size_t len) {
  HwInfoStatus decoded = {};
  if (!decodeHwInfoPacket(data, len, decoded)) {
    return;
  }
  const int slot = ensureHwInfoEntry(decoded.vendor, decoded.address);
  if (slot < 0) {
    return;
  }
  decoded.lastForwardMs = displayState.hwInfo[slot].lastForwardMs;
  displayState.hwInfo[slot] = decoded;
  broadcastHwInfoUpdate(displayState.hwInfo[slot]);
  Serial.printf("[HWINFO] V%02X-%04X type=%u build=%u-%02u-%02u raw=%u\n",
                decoded.vendor,
                decoded.address,
                decoded.deviceType,
                decoded.buildYear,
                decoded.buildMonth,
                decoded.buildDay,
                decoded.rawLen);
  if (settings.sendBreezedude &&
      WiFi.status() == WL_CONNECTED &&
      (millis() - displayState.hwInfo[slot].lastForwardMs) > HWINFO_FORWARD_DEDUP_MS) {
    displayState.hwInfo[slot].lastForwardMs = millis();
    enqueueForwardPayload(breezedudeHwInfoUrl, packHwInfoJson(displayState.hwInfo[slot]));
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
    case FANET_TYPE_GROUND_TRACKING:
      handleGroundTrackingPacket(data, len);
      break;
    case FANET_TYPE_HW_INFO:
      handleHwInfoPacket(data, len);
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
  doc["packet_type"] = fanetTypeToText(fanetPacketType(data, len));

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
  WiFi.mode(WIFI_AP_STA);
  wifiConnected = false;
  wifiApStarted = false;
  wifiLastAttempt = 0;
  lastWiFiCheckMs = 0;
  wifiConnectErrorCount = 0;
  forceReconnectSTA = true;
}

void runWiFi() {
  const uint32_t now = millis();
  if (otaUploadInProgress) {
    return;
  }
  if ((now - lastWiFiCheckMs) < WIFI_CHECK_INTERVAL_MS) {
    return;
  }
  lastWiFiCheckMs = now;

  if (restartAP) {
    WiFi.mode(WIFI_STA);
    wifiApStarted = false;
    dnsServerActive = false;
    restartAP = false;
  }

  const bool staConfigured = wifiStaConfigured();
  const wl_status_t staStatus = WiFi.status();
  const bool staConnected = staStatus == WL_CONNECTED;
  const bool keepAp = settings.keepAP || !staConfigured || !staConnected;
  const wifi_mode_t targetMode = keepAp ? WIFI_MODE_APSTA : WIFI_MODE_STA;

  if (WiFi.getMode() != targetMode) {
    Serial.printf("[WiFi] Switching mode to %s\n", keepAp ? "AP+STA" : "STA");
    WiFi.mode(targetMode);
    if (!keepAp) {
      wifiApStarted = false;
    }
  }

  if (keepAp && !wifiApStarted) {
    if (WiFi.softAP(settings.ap_ssid, settings.ap_password)) {
      wifiApStarted = true;
      Serial.printf("[WiFi] AP started: %s (IP: %s)\n",
                    settings.ap_ssid, WiFi.softAPIP().toString().c_str());
      dnsServer.start(53, "*", WiFi.softAPIP());
      dnsServerActive = true;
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
    if (forceReconnectSTA || wifiLastAttempt == 0 || (now - wifiLastAttempt) >= retryInterval) {
      wifiLastAttempt = now;
      if (wifiConnectErrorCount < 3) {
        wifiConnectErrorCount++;
      }
      forceReconnectSTA = false;
      Serial.printf("[WiFi] Connecting to %s ...\n", settings.wifi_ssid);
      WiFi.begin(settings.wifi_ssid, settings.wifi_password);
    }
    wifiConnected = false;
    return;
  }

  if (!wifiConnected) {
    wifiConnected = true;
    wifiConnectErrorCount = 0;
    Serial.printf("[WiFi] Connected. IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.println("GS_IP:" + WiFi.localIP().toString());
    if (!ntpConfigured) {
      configTime(0, 0, Config::NTP_SERVER);
      ntpConfigured = true;
    }
  }
  updateInternetConnectionStatus();
  broadcastStatus();
  processForwardQueueTick();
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
  loadSettings();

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
  WiFi.setHostname(settings.deviceName);
  initWiFi();
  initLittleFs();
  ensureWebServerStarted();
  updateAprsSettings();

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
  expireStalePilots(millis());
  if (dnsServerActive) {
    dnsServer.processNextRequest();
  }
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

  if (settings.sendAPRS) {
    aprs.run(wifiConnected);
  }
  updateDisplay();
}
