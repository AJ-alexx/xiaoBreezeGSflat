#include "forecast_model.h"
#include "forecast_json.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_NO_MEM = -2;
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
constexpr int pdPASS = 1, pdTRUE = 1, portMAX_DELAY = -1;
using SemaphoreHandle_t = int*;
static int sem, ticks, triggerAt, closed, cleaned, parsed, httpStatus = 200, connections;
static int delayRemaining;
static uint32_t clockMs = 10000, delayAdvance;
static bool tracking, ota, otaUploadInProgress, wifiConnected = true, failPsram;
static bool expectSiteElevation;
static size_t freeInternal = 65536;
static void* allocated;
static uint32_t millis() { return clockMs; }
static bool displayTrackingActive() { return tracking; }
static bool displayIsEnabled() { return true; }
static bool ota_gs_busy() { return ota; }
static void bd_net_receive_tick() { if (++ticks == triggerAt) tracking = true; }
template<class F> static bool bd_net_run(F f) { f(); return true; }
static size_t heap_caps_get_free_size(int caps) {
  assert(caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  return freeInternal;
}
static void* heap_caps_malloc(size_t size, int caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (failPsram) return nullptr;
  assert(!allocated);
  return allocated = malloc(size);
}
static void mockFree(void* pointer) {
  assert(!pointer || pointer == allocated);
  free(pointer);
  allocated = nullptr;
}
static int64_t esp_timer_get_time() { return 1000; }
static int pdMS_TO_TICKS(int n) { return n; }
static void vTaskDelay(int) {
  clockMs += delayAdvance;
  if (delayRemaining && !--delayRemaining) throw 1;
}
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &sem; }
static int xSemaphoreTake(SemaphoreHandle_t, int) { return pdTRUE; }
static void xSemaphoreGive(SemaphoreHandle_t) {}
static void vSemaphoreDelete(SemaphoreHandle_t) {}
static int xTaskCreate(void (*)(void*), const char*, int, void*, int, void*) { return pdPASS; }
struct { double latitude = 47, longitude = 11; } settings;
static void settings_lock() {}
static void settings_unlock() {}
static bool isRequiredSetupComplete() { return true; }
struct SiteForecastRequest {
  uint32_t id = 0;
  int32_t latE6 = 0, lonE6 = 0;
  int16_t elevationM = INT16_MIN;
};
static bool sitesNextForecast(double, double, bool, uint32_t, SiteForecastRequest&) { return false; }
static void sitesFinishForecast(const SiteForecastRequest&, const flat::Forecast*, uint32_t,
                                const flat::SiteForecastTimeline* = nullptr) {}
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)

struct esp_http_client_config_t {
  const char* url;
  int (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
};
struct Client { int offset = 0; };
using esp_http_client_handle_t = Client*;
static Client client;
static int esp_crt_bundle_attach(void*) { return 0; }
static Client* esp_http_client_init(const esp_http_client_config_t* config) {
  assert(config->timeout_ms == 5000 && config->disable_auto_redirect);
  if (expectSiteElevation) {
    assert(strstr(config->url,
                  "latitude=47.123456&longitude=11.654321&elevation=1340&"));
    assert(strstr(config->url, "wind_speed_950hPa"));
  } else {
    assert(strstr(config->url, "latitude=47.000000&longitude=11.000000"));
  }
  ++connections;
  client.offset = 0;
  return &client;
}
static int esp_http_client_open(Client*, int) { return ESP_OK; }
static int64_t esp_http_client_fetch_headers(Client*) { return 2; }
static int esp_http_client_get_status_code(Client*) { return httpStatus; }
static int esp_http_client_read(Client* c, char* target, size_t size) {
  assert(size <= 1024);
  if (c->offset) return 0;
  assert(size >= 2);
  memcpy(target, "{}", 2);
  c->offset = 2;
  return 2;
}
static bool esp_http_client_is_complete_data_received(Client* c) { return c->offset == 2; }
static void esp_http_client_close(Client*) { ++closed; }
static void esp_http_client_cleanup(Client*) { ++cleaned; }
static const char* esp_err_to_name(int) { return "error"; }
namespace flat {
bool parseForecast(char*, size_t, int64_t, Forecast& result, char*, size_t,
                   int elevationM, bool siteForecast, SiteForecastTimeline*) {
  assert(siteForecast == expectSiteElevation);
  if (siteForecast) assert(elevationM == 1340);
  ++parsed;
  result.available = true;
  return true;
}
}
#define free mockFree
#include "forecast_runtime.inc"
#undef free

int main() {
  flat::Forecast forecast;
  char error[112];
  bool deferred = false, throttled = false;
  tracking = true;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && deferred);
  assert(!allocated && !cleaned);
  tracking = false;
  freeInternal = 65535;
  deferred = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && deferred);
  freeInternal = 65536;
  otaUploadInProgress = true;
  deferred = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && deferred);
  otaUploadInProgress = false;
  ticks = 0; triggerAt = 1; deferred = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && deferred);
  assert(!allocated && closed == 1 && cleaned == 1 && !parsed && strstr(error, "Tracking"));
  tracking = false; ticks = 0; triggerAt = 3; deferred = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && deferred);
  assert(!allocated && closed == 2 && cleaned == 2 && !parsed);
  tracking = false; ticks = 0; triggerAt = 0; deferred = false;
  assert(download(47, 11, forecast, error, sizeof(error), deferred, throttled) && !deferred);
  assert(!allocated && forecast.available && parsed == 1);
  expectSiteElevation = true; deferred = throttled = false;
  assert(download(47.123456, 11.654321, forecast, error, sizeof(error),
                  deferred, throttled, 1340, true));
  assert(parsed == 2 && !allocated);
  expectSiteElevation = false;
  failPsram = true; deferred = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled) && !deferred);
  assert(!allocated && strstr(error, "error"));
  failPsram = false; httpStatus = 429; deferred = throttled = false;
  assert(!download(47, 11, forecast, error, sizeof(error), deferred, throttled));
  assert(!deferred && throttled && !allocated && strstr(error, "429"));
  const int before = connections;
  mutex = &sem;
  delayAdvance = 15 * 60 * 1000;
  delayRemaining = 5;
  try { runForecast(nullptr); } catch (int) {}
  assert(connections - before == 2);  // first 429, then retry after one hour
  return 0;
}
