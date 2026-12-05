#include "forecast.h"
#include "forecast_json.h"
#include "display_gs.h"
#include "bd_state.h"
#include "bd_net.h"
#include "bd_web.h"
#include "ota_gs.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
SemaphoreHandle_t mutex;
flat::Forecast cache;
double cacheLat = 1000, cacheLon = 1000;
constexpr size_t MAX_BODY = 65536;

bool download(double lat, double lon, flat::Forecast& result, char* error, size_t errorSize) {
  char url[512];
  snprintf(url, sizeof(url),
      "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f"
      "&hourly=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m"
      "&models=icon_d2,icon_eu&forecast_days=3&timezone=auto"
      "&wind_speed_unit=kmh&temperature_unit=celsius&precipitation_unit=mm", lat, lon);
  esp_http_client_config_t config = {};
  config.url = url;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.timeout_ms = 12000;
  config.buffer_size = config.buffer_size_tx = 1024;
  config.disable_auto_redirect = true;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) {
    snprintf(error, errorSize, "Wetter: HTTP-Client konnte nicht gestartet werden");
    return false;
  }
  char* body = static_cast<char*>(
      heap_caps_malloc(MAX_BODY + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!body) {
    ESP_LOGW("forecast", "No PSRAM buffer available; using bounded internal RAM buffer");
    body = static_cast<char*>(heap_caps_malloc(MAX_BODY + 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  }
  bool ok = false;
  const int64_t started = esp_timer_get_time();
  esp_err_t status = body ? esp_http_client_open(client, 0) : ESP_ERR_NO_MEM;
  if (status == ESP_OK) {
    const int64_t length = esp_http_client_fetch_headers(client);
    const int http = esp_http_client_get_status_code(client);
    if (http == 200 && length <= static_cast<int64_t>(MAX_BODY) && length >= 0) {
      size_t used = 0;
      int count = 0;
      do {
        count = esp_http_client_read(client, body + used, MAX_BODY - used);
        if (count > 0) used += count;
      } while (count > 0 && used < MAX_BODY && esp_timer_get_time()-started < 30000000);
      if (count >= 0 && used < MAX_BODY && esp_timer_get_time()-started < 30000000 &&
          esp_http_client_is_complete_data_received(client)) {
        body[used] = '\0';
        ok = flat::parseForecast(body, used, time(nullptr), result, error, errorSize);
      } else {
        snprintf(error, errorSize, "Wetterantwort unvollstaendig oder zu gross");
      }
    } else {
      snprintf(error, errorSize, "Wetterdienst: HTTP %d, Laenge %lld", http,
               static_cast<long long>(length));
    }
  } else {
    snprintf(error, errorSize, "Wetterverbindung: %s", esp_err_to_name(status));
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  free(body);
  return ok;
}

void runForecast(void*) {
  uint32_t lastAttempt = 0;
  uint32_t interval = 0;
  double requestedLat = 1000, requestedLon = 1000;
  bool wasOnline = false;
  for (;;) {
    settings_lock();
    const double lat = settings.latitude, lon = settings.longitude;
    const bool ready = isRequiredSetupComplete();
    settings_unlock();
    const bool online = wifiConnected && time(nullptr) > 1700000000;
    const bool enabled = displayIsEnabled();
    const bool changed = lat != requestedLat || lon != requestedLon;
    const uint32_t now = millis();
    if (enabled && ready && online &&
        (changed || !wasOnline || now - lastAttempt >= interval)) {
      requestedLat = lat;
      requestedLon = lon;
      lastAttempt = now;
      xSemaphoreTake(mutex, portMAX_DELAY);
      if (cacheLat != lat || cacheLon != lon) cache = flat::Forecast();
      cacheLat = lat;
      cacheLon = lon;
      cache.fetching = true;
      xSemaphoreGive(mutex);
      flat::Forecast next;
      char error[112] = {};
      bool ok = false;
      const bool ran = bd_net_run([&]() {
        if (ota_gs_busy()) {
          snprintf(error, sizeof(error), "Wetterabruf wartet auf Sensor-Update");
          return;
        }
        ok = download(lat, lon, next, error, sizeof(error));
      });
      if (!ran) snprintf(error, sizeof(error), "Wetterabruf: Netzwerk beschaeftigt");
      settings_lock();
      const bool sameLocation = lat == settings.latitude && lon == settings.longitude;
      settings_unlock();
      xSemaphoreTake(mutex, portMAX_DELAY);
      cache.fetching = false;
      if (sameLocation) {
        if (ok) cache = next;
        else snprintf(cache.error, sizeof(cache.error), "%s", error);
      }
      xSemaphoreGive(mutex);
      interval = ok ? 3600000 : 300000;
      if (ok) ESP_LOGI("forecast", "Updated ICON-D2/ICON-EU forecast at %.6f, %.6f", lat, lon);
      else ESP_LOGE("forecast", "%s", error);
    }
    wasOnline = online && enabled;
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
}

void forecastBegin() {
  mutex = xSemaphoreCreateMutex();
  if (!mutex || xTaskCreate(runForecast, "forecast", 8192, nullptr, 1, nullptr) != pdPASS) {
    ESP_LOGE("forecast", "Insufficient RAM for forecast task");
    if (mutex) { vSemaphoreDelete(mutex); mutex = nullptr; }
  }
}

void forecastRead(flat::Forecast& result, double lat, double lon) {
  if (!mutex) {
    result = flat::Forecast();
    snprintf(result.error, sizeof(result.error), "Wetterdienst konnte nicht gestartet werden");
    return;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  result = lat == cacheLat && lon == cacheLon ? cache : flat::Forecast();
  xSemaphoreGive(mutex);
  flat::rollForecast(result, time(nullptr));
}
