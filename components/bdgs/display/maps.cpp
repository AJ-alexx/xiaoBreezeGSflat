#include "maps.h"

#include <Arduino.h>
#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>
#include "bd_net.h"
#include "bd_state.h"
#include "ota_gs.h"
#include "widget_svg.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace {
constexpr int CACHE_TILES = 64;
struct Tile {
  int zoom = -1, x = 0, y = 0;
  uint8_t* pixels = nullptr;
  int64_t expires = 0;
  int64_t maxAge = 604800;
  bool noStore = false;
  uint32_t used = 0;
  char etag[128] = {}, modified[64] = {};
};
Tile cache[CACHE_TILES];
SemaphoreHandle_t mutex = nullptr;
flat::MapView requested, ready;
uint8_t* front = nullptr;
char statusText[96] = "Kartendienst startet";
bool started = false;
uint32_t useCounter = 0;
uint32_t requestGeneration = 0;
int64_t frontExpires = 0;
uint32_t renderedAt = 0;

struct Response {
  int64_t maxAge = 604800;
  int64_t expires = -1;
  int64_t age = 0;
  char etag[128] = {}, modified[64] = {};
  bool noStore = false;
  bool hasMaxAge = false;
  bool hasEtag = false, hasModified = false;
};

esp_err_t header(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
  auto& response = *static_cast<Response*>(event->user_data);
  const char* value = event->header_value;
  if (!strcasecmp(event->header_key, "ETag")) {
    response.hasEtag = true;
    snprintf(response.etag, sizeof(response.etag), "%s",
             strlen(value) < sizeof(response.etag) ? value : "");
  } else if (!strcasecmp(event->header_key, "Last-Modified")) {
    response.hasModified = true;
    snprintf(response.modified, sizeof(response.modified), "%s",
             strlen(value) < sizeof(response.modified) ? value : "");
  } else if (!strcasecmp(event->header_key, "Age")) {
    char* end = nullptr;
    const auto age = strtoll(value, &end, 10);
    if (end != value && !*end && age >= 0 && age <= UINT32_MAX) response.age = age;
  }
  else if (!strcasecmp(event->header_key, "Expires")) {
    struct tm date = {};
    const char* end = strptime(value, "%a, %d %b %Y %H:%M:%S GMT", &date);
    const int year = date.tm_year+1900;
    if (end && !*end && year >= 1970 && year < 10000) {
      const int months[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
      const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
      const int days = (year-1970)*365+(year-1)/4-(year-1)/100+(year-1)/400-477+
          months[date.tm_mon]+(leap && date.tm_mon > 1 ? 1 : 0)+date.tm_mday-1;
      response.expires = int64_t(days)*86400+date.tm_hour*3600+date.tm_min*60+date.tm_sec;
    }
  }
  else if (!strcasecmp(event->header_key, "Cache-Control")) {
    std::string control(value);
    for (char& c : control) c = char(tolower(static_cast<unsigned char>(c)));
    const auto at = control.find("max-age=");
    if (at != std::string::npos) {
      const char* number = control.c_str()+at+8;
      if (*number == '"') ++number;
      char* end = nullptr;
      const auto seconds = strtoll(number, &end, 10);
      if (end != number && seconds >= 0 && seconds <= UINT32_MAX) {
        response.maxAge = seconds;
        response.hasMaxAge = true;
      }
    }
    if (control.find("no-cache") != std::string::npos) {
      response.maxAge = 0;
      response.hasMaxAge = true;
    }
    response.noStore = control.find("no-store") != std::string::npos;
  }
  return ESP_OK;
}

bool download(Tile& tile, std::string& body, Response& response, bool& unchanged,
              char* error, size_t size) {
  char url[128];
  snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%d/%d/%d.png",
           tile.zoom, tile.x, tile.y);
  esp_http_client_config_t options = {};
  options.url = url;
  options.user_agent = "xiaoBreezeGSflat/favorite-maps (+https://github.com/AJ-alexx/xiaoBreezeGSflat)";
  options.crt_bundle_attach = esp_crt_bundle_attach;
  options.timeout_ms = 7000;
  options.buffer_size = options.buffer_size_tx = 1024;
  options.disable_auto_redirect = true;
  options.event_handler = header;
  options.user_data = &response;
  auto client = esp_http_client_init(&options);
  if (!client) { snprintf(error, size, "Kein Speicher fuer Karten-HTTPS"); return false; }
  if (tile.pixels && tile.etag[0]) esp_http_client_set_header(client, "If-None-Match", tile.etag);
  if (tile.pixels && tile.modified[0])
    esp_http_client_set_header(client, "If-Modified-Since", tile.modified);
  const int64_t began = esp_timer_get_time();
  esp_err_t result = esp_http_client_open(client, 0);
  int http = 0;
  bool ok = false;
  const char* failure = nullptr;
  if (result == ESP_OK) {
    const int64_t length = esp_http_client_fetch_headers(client);
    http = esp_http_client_get_status_code(client);
    unchanged = http == 304 && tile.pixels;
    if (unchanged) ok = true;
    else if (length >= 0 && length <= 262144 && http == 200) {
      body.reserve(length > 0 ? size_t(length) : 16384);
      char buffer[1024];
      int count = 0;
      bool tooLarge = false;
      do {
        count = esp_http_client_read(client, buffer, sizeof(buffer));
        if (count > 0) {
          if (body.size()+size_t(count) > 262144) { tooLarge = true; break; }
          body.append(buffer, count);
        }
      } while (count > 0 && esp_timer_get_time()-began < 20000000);
      ok = !tooLarge && count >= 0 && esp_timer_get_time()-began < 20000000 &&
          esp_http_client_is_complete_data_received(client) && !body.empty();
      if (!ok) failure = tooLarge ? "Kachel groesser als 256 KiB" :
          esp_timer_get_time()-began >= 20000000 ? "Zeitlimit ueberschritten" :
          count < 0 ? "Lesefehler" : "Kachel unvollstaendig";
    } else if (http == 200) {
      failure = length > 262144 ? "Kachel groesser als 256 KiB" : "HTTP-Header unvollstaendig";
    }
  }
  if (!ok) snprintf(error, size, "Kartenabruf: HTTP %d / %s", http,
                    failure ? failure : esp_err_to_name(result));
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  return ok;
}

bool wanted(const flat::MapView& view, uint32_t generation) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const bool same = generation == requestGeneration && flat::sameMap(requested, view);
  xSemaphoreGive(mutex);
  return same;
}

Tile* tileFor(int zoom, int x, int y, char* error, size_t size) {
  const int tiles = 1 << zoom;
  x = (x % tiles+tiles) % tiles;
  Tile* tile = nullptr;
  for (auto& item : cache)
    if (item.zoom == zoom && item.x == x && item.y == y) { tile = &item; break; }
  if (!tile) {
    tile = &*std::min_element(cache, cache+CACHE_TILES,
        [](const Tile& a, const Tile& b) { return a.used < b.used; });
    free(tile->pixels);
    *tile = Tile();
    tile->zoom = zoom;
    tile->x = x;
    tile->y = y;
  }
  tile->used = ++useCounter;
  if (tile->pixels && tile->expires > time(nullptr)) return tile;
  uint8_t* pixels = static_cast<uint8_t*>(heap_caps_malloc(8192, MALLOC_CAP_SPIRAM));
  if (!pixels) { snprintf(error, size, "Kein PSRAM fuer Kartenkachel"); return nullptr; }
  Response response;
  std::string body;
  bool ok = false, unchanged = false;
  const bool ran = bd_net_run([&]() {
    if (ota_gs_busy()) snprintf(error, size, "Karte wartet auf Sensor-Update");
    else ok = download(*tile, body, response, unchanged, error, size);
  });
  if (!ran) snprintf(error, size, "Karte: Netzwerk beschaeftigt");
  if (ok && !unchanged)
    ok = flat::decodeMapTile(body.data(), body.size(), pixels, error, size);
  if (ok) {
    if (unchanged && !response.hasMaxAge && response.expires < 0)
      response.maxAge = tile->maxAge;
    if (unchanged) free(pixels);
    else { free(tile->pixels); tile->pixels = pixels; }
    const auto now = time(nullptr);
    tile->maxAge = !response.hasMaxAge && response.expires >= 0 ?
        std::max(int64_t(0), response.expires-now) : response.maxAge;
    tile->noStore = response.noStore;
    tile->expires = response.noStore ? 0 : now+std::max(int64_t(0), tile->maxAge-response.age);
    if (!unchanged || response.hasEtag)
      snprintf(tile->etag, sizeof(tile->etag), "%s", response.etag);
    if (!unchanged || response.hasModified)
      snprintf(tile->modified, sizeof(tile->modified), "%s", response.modified);
    if (response.noStore) tile->etag[0] = tile->modified[0] = '\0';
  } else free(pixels);
  vTaskDelay(pdMS_TO_TICKS(1000));
  return ok ? tile : nullptr;
}

void releaseTiles() {
  for (auto& tile : cache) {
    free(tile.pixels);
    tile = Tile();
  }
  useCounter = 0;
}

void runMaps(void*) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  started = true;
  statusText[0] = '\0';
  xSemaphoreGive(mutex);
  uint32_t failedAt = 0;
  uint32_t cacheGeneration = 0;
  bool failed = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    xSemaphoreTake(mutex, portMAX_DELAY);
    const auto view = requested;
    const uint32_t generation = requestGeneration;
    const bool current = front && flat::sameMap(view, ready) &&
        (time(nullptr) < frontExpires || millis()-renderedAt < 60000);
    xSemaphoreGive(mutex);
    if (!view.valid || generation != cacheGeneration) {
      // Only this task owns tile buffers, including during HTTP and PNG decoding.
      releaseTiles();
      cacheGeneration = generation;
      failed = false;
    }
    if (!view.valid || current || (failed && millis()-failedAt < 300000)) continue;
    if (!wifiConnected || time(nullptr) <= 1700000000) continue;
    char error[96] = {};
    uint8_t* output = static_cast<uint8_t*>(
        heap_caps_calloc(flat::MAP_STRIDE, flat::MAP_HEIGHT, MALLOC_CAP_SPIRAM));
    bool ok = output != nullptr;
    if (!ok) snprintf(error, sizeof(error), "Kein PSRAM fuer Kartenansicht");
    const int firstX = int(floor(view.left/256)), firstY = int(floor(view.top/256));
    const int lastX = int(floor((view.left+(view.width-1)*view.step)/256));
    const int lastY = int(floor((view.top+(view.height-1)*view.step)/256));
    bool cancelled = false;
    int64_t expires = INT64_MAX;
    for (int ty = firstY; ok && ty <= lastY; ++ty) {
      if (ty < 0 || ty >= (1 << view.zoom)) continue;
      for (int tx = firstX; ok && tx <= lastX; ++tx) {
        if (!wanted(view, generation)) { cancelled = true; break; }
        Tile* tile = tileFor(view.zoom, tx, ty, error, sizeof(error));
        if (!wanted(view, generation)) { cancelled = true; break; }
        if (!tile) { ok = false; break; }
        expires = std::min(expires, tile->expires);
        for (int y = 0; y < view.height; ++y) {
          const int sy = int(floor(view.top+y*view.step))-ty*256;
          if (sy < 0 || sy >= 256) continue;
          for (int x = 0; x < view.width; ++x) {
            const int sx = int(floor(view.left+x*view.step))-tx*256;
            if (sx >= 0 && sx < 256 && (tile->pixels[sy*32+sx/8] & (0x80 >> (sx & 7))))
              output[y*flat::MAP_STRIDE+x/8] |= 0x80 >> (x & 7);
          }
        }
        if (tile->noStore) { free(tile->pixels); tile->pixels = nullptr; }
      }
      if (cancelled) break;
    }
    xSemaphoreTake(mutex, portMAX_DELAY);
    cancelled = cancelled || generation != requestGeneration || !flat::sameMap(requested, view);
    if (ok && !cancelled) {
      free(front);
      front = output;
      output = nullptr;
      ready = view;
      frontExpires = expires;
      renderedAt = millis();
      statusText[0] = '\0';
    } else if (!ok && !cancelled) snprintf(statusText, sizeof(statusText), "%s", error);
    xSemaphoreGive(mutex);
    free(output);
    if (cancelled) {
      releaseTiles();
      failed = false;
    } else if (!ok) {
      failed = true;
      failedAt = millis();
      ESP_LOGW("maps", "%s; neuer Versuch in 5min", error);
    } else failed = false;
  }
}
}

void mapsBegin() {
  mutex = xSemaphoreCreateMutex();
  if (!mutex || xTaskCreate(runMaps, "maps", 16384, nullptr, 1, nullptr) != pdPASS) {
    snprintf(statusText, sizeof(statusText), "Kein Speicher fuer Kartendienst");
    ESP_LOGE("maps", "%s", statusText);
  }
}

bool mapsLock(flat::Snapshot& snapshot, const flat::Layout&) {
  snapshot.map = flat::MapImage();
  if (!mutex) {
    snprintf(snapshot.map.error, sizeof(snapshot.map.error), "%s", statusText);
    return false;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  flat::MapView next;
  const auto page = flat::displayPage(snapshot);
  if (snapshot.config.enabled && !snapshot.notice.visible) {
    if (page.kind == flat::DisplayPageKind::Favorite) {
      const auto position = flat::favoritePosition(snapshot, page.slots[0]);
      if (position.available) next = flat::favoriteMap(position.lat, position.lon);
    }
  }
  if (!flat::sameMap(requested, next)) {
    if (!next.valid && requested.valid) ++requestGeneration;
    requested = next;
    free(front);
    front = nullptr;
    ready = flat::MapView();
    frontExpires = 0;
    renderedAt = 0;
    if (started) statusText[0] = '\0';
  }
  if (front && requested.valid && flat::sameMap(requested, ready)) {
    snapshot.map.pixels = front;
    snapshot.map.view = ready;
  }
  const char* error = !started ? statusText :
      !requested.valid ? "Fuer diese Position kein Kartenausschnitt" :
      !wifiConnected ? "Karte: keine Internetverbindung" :
      time(nullptr) <= 1700000000 ? "Karte wartet auf NTP-Uhrzeit" :
      statusText[0] ? statusText : !snapshot.map.pixels ? "Karte wird geladen" : "";
  snprintf(snapshot.map.error, sizeof(snapshot.map.error), "%s", error);
  return true;
}

void mapsUnlock() { xSemaphoreGive(mutex); }
