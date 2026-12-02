#include "display_gs.h"

#include <GxEPD2_BW.h>
#include <Preferences.h>
#include <SPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include "board_config.h"
#include "display_model.h"
#include "display_render.h"
#include "types.h"

extern Settings settings;
extern bool isRequiredSetupComplete();
extern volatile bool otaUploadInProgress;

static_assert(MAX_DEVICES <= flat::MAX_TARGETS && MAX_DEVICES <= flat::MAX_WEATHER,
              "Increase display snapshot capacities when increasing MAX_DEVICES.");

// The radio owns FSPI. The panel uses HSPI and never touches the radio bus.
static SPIClass panelSPI(HSPI);
static GxEPD2_BW<GxEPD2_750_T7, 48> panel(
    GxEPD2_750_T7(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
static flat::DisplayConfig panelConfig;
static SemaphoreHandle_t panelConfigMutex = nullptr;
static QueueHandle_t panelQueue = nullptr;
static TaskHandle_t panelTaskHandle = nullptr;
static portMUX_TYPE panelStatusMux = portMUX_INITIALIZER_UNLOCKED;
enum class PanelState { Starting, Off, Updating, Ready, Error };
static PanelState panelState = PanelState::Starting;
static bool panelBusyTimedOut = false;
static uint32_t panelBusyStarted = 0;
static uint32_t panelConfigRevision = 1;
static uint32_t publishedRevision = 0;

static void setPanelState(PanelState state) {
  portENTER_CRITICAL(&panelStatusMux);
  panelState = state;
  portEXIT_CRITICAL(&panelStatusMux);
}

static void panelBusyYield(const void*) {
  if (millis() - panelBusyStarted > 12000) panelBusyTimedOut = true;
  vTaskDelay(pdMS_TO_TICKS(2));
}

static void runPanel(void*) {
  static flat::Snapshot frame;
  bool initialized = false, faulted = false, wasEnabled = false;
  unsigned int refreshCount = 0;
  float range = 0;
  panelSPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
  panel.epd2.selectSPI(panelSPI, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  panel.epd2.setBusyCallback(panelBusyYield);
  for (;;) {
    if (xQueueReceive(panelQueue, &frame, portMAX_DELAY) != pdTRUE) continue;
    if (!frame.config.enabled) {
      if (initialized && !faulted) panel.hibernate();
      initialized = false;
      faulted = false;
      wasEnabled = false;
      setPanelState(PanelState::Off);
      continue;
    }
    if (!wasEnabled) refreshCount = 0;
    wasEnabled = true;
    if (faulted) continue;
    setPanelState(PanelState::Updating);
    panelBusyTimedOut = false;
    panelBusyStarted = millis();
    if (!initialized) {
      // Short reset pulse is required by recent Waveshare Driver HAT revisions.
      panel.init(115200, true, 2, false);
      initialized = true;
    }
    const flat::Layout layout = flat::makeLayout(frame, frame.sequence, range);
    range = layout.rangeKm;
    const bool fullRefresh = refreshCount % 12 == 0;
    if (fullRefresh) panel.setFullWindow();
    else panel.setPartialWindow(0, 0, 800, 480);
    panel.firstPage();
    do {
      flat::renderDisplay(panel, frame, layout);
      vTaskDelay(1);
    } while (panel.nextPage());
    panel.powerOff();
    ++refreshCount;
    if (panelBusyTimedOut) {
      Serial.println("E-Paper: BUSY timeout. Check V2 panel, 3.3V, cable and pinout. Toggle display off/on to retry.");
      faulted = true;
      setPanelState(PanelState::Error);
    } else {
      setPanelState(PanelState::Ready);
    }
  }
}

void displayBegin(bool resetSettings) {
  panelConfigMutex = xSemaphoreCreateMutex();
  if (!panelConfigMutex) {
    Serial.println("E-Paper: cannot allocate configuration mutex.");
    setPanelState(PanelState::Error);
    return;
  }
  Preferences storage;
  if (!storage.begin("flat_display", false)) {
    Serial.println("E-Paper: cannot open NVS display settings; display unavailable.");
    setPanelState(PanelState::Error);
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) Serial.println("E-Paper: resetting NVS settings failed.");
  } else if (storage.isKey("config")) {
    if (storage.getBytesLength("config") != sizeof(panelConfig) ||
        storage.getBytes("config", &panelConfig, sizeof(panelConfig)) != sizeof(panelConfig) ||
        panelConfig.version != 1) {
      Serial.println("E-Paper: incompatible NVS settings; using display defaults.");
      panelConfig = flat::DisplayConfig();
    }
    for (flat::Favorite& favorite : panelConfig.favorites) {
      favorite.match[sizeof(favorite.match)-1] = '\0';
      favorite.label[sizeof(favorite.label)-1] = '\0';
    }
  }
  storage.end();
  panelQueue = xQueueCreate(1, sizeof(flat::Snapshot));
  if (!panelQueue || xTaskCreatePinnedToCore(runPanel, "epaper", 12288, nullptr, 1,
                                            &panelTaskHandle, 0) != pdPASS) {
    Serial.println("E-Paper: insufficient RAM for queue/task. Radio remains active.");
    setPanelState(PanelState::Error);
  }
}

void displayReadSettings(JsonDocument& response) {
  if (panelConfigMutex && xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    response["displayEnabled"] = panelConfig.enabled;
    for (int i = 0; i < flat::FAVORITES; ++i) {
      response[String("displayFavorite") + (i+1)] = panelConfig.favorites[i].match;
      response[String("displayLabel") + (i+1)] = panelConfig.favorites[i].label;
    }
    xSemaphoreGive(panelConfigMutex);
  }
  displayReadStatus(response);
}

void displayReadStatus(JsonDocument& response) {
  portENTER_CRITICAL(&panelStatusMux);
  const PanelState state = panelState;
  portEXIT_CRITICAL(&panelStatusMux);
  const char* status = state == PanelState::Off ? "Aus (letztes Bild bleibt sichtbar)" :
      state == PanelState::Updating ? "Bild wird aktualisiert" :
      state == PanelState::Ready ? "Aktiv - Waveshare 7.5 V2" :
      state == PanelState::Error ? "Fehler - seriellen Monitor und Verkabelung pruefen" : "Startet";
  response["displayStatus"] = status;
}

bool displaySaveSettings(JsonVariantConst request, String& error) {
  if (!panelTaskHandle || !panelConfigMutex) {
    error = "Display konnte nicht gestartet werden. Seriellen Monitor pruefen.";
    return false;
  }
  if (!request["displayEnabled"].is<bool>()) {
    error = "Display-Schalter fehlt oder ist ungueltig.";
    return false;
  }
  flat::DisplayConfig next;
  next.enabled = request["displayEnabled"].as<bool>();
  for (int i = 0; i < flat::FAVORITES; ++i) {
    const String key = String("displayFavorite") + (i+1);
    const String labelKey = String("displayLabel") + (i+1);
    if (!request[key].is<const char*>() || !request[labelKey].is<const char*>()) {
      error = "Bitte alle sechs Favoritenfelder uebertragen (leere Felder sind erlaubt).";
      return false;
    }
    String match = request[key].as<String>(), label = request[labelKey].as<String>();
    match.trim();
    label.trim();
    if (match.length() >= sizeof(next.favorites[i].match) ||
        label.length() >= sizeof(next.favorites[i].label)) {
      error = "Favorit: maximal 48 Bytes fuer Adresse/Name und 32 Bytes fuer Anzeigename.";
      return false;
    }
    const int colon = match.indexOf(':');
    if (colon >= 0) {
      String protocol = match.substring(0, colon);
      protocol.toUpperCase();
      String id = match.substring(colon+1);
      if ((protocol != "FANET" && protocol != "FLARM" && protocol != "ADSL") ||
          id.length() != 6) {
        error = "Adressformat: FANET:ABC123, FLARM:ABC123 oder ADSL:ABC123.";
        return false;
      }
      for (size_t j = 0; j < id.length(); ++j) {
        if (!isxdigit(static_cast<unsigned char>(id[j]))) {
          error = "Eine Funkadresse muss aus sechs Hex-Zeichen bestehen.";
          return false;
        }
      }
      id.toUpperCase();
      match = protocol + ":" + id;
    }
    if (match.isEmpty() && !label.isEmpty()) {
      error = "Ein Anzeigename benoetigt eine Adresse oder einen empfangenen Namen.";
      return false;
    }
    match.toCharArray(next.favorites[i].match, sizeof(next.favorites[i].match));
    label.toCharArray(next.favorites[i].label, sizeof(next.favorites[i].label));
  }
  if (xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    error = "Display beschaeftigt. Bitte erneut speichern.";
    return false;
  }
  Preferences storage;
  const bool opened = storage.begin("flat_display", false);
  const bool saved = opened &&
      storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    panelConfig = next;
    ++panelConfigRevision;
  }
  xSemaphoreGive(panelConfigMutex);
  if (!saved) error = "Displayeinstellungen konnten nicht in NVS gespeichert werden.";
  return saved;
}

void displayTick() {
  static flat::Snapshot snapshot;
  static uint32_t lastPublish = 0, sequence = 0;
  if (!panelQueue || !panelTaskHandle || otaUploadInProgress) return;
  const uint32_t now = millis();
  if (xSemaphoreTake(panelConfigMutex, 0) != pdTRUE) return;
  const bool changed = publishedRevision != panelConfigRevision;
  if (!changed && now - lastPublish < flat::REFRESH_MS) {
    xSemaphoreGive(panelConfigMutex);
    return;
  }
  snapshot.config = panelConfig;
  publishedRevision = panelConfigRevision;
  xSemaphoreGive(panelConfigMutex);
  lastPublish = now;
  snapshot.sequence = sequence++;
  snapshot.targetCount = snapshot.weatherCount = 0;
  snapshot.lat = settings.latitude;
  snapshot.lon = settings.longitude;
  snapshot.stationValid = isRequiredSetupComplete() &&
      flat::validPosition(snapshot.lat, snapshot.lon);
  flat::asciiText(snapshot.station, sizeof(snapshot.station), settings.deviceName);
  const time_t epoch = time(nullptr);
  struct tm local;
  if (epoch > 1700000000 && localtime_r(&epoch, &local)) {
    strftime(snapshot.updated, sizeof(snapshot.updated), "%H:%M:%S", &local);
  } else {
    snprintf(snapshot.updated, sizeof(snapshot.updated), "+%lus",
             static_cast<unsigned long>(now / 1000));
  }
  for (int i = 0; i < MAX_DEVICES; ++i) {
    const trackingData& t = trackingStore[i];
    if (t.received && now - t.receivedMs < flat::TARGET_TTL_MS &&
        flat::validPosition(t.lat, t.lon)) {
      flat::Target& target = snapshot.targets[snapshot.targetCount++];
      snprintf(target.id, sizeof(target.id), "%02X%04X", t.vid, t.fanet_id);
      flat::asciiText(target.name, sizeof(target.name), t.name.c_str());
      target.protocol = t.srcProto;
      target.aircraft = t.aircraftType;
      target.airborne = t.state == state_Flying;
      target.lat = t.lat;
      target.lon = t.lon;
      target.altitude = t.alt;
      target.speed = t.speed;
      target.climb = t.climb;
      target.heading = t.heading;
      target.ageMs = now - t.receivedMs;
    }
    const weatherData& w = weatherStore[i];
    if (w.received && now - w.receivedMs < flat::WEATHER_TTL_MS) {
      flat::Weather& weather = snapshot.weather[snapshot.weatherCount++];
      snprintf(weather.id, sizeof(weather.id), "%02X%04X", w.vid, w.fanet_id);
      flat::asciiText(weather.name, sizeof(weather.name), w.name.c_str());
      weather.hasTemp = w.bTemp && isfinite(w.temp);
      weather.hasWind = w.bWind && isfinite(w.wSpeed) && isfinite(w.wGust) && isfinite(w.wHeading);
      weather.hasHumidity = w.bHumidity && isfinite(w.Humidity);
      weather.hasPressure = w.bBaro && isfinite(w.Baro);
      weather.temp = weather.hasTemp ? w.temp : 0;
      weather.wind = weather.hasWind ? w.wSpeed : 0;
      weather.gust = weather.hasWind ? w.wGust : 0;
      weather.direction = weather.hasWind ? w.wHeading : 0;
      weather.humidity = weather.hasHumidity ? w.Humidity : 0;
      weather.pressure = weather.hasPressure ? w.Baro : 0;
      weather.ageMs = now - w.receivedMs;
    }
  }
  // Queue holds a single immutable latest snapshot; no Strings cross task boundaries.
  xQueueOverwrite(panelQueue, &snapshot);
}
