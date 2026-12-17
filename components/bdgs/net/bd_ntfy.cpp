#include "bd_ntfy.h"

#include <Preferences.h>
#include <algorithm>
#include <atomic>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "bd_state.h"
#include "bd_net.h"
#include "bd_web.h"
#include "sites.h"
#include "display_model.h"
#include "esp_heap_caps.h"
#include "ota_gs.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace {
struct Config {
  uint32_t version = 1;
  bool enabled = false;
  char server[193] = "https://ntfy.sh";
  char topic[65] = {};
  char token[161] = {};
};
Config config;
flat::Notice notice;
SemaphoreHandle_t mutex = nullptr;
std::atomic<bool> ready{false};
uint32_t revision = 1;
char connection[100] = "ntfy startet";
char replyState[100] = {};
constexpr const char* REPLY_TAG = "breezegs-reply";
// Latest favourite sightings from the display publisher.
flat::FavoriteSightings sightings;
portMUX_TYPE sightingsMux = portMUX_INITIALIZER_UNLOCKED;
// A report or favourite command waits at most this long for its answer.
constexpr int64_t COMMAND_MAX_AGE_SECONDS = 900;
struct Command {
  flat::NoticeCommand command;
  int64_t sent;
};

uint64_t clockMs() { return static_cast<uint64_t>(esp_timer_get_time())/1000; }

void status(const char* text, bool reply = false) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  snprintf(reply ? replyState : connection, 100, "%s", text);
  xSemaphoreGive(mutex);
}

bool validToken(const char* token) {
  if (strlen(token) > 160) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(token); *p; ++p)
    if (*p < 33 || *p > 126) return false;
  return true;
}

bool current(uint32_t value) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const bool same = revision == value && config.enabled;
  xSemaphoreGive(mutex);
  return same;
}

esp_http_client_handle_t clientFor(const Config& settings, const std::string& url) {
  esp_http_client_config_t options = {};
  options.url = url.c_str();
  options.crt_bundle_attach = esp_crt_bundle_attach;
  options.timeout_ms = 5000;
  options.buffer_size = options.buffer_size_tx = 1024;
  options.disable_auto_redirect = true;
  auto client = esp_http_client_init(&options);
  if (client && settings.token[0]) {
    const std::string auth = std::string("Bearer ")+settings.token;
    if (esp_http_client_set_header(client, "Authorization", auth.c_str()) != ESP_OK) {
      esp_http_client_cleanup(client);
      return nullptr;
    }
  }
  return client;
}

bool publish(const Config& settings, const std::string& message,
             const char* title = "Bodenstation: Antwort") {
  JsonDocument response;
  response["topic"] = settings.topic;
  response["title"] = title;
  response["message"] = message;
  response["tags"].to<JsonArray>().add(REPLY_TAG);
  std::string body;
  serializeJson(response, body);
  const std::string url = std::string(settings.server)+"/";
  auto client = clientFor(settings, url);
  int http = 0;
  if (client) {
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    const esp_err_t opened = esp_http_client_open(client, body.size());
    size_t written = 0;
    while (opened == ESP_OK && written < body.size()) {
      const int count = esp_http_client_write(client, body.data()+written, body.size()-written);
      if (count <= 0) break;
      written += count;
    }
    if (opened == ESP_OK && written == body.size() &&
        esp_http_client_fetch_headers(client) >= 0)
      http = esp_http_client_get_status_code(client);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
  }
  if (http >= 200 && http < 300) {
    status("Rueckmeldung gesendet", true);
    return true;
  }
  char error[100];
  snprintf(error, sizeof(error), "Rueckmeldung fehlgeschlagen (HTTP %d)", http);
  status(error, true);
  ESP_LOGE("ntfy", "%s", error);
  return false;
}

// Asks the server, without the stored token, whether anybody may read the
// topic. Only the HTTP status is used; see flat::topicProtection().
flat::TopicProtection checkProtection(const Config& settings) {
  const std::string url = std::string(settings.server)+"/"+settings.topic+"/auth";
  Config anonymous = settings;
  anonymous.token[0] = '\0';
  auto client = clientFor(anonymous, url);
  int http = 0;
  if (client) {
    if (esp_http_client_open(client, 0) == ESP_OK && esp_http_client_fetch_headers(client) >= 0)
      http = esp_http_client_get_status_code(client);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
  }
  return flat::topicProtection(http, settings.token[0] != '\0');
}

bool validId(const char* id) {
  if (!id || !*id || strlen(id) > 64) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(id); *p; ++p)
    if (!isalnum(*p) && *p != '_' && *p != '-') return false;
  return true;
}

void event(uint32_t generation, const std::string& line,
           time_t baseline, std::string& cursor, std::string (&recent)[32], unsigned& index,
           std::vector<std::string>& replies, std::vector<Command>& commands) {
  JsonDocument document;
  if (deserializeJson(document, line) || !document.is<JsonObject>()) {
    ESP_LOGW("ntfy", "Invalid ntfy event");
    status("Ungueltige ntfy-Antwort");
    return;
  }
  if (strcmp(document["event"] | "", "message") || !current(generation)) return;
  const char* id = document["id"] | "";
  if (!validId(id)) { status("Ungueltige ntfy-Nachrichten-ID"); return; }
  cursor = id;
  const int64_t sent = document["time"] | int64_t(0);
  if (sent < baseline) return;
  for (const auto& seen : recent) if (seen == id) return;
  recent[index++ % 32] = id;
  for (JsonVariantConst tag : document["tags"].as<JsonArrayConst>())
    if (strcmp(tag | "", REPLY_TAG) == 0) return;
  if (!document["message"].is<const char*>()) {
    replies.emplace_back("Keine Textnachricht erhalten. Sende Hilfe.");
    return;
  }
  const JsonString text = document["message"].as<JsonString>();
  const flat::ParsedNotice parsed = flat::parseNotice(std::string(text.c_str(), text.size()));
  if (parsed.command == flat::NoticeCommand::Help) {
    replies.emplace_back(flat::ntfyHelp());
    return;
  }
  if (parsed.command == flat::NoticeCommand::Invalid) {
    replies.push_back(parsed.error);
    return;
  }
  if (parsed.command != flat::NoticeCommand::Message &&
      parsed.command != flat::NoticeCommand::Stop) {
    // Answered by the ntfy task after this poll; the display stays as it is.
    commands.push_back({parsed.command, sent});
    return;
  }
  const uint64_t ageMs = static_cast<uint64_t>(std::max<int64_t>(0, time(nullptr)-sent))*1000;
  if (parsed.command == flat::NoticeCommand::Message && ageMs >= parsed.durationMs) {
    replies.emplace_back("Nachricht ist bereits abgelaufen und wird nicht angezeigt.");
    return;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (revision != generation || !config.enabled) {
    xSemaphoreGive(mutex);
    return;
  }
  ++notice.revision;
  notice.durationMs = parsed.command == flat::NoticeCommand::Stop ? 0 : parsed.durationMs-ageMs;
  notice.startedMs = clockMs();
  notice.alternate = parsed.alternate;
  snprintf(notice.text, sizeof(notice.text), "%s", parsed.text.c_str());
  xSemaphoreGive(mutex);
  replies.emplace_back(parsed.command == flat::NoticeCommand::Stop ?
      "Stopp erhalten. Die normale Ansicht wird fortgesetzt." :
      "Nachricht erhalten, wird ausgefuehrt.");
}

bool poll(const Config& settings, uint32_t generation, time_t baseline,
          std::string& cursor, std::string (&recent)[32], unsigned& index,
          std::vector<Command>& commands) {
  const std::string since = cursor.empty() ? std::to_string(baseline) : cursor;
  const std::string url = std::string(settings.server)+"/"+settings.topic+"/json?poll=1&since="+since;
  auto client = clientFor(settings, url);
  if (!client) { status("Kein Speicher fuer ntfy-HTTPS"); return false; }
  const esp_err_t opened = esp_http_client_open(client, 0);
  bool ok = false;
  std::vector<std::string> replies;
  if (opened == ESP_OK && esp_http_client_fetch_headers(client) >= 0 &&
      esp_http_client_get_status_code(client) == 200) {
    status("ntfy verbunden");
    char buffer[512];
    std::string line;
    bool oversized = false, tooLarge = false;
    int count = 0;
    const uint64_t started = clockMs();
    do {
      count = esp_http_client_read(client, buffer, sizeof(buffer));
      for (int i = 0; i < count && replies.size()+commands.size() < 8; ++i) {
        if (buffer[i] == '\n') {
          if (!oversized && !line.empty())
            event(generation, line, baseline, cursor, recent, index, replies, commands);
          line.clear();
          oversized = false;
        } else if (line.size() < 8192) line += buffer[i];
        else { oversized = tooLarge = true; }
      }
    } while (count > 0 && replies.size()+commands.size() < 8 && current(generation) &&
             clockMs()-started < 30000);
    if (!oversized && !line.empty() && current(generation))
      event(generation, line, baseline, cursor, recent, index, replies, commands);
    ok = count >= 0 && (replies.size()+commands.size() >= 8 ||
        esp_http_client_is_complete_data_received(client)) && !tooLarge;
    if (!ok) {
      status(tooLarge ? "ntfy-Ereignis zu gross" : "ntfy-Abruf unvollstaendig");
      ESP_LOGW("ntfy", "Incomplete or oversized ntfy response");
    }
  } else {
    char error[100];
    snprintf(error, sizeof(error), "ntfy: HTTP %d / %s",
             esp_http_client_get_status_code(client), esp_err_to_name(opened));
    status(error);
    ESP_LOGW("ntfy", "%s", error);
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  for (const auto& reply : replies) {
    if (!current(generation)) break;
    publish(settings, reply);
  }
  return ok;
}

// One message per net-task turn, so pilot forwarding and other fetches get
// their turn between the parts of a long answer.
bool send(const Config& settings, uint32_t generation, const std::vector<std::string>& blocks,
          const char* title) {
  const std::vector<std::string> parts = flat::ntfyParts(blocks);
  bool all = true;
  for (const std::string& part : parts) {
    if (!current(generation)) return false;
    bool sent = false;
    for (int attempt = 0; attempt < 2 && !sent && current(generation); ++attempt) {
      if (attempt) vTaskDelay(pdMS_TO_TICKS(3000));
      bd_net_run([&]() { if (!ota_gs_busy()) sent = publish(settings, part, title); });
    }
    if (!sent) {
      // Never continue a numbered answer with a gap in it.
      status("Antwort unvollstaendig gesendet (Netzwerk)", true);
      all = false;
      break;
    }
  }
  return all;
}

void sitesCommand(const Config& settings, uint32_t generation, int day) {
  std::vector<std::string> blocks;
  if (heap_caps_get_free_size(MALLOC_CAP_DEFAULT) < 256*1024) {
    blocks.emplace_back("Fluggel\xC3\xA4nde: Zu wenig freier Speicher f\xC3\xBCr die Auswertung. "
                        "Bitte sp\xC3\xA4ter erneut senden.");
  } else {
    settings_lock();
    const double latitude = ::settings.latitude, longitude = ::settings.longitude;
    settings_unlock();
    const bool stationValid = isRequiredSetupComplete() &&
        flat::validPosition(latitude, longitude);
    if (!sitesReportBlocks(latitude, longitude, stationValid, day, blocks)) {
      blocks.clear();
      blocks.emplace_back("Fluggel\xC3\xA4nde: Die Gel\xC3\xA4ndedaten sind gerade nicht verf\xC3\xBCgbar. "
                          "Bitte sp\xC3\xA4ter erneut senden.");
    }
  }
  send(settings, generation, blocks, day ? "Bodenstation: Fluggel\xC3\xA4nde morgen"
                                         : "Bodenstation: Fluggel\xC3\xA4nde heute");
}

void runNtfy(void*) {
  uint32_t generation = 0;
  std::string cursor, recent[32];
  unsigned index = 0;
  time_t baseline = 0;
  static flat::FavoriteNotifier favorites;
  static flat::FavoriteSightings seen;
  for (;;) {
    Config settings;
    xSemaphoreTake(mutex, portMAX_DELAY);
    settings = config;
    const uint32_t value = revision;
    xSemaphoreGive(mutex);
    if (!settings.enabled || value != generation) favorites.reset();
    if (!settings.enabled) status("ntfy ausgeschaltet");
    else if (!wifiConnected) status("ntfy wartet auf WLAN");
    else if (time(nullptr) < 1700000000) status("ntfy wartet auf Uhrzeit");
    else {
      if (value != generation) {
        generation = value;
        baseline = time(nullptr);
        cursor.clear();
        for (auto& id : recent) id.clear();
        // Saving the ntfy settings ends the favourite watch: the topic may be another one.
        favorites.reset();
      }
      bool ok = false;
      std::vector<Command> commands;
      const bool ran = bd_net_run([&]() {
        if (ota_gs_busy()) {
          status("ntfy wartet auf Sensor-Update");
          return;
        }
        ok = poll(settings, generation, baseline, cursor, recent, index, commands);
      });
      if (!ran) status("ntfy: Netzwerk beschaeftigt");
      // Each kind of command is answered once per poll, however often it came.
      bool today = false, tomorrow = false;
      for (const Command& command : commands) {
        if (!current(generation)) break;
        if (time(nullptr)-command.sent > COMMAND_MAX_AGE_SECONDS) {
          send(settings, generation, {"Befehl ist \xC3\xA4lter als 15 Minuten und wird nicht mehr "
                                      "ausgef\xC3\xBChrt. Bitte erneut senden."},
               "Bodenstation: Antwort");
          continue;
        }
        if (command.command == flat::NoticeCommand::SitesToday) today = true;
        else if (command.command == flat::NoticeCommand::SitesTomorrow) tomorrow = true;
        else if (command.command == flat::NoticeCommand::FavoritesInform) favorites.inform();
        else if (command.command == flat::NoticeCommand::FavoritesStop) {
          std::vector<std::string> answer;
          favorites.stop(answer);
          send(settings, generation, answer, "Bodenstation: Favoriten");
        }
      }
      if (today && current(generation)) sitesCommand(settings, generation, 0);
      if (tomorrow && current(generation)) sitesCommand(settings, generation, 1);
      if (current(generation) && favorites.protectionCheckDue(clockMs())) {
        flat::TopicProtection protection = flat::TopicProtection::Unverified;
        bd_net_run([&]() { if (!ota_gs_busy()) protection = checkProtection(settings); });
        favorites.protectionResult(protection, clockMs());
      }
      if (current(generation)) {
        portENTER_CRITICAL(&sightingsMux);
        seen = sightings;
        portEXIT_CRITICAL(&sightingsMux);
        std::vector<std::string> messages;
        favorites.step(seen, clockMs(), messages);
        if (!messages.empty()) send(settings, generation, messages, "Bodenstation: Favoriten");
      }
      for (int i = 0; i < (ok ? 5 : 15) && current(generation); ++i)
        vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
}

void ntfyBegin(bool resetSettings) {
  mutex = xSemaphoreCreateMutex();
  if (!mutex) { ESP_LOGE("ntfy", "Cannot allocate mutex"); return; }
  Preferences storage;
  if (!storage.begin("flat_ntfy", false)) {
    status("ntfy-Einstellungen nicht verfuegbar");
    ESP_LOGE("ntfy", "Cannot open settings");
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) ESP_LOGE("ntfy", "Cannot reset settings");
  } else if (storage.isKey("config")) {
    Config saved;
    const bool loaded = storage.getBytesLength("config") == sizeof(saved) &&
        storage.getBytes("config", &saved, sizeof(saved)) == sizeof(saved);
    saved.server[192] = saved.topic[64] = saved.token[160] = '\0';
    if (loaded && saved.version == 1 && flat::validNtfyServer(saved.server) &&
        (!saved.topic[0] || flat::validNtfyTopic(saved.topic)) && validToken(saved.token) &&
        (!saved.enabled || saved.topic[0])) config = saved;
    else ESP_LOGE("ntfy", "Invalid stored configuration; ntfy remains disabled");
  }
  storage.end();
  if (xTaskCreate(runNtfy, "ntfy", 10240, nullptr, 1, nullptr) != pdPASS) {
    status("ntfy-Task konnte nicht gestartet werden");
    ESP_LOGE("ntfy", "Cannot start task");
  } else ready = true;
}

void ntfyReadSettings(JsonDocument& response, bool includeSecret) {
  if (!mutex) { response["ntfyStatus"] = "ntfy nicht verfuegbar"; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  response["ntfyEnabled"] = config.enabled;
  response["ntfyServer"] = config.server;
  response["ntfyTopic"] = config.topic;
  response["ntfyTokenSet"] = config.token[0] != '\0';
  if (includeSecret) response["ntfyToken"] = config.token;
  xSemaphoreGive(mutex);
  response["ntfyStatus"] = ntfyStatus();
}

bool ntfySaveSettings(JsonVariantConst request, String& error) {
  if (!mutex || !ready) { error = "ntfy-Dienst nicht verfuegbar"; return false; }
  const char* server = request["ntfyServer"], *topic = request["ntfyTopic"];
  const char* token = request["ntfyToken"];
  if (!request["ntfyEnabled"].is<bool>() || !request["ntfyClearToken"].is<bool>() ||
      !server || !topic || !token || !flat::validNtfyServer(server) ||
      (*topic && !flat::validNtfyTopic(topic)) || !validToken(token) ||
      (request["ntfyEnabled"].as<bool>() && !*topic)) {
    error = "ntfy: HTTPS-Server, Thema (1-64 Zeichen) und Token pruefen.";
    return false;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  Config next = config;
  next.enabled = request["ntfyEnabled"];
  snprintf(next.server, sizeof(next.server), "%s", server);
  snprintf(next.topic, sizeof(next.topic), "%s", topic);
  if (request["ntfyClearToken"].as<bool>()) next.token[0] = '\0';
  if (*token) snprintf(next.token, sizeof(next.token), "%s", token);
  Preferences storage;
  const bool opened = storage.begin("flat_ntfy", false);
  const bool saved = opened && storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    config = next;
    ++revision;
    notice.durationMs = 0;
    ++notice.revision;
    replyState[0] = '\0';
  }
  xSemaphoreGive(mutex);
  if (!saved) error = "ntfy-Einstellungen konnten nicht gespeichert werden.";
  return saved;
}

String ntfyStatus() {
  if (!mutex) return "ntfy nicht verfuegbar";
  char text[204];
  xSemaphoreTake(mutex, portMAX_DELAY);
  snprintf(text, sizeof(text), "%s%s%s", connection, replyState[0] ? "; " : "", replyState);
  xSemaphoreGive(mutex);
  return text;
}

uint32_t ntfyDisplayState() {
  if (!mutex) return 0;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t state = notice.revision*2+(flat::noticeVisible(notice, clockMs()) ? 1 : 0);
  xSemaphoreGive(mutex);
  return state;
}

void ntfyReadNotice(flat::Notice& output) {
  if (!mutex) { output = flat::Notice(); return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  output = notice;
  output.visible = flat::noticeVisible(notice, clockMs());
  xSemaphoreGive(mutex);
}

void ntfyFavoriteSightings(const flat::FavoriteSightings& latest) {
  portENTER_CRITICAL(&sightingsMux);
  sightings = latest;
  portEXIT_CRITICAL(&sightingsMux);
}
