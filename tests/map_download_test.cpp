#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>

using esp_err_t = int;
constexpr int ESP_OK = 0, HTTP_EVENT_ON_HEADER = 1, MALLOC_CAP_SPIRAM = 0;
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
static std::map<std::string, std::string> headers, sent;
static int64_t esp_timer_get_time() { return clockUs; }
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t) { return "ESP_OK"; }
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  assert(options->crt_bundle_attach && options->disable_auto_redirect);
  assert(options->timeout_ms == 7000);
  assert(std::string(options->url) == "https://tile.openstreetmap.org/13/4/5.png");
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
static void* heap_caps_malloc(size_t size, int) { return malloc(size); }
static bool ota_gs_busy() { return false; }
template<class F> static bool bd_net_run(F function) { function(); return true; }
static unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
static void vTaskDelay(unsigned) {}
namespace flat {
static bool decodeMapTile(const void*, size_t, uint8_t* output, char*, size_t) {
  memset(output, 0, 8192);
  return true;
}
}

#include "map_download.inc"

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
  for (auto& entry : cache) free(entry.pixels);
}
