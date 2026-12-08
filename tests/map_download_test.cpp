#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <string>
#include "maps.h"

using esp_err_t = int;
constexpr int ESP_OK = 0, HTTP_EVENT_ON_HEADER = 1, MALLOC_CAP_SPIRAM = 0;
constexpr int pdPASS = 1, portMAX_DELAY = -1;
using SemaphoreHandle_t = int*;
static int lockDepth = 0, semaphore = 0;
static bool wifiConnected = true;
static std::map<void*, size_t> allocations;
static std::function<void()> readHook;
static std::function<void()> delayHook;
static flat::DisplayPageKind pageKind = flat::DisplayPageKind::Radar;
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &semaphore; }
static void xSemaphoreTake(SemaphoreHandle_t handle, int) {
  assert(handle && lockDepth++ == 0);
}
static void xSemaphoreGive(SemaphoreHandle_t handle) {
  assert(handle && --lockDepth == 0);
}
static int xTaskCreate(void (*)(void*), const char*, int, void*, int, void*) { return pdPASS; }
static uint32_t millis() { return 1000; }
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
struct esp_http_client_event_t {
  int event_id;
  void* user_data;
  const char* header_key;
  const char* header_value;
};
struct esp_http_client_config_t {
  const char* url;
  const char* user_agent;
  esp_err_t (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
  esp_err_t (*event_handler)(esp_http_client_event_t*);
  void* user_data;
};
struct Client {
  esp_http_client_config_t options;
  size_t offset = 0;
};
static int http = 200, cleanups = 0;
static int64_t length = -2, clockUs = 0, readUs = 0;
static bool complete = true, readError = false, initError = false;
static std::string payload = "PNG";
static std::string expectedUrl = "https://tile.openstreetmap.org/13/4/5.png";
static std::map<std::string, std::string> headers, sent;
static int64_t esp_timer_get_time() { return clockUs; }
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t) { return "ESP_OK"; }
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  assert(options->crt_bundle_attach && options->disable_auto_redirect);
  assert(options->timeout_ms == 7000);
  assert(std::string(options->url).find("https://tile.openstreetmap.org/13/") == 0);
  if (!expectedUrl.empty()) assert(options->url == expectedUrl);
  assert(std::string(options->user_agent).find("xiaoBreezeGSflat/") == 0);
  sent.clear();
  return initError ? nullptr : new Client{*options};
}
static void esp_http_client_set_header(Client*, const char* key, const char* value) {
  sent[key] = value;
}
static esp_err_t esp_http_client_open(Client*, int) { return ESP_OK; }
static int64_t esp_http_client_fetch_headers(Client* client) {
  for (const auto& pair : headers) {
    esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, client->options.user_data,
                                 pair.first.c_str(), pair.second.c_str()};
    client->options.event_handler(&event);
  }
  return length == -2 ? int64_t(payload.size()) : length;
}
static int esp_http_client_get_status_code(Client*) { return http; }
static int esp_http_client_read(Client* client, char* output, int capacity) {
  if (readHook) readHook();
  clockUs += readUs;
  if (readError) return -1;
  const auto count = std::min(payload.size()-client->offset, size_t(capacity));
  memcpy(output, payload.data()+client->offset, count);
  client->offset += count;
  return int(count);
}
static bool esp_http_client_is_complete_data_received(Client* client) {
  return complete && client->offset == payload.size();
}
static void esp_http_client_close(Client*) {}
static void esp_http_client_cleanup(Client* client) { ++cleanups; delete client; }
static void* heap_caps_malloc(size_t size, int) {
  void* pointer = malloc(size);
  assert(pointer);
  allocations[pointer] = size;
  return pointer;
}
static void* heap_caps_calloc(size_t count, size_t size, int capabilities) {
  void* pointer = heap_caps_malloc(count*size, capabilities);
  memset(pointer, 0, count*size);
  return pointer;
}
static void trackedFree(void* pointer) {
  if (pointer) assert(allocations.erase(pointer) == 1);
  free(pointer);
}
static bool ota_gs_busy() { return false; }
template<class F> static bool bd_net_run(F function) { function(); return true; }
static unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
static void vTaskDelay(unsigned) { if (delayHook) delayHook(); }
namespace flat {
WidgetPage displayPage(const Snapshot&) {
  WidgetPage page;
  page.kind = pageKind;
  return page;
}
FavoritePosition favoritePosition(const Snapshot& snapshot, int slot) {
  FavoritePosition result;
  const auto& position = snapshot.ogn[slot];
  result.available = ognFresh(position, snapshot.now);
  result.lat = position.lat;
  result.lon = position.lon;
  return result;
}
static bool decodeMapTile(const void*, size_t, uint8_t* output, char*, size_t) {
  memset(output, 0, 8192);
  return true;
}
}

#define free trackedFree
#include "map_download.inc"
#undef free

struct StopTask {};

static void runUntil(const std::function<bool()>& done) {
  unsigned delays = 0;
  delayHook = [&]() {
    assert(++delays < 100);
    if (done()) throw StopTask();
  };
  try { runMaps(nullptr); }
  catch (const StopTask&) {}
  delayHook = nullptr;
  assert(lockDepth == 0);
}

static void selectPage(flat::Snapshot& snapshot, flat::DisplayPageKind kind) {
  pageKind = kind;
  assert(mapsLock(snapshot, flat::Layout()));
  mapsUnlock();
}

static void checkMapLifecycle() {
  expectedUrl.clear();
  initError = false;
  http = 200;
  headers = {{"Cache-Control", "max-age=3600"}};
  mapsBegin();
  flat::Snapshot snapshot;
  snapshot.stationValid = true;
  snapshot.lat = 47.5;
  snapshot.lon = 11.2;
  snapshot.now = time(nullptr);
  snapshot.ogn[0].available = true;
  snapshot.ogn[0].timestamp = snapshot.now;
  snapshot.ogn[0].lat = snapshot.lat;
  snapshot.ogn[0].lon = snapshot.lon;
  const auto idle = [&]() {
    const int before = cleanups;
    int ticks = 0;
    runUntil([&]() { return ++ticks == 3; });
    assert(cleanups == before);
  };
  for (const auto kind : {flat::DisplayPageKind::Radar, flat::DisplayPageKind::Widgets,
                          flat::DisplayPageKind::Forecast, flat::DisplayPageKind::Clouds,
                          flat::DisplayPageKind::Clock, flat::DisplayPageKind::Status}) {
    selectPage(snapshot, kind);
    assert(!requested.valid && !front && allocations.empty());
    idle();
  }
  selectPage(snapshot, flat::DisplayPageKind::Favorite);
  assert(requested.valid && allocations.empty());
  runUntil([]() { return front != nullptr; });
  assert(allocations.size() > 1);
  selectPage(snapshot, flat::DisplayPageKind::Favorite);
  assert(snapshot.map.pixels == front);
  idle();

  selectPage(snapshot, flat::DisplayPageKind::Radar);
  assert(!front && !snapshot.map.pixels);
  runUntil([]() { return allocations.empty(); });
  for (const auto& entry : cache) assert(!entry.pixels && !entry.etag[0] && entry.zoom == -1);
  const int beforeReopen = cleanups;
  selectPage(snapshot, flat::DisplayPageKind::Favorite);
  runUntil([]() { return front != nullptr; });
  assert(cleanups > beforeReopen);

  for (int reason = 0; reason < 3; ++reason) {
    snapshot.notice.visible = reason == 0;
    snapshot.config.enabled = reason != 1;
    snapshot.ogn[0].timestamp = reason == 2 ? snapshot.now-181 : snapshot.now;
    selectPage(snapshot, flat::DisplayPageKind::Favorite);
    assert(!requested.valid && !front && !snapshot.map.pixels);
    runUntil([]() { return allocations.empty(); });
    idle();
    snapshot.notice.visible = false;
    snapshot.config.enabled = true;
    snapshot.ogn[0].timestamp = snapshot.now;
    selectPage(snapshot, flat::DisplayPageKind::Favorite);
    runUntil([]() { return front != nullptr; });
  }
  selectPage(snapshot, flat::DisplayPageKind::Widgets);
  runUntil([]() { return allocations.empty(); });

  for (bool reopenImmediately : {false, true}) {
    selectPage(snapshot, flat::DisplayPageKind::Favorite);
    bool switched = false;
    const int beforeCancel = cleanups;
    readHook = [&]() {
      if (switched) return;
      switched = true;
      selectPage(snapshot, flat::DisplayPageKind::Widgets);
      if (reopenImmediately) selectPage(snapshot, flat::DisplayPageKind::Favorite);
    };
    runUntil([&]() { return switched && allocations.empty(); });
    readHook = nullptr;
    assert(!front && cleanups == beforeCancel+1 && !statusText[0]);
    if (!reopenImmediately) idle();
    selectPage(snapshot, flat::DisplayPageKind::Favorite);
    runUntil([]() { return front != nullptr; });
    selectPage(snapshot, flat::DisplayPageKind::Widgets);
    runUntil([]() { return allocations.empty(); });
  }
}

int main() {
  char error[128] = {};
  headers = {{"Cache-Control", "max-age=3600"}, {"Age", "20"}, {"ETag", "\"tile-v1\""},
             {"Last-Modified", "Thu, 01 Jan 2026 00:00:00 GMT"}};
  Tile* tile = tileFor(13, 4, 5, error, sizeof(error));
  assert(tile && tile->pixels && !sent.count("If-None-Match"));
  assert(tile->maxAge == 3600 && tile->expires-time(nullptr) >= 3579);
  const int requests = cleanups;
  assert(tileFor(13, 4, 5, error, sizeof(error)) == tile && cleanups == requests);
  tile->expires = 0;
  http = 304;
  headers.clear();
  assert(tileFor(13, 4, 5, error, sizeof(error)) == tile);
  assert(sent["If-None-Match"] == "\"tile-v1\"" && sent.count("If-Modified-Since"));
  assert(tile->maxAge == 3600 && tile->expires > time(nullptr));
  tile->expires = 0;
  headers = {{"Cache-Control", "no-cache"}, {"ETag", std::string(200, 'x')}};
  assert(tileFor(13, 4, 5, error, sizeof(error)) == tile);
  assert(!tile->etag[0] && tile->maxAge == 0 && tile->expires <= time(nullptr));
  headers.clear();
  assert(tileFor(13, 4, 5, error, sizeof(error)) == tile && tile->maxAge == 0);
  headers = {{"Cache-Control", "no-store"}};
  http = 200;
  assert(tileFor(13, 4, 5, error, sizeof(error)) == tile);
  assert(tile->noStore && !tile->etag[0] && !tile->modified[0] && !tile->expires);
  Response date;
  esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, &date, "Expires",
                                "Thu, 29 Feb 2024 12:34:56 GMT"};
  header(&event);
  assert(date.expires == 1709210096);
  headers.clear();
  const auto checkFailure = [&](const char* text) {
    Response response;
    std::string body;
    bool unchanged = false;
    assert(!download(*tile, body, response, unchanged, error, sizeof(error)));
    assert(strstr(error, text));
  };
  length = 262145;
  checkFailure("256 KiB");
  length = 0;
  payload.assign(262145, 'x');
  checkFailure("256 KiB");
  payload = "PNG";
  length = -2;
  complete = false;
  checkFailure("unvollstaendig");
  complete = true;
  readError = true;
  checkFailure("Lesefehler");
  readError = false;
  readUs = 21000000;
  checkFailure("Zeitlimit");
  readUs = 0;
  http = 403;
  checkFailure("HTTP 403");
  initError = true;
  checkFailure("Kein Speicher");
  releaseTiles();
  assert(allocations.empty());
  checkMapLifecycle();
}
