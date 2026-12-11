#include "sites.h"

#include <Preferences.h>
#include <algorithm>
#include <ctype.h>
#include <new>
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {

constexpr int NEARBY_PAGE = 40;   // settings list entries per request
constexpr int SEARCH_LIMIT = 20;  // favorite search results per request

struct SitesState {
  flat::SitesSelection selection;
  uint32_t revision = 0;  // bumped on every saved change
  // Cached 3-day view. Rebuilt only when the selection, the station position
  // or the weather-relevant forecast fingerprint changes - a re-fetch with
  // identical wind data reuses the cache, there is no fixed rescan schedule
  // and never a per-frame database scan.
  bool cacheValid = false;
  uint32_t cacheRevision = 0;
  double cacheLat = 0, cacheLon = 0;
  bool cacheStation = false;
  uint32_t cacheFingerprint = 0;
  flat::SitesView view;
};
SitesState* state = nullptr;
SemaphoreHandle_t mutex = nullptr;

bool validSelection(flat::SitesSelection& config) {
  if (config.version != 1 || config.radiusKm < flat::SITES_RADIUS_MIN ||
      config.radiusKm > flat::SITES_RADIUS_MAX ||
      config.checkedCount > flat::SITES_MAX_CHECKED ||
      config.favoriteCount > flat::SITES_MAX_FAVORITES) return false;
  if (config.limitsConfigured &&
      !flat::validSiteLimits(config.minWind, config.maxWind, config.maxGust)) return false;
  return true;
}

// Collects IDs from a JSON array: deduped and bounded. Unknown IDs are a hard
// error so typed text or stale backups can never create phantom sites; a
// backup from a newer database must be re-selected via the search.
bool readIdList(JsonVariantConst value, const char* field, uint32_t* output,
                uint16_t& count, int capacity, char* error, size_t errorSize) {
  count = 0;
  if (value.isNull()) return true;  // absent field keeps the empty default
  JsonArrayConst list = value.as<JsonArrayConst>();
  if (list.isNull()) {
    snprintf(error, errorSize, "Fluggelaende: %s muss eine Liste von IDs sein.", field);
    return false;
  }
  for (JsonVariantConst entry : list) {
    if (!entry.is<uint32_t>()) {
      snprintf(error, errorSize, "Fluggelaende: %s enthaelt eine ungueltige ID.", field);
      return false;
    }
    const uint32_t id = entry.as<uint32_t>();
    if (flat::siteIndexById(id) < 0) {
      // Only real database sites can be watched; nothing phantom is saved.
      snprintf(error, errorSize,
               "Fluggelaende: unbekannte Gelaende-ID in %s - bitte ueber die Suche auswaehlen.",
               field);
      return false;
    }
    bool known = false;
    for (int i = 0; i < count && !known; ++i) known = output[i] == id;
    if (known) continue;
    if (count >= capacity) {
      snprintf(error, errorSize, "Fluggelaende: zu viele Eintraege in %s (max. %d).",
               field, capacity);
      return false;
    }
    output[count++] = id;
  }
  return true;
}

struct Candidate { float km; int index; };

// Lowercases ASCII and folds German letters so Müller finds Mueller and the
// other way round: a-umlaut and "ae" both become "ae"; stored names stay as
// they are. Other UTF-8 bytes pass through unchanged.
void foldName(const char* input, char* output, size_t capacity) {
  size_t used = 0;
  const auto put = [&](const char* text) {
    while (*text && used + 1 < capacity) output[used++] = *text++;
  };
  for (const unsigned char* c = reinterpret_cast<const unsigned char*>(input); *c;) {
    if (*c == 0xC3 && c[1]) {
      const unsigned char next = c[1];
      c += 2;
      if (next == 0xA4 || next == 0x84) put("ae");        // ä Ä
      else if (next == 0xB6 || next == 0x96) put("oe");   // ö Ö
      else if (next == 0xBC || next == 0x9C) put("ue");   // ü Ü
      else if (next == 0x9F) put("ss");                   // ß
      else if (used + 2 < capacity) { output[used++] = char(0xC3); output[used++] = char(next); }
      continue;
    }
    const char lower[2] = {char(tolower(*c)), '\0'};
    put(lower);
    ++c;
  }
  output[used] = '\0';
}

bool candidateBefore(const Candidate& a, const Candidate& b) {
  if (a.km != b.km) return a.km < b.km;
  const int names = strcmp(flat::kSiteDb[a.index].name, flat::kSiteDb[b.index].name);
  if (names) return names < 0;
  return flat::kSiteDb[a.index].id < flat::kSiteDb[b.index].id;
}

bool selectionHas(const uint32_t* list, int count, uint32_t id) {
  for (int i = 0; i < count; ++i)
    if (list[i] == id) return true;
  return false;
}

void describeSite(JsonObject entry, const flat::SiteRecord& site, float km, bool withKm,
                  const flat::SitesSelection& selection) {
  entry["id"] = site.id;
  entry["name"] = site.name;  // flash string, UTF-8
  entry["kind"] = flat::siteKindText(site.kind);
  char directions[64];
  flat::siteDirectionsText(site.directions, directions, sizeof(directions));
  entry["dir"] = directions;
  // Coordinates distinguish same-named sites; four decimals are enough.
  entry["lat"] = int(site.latE6 / 100) / 10000.0;
  entry["lon"] = int(site.lonE6 / 100) / 10000.0;
  if (withKm) entry["km"] = int(km * 10 + 0.5f) / 10.0;
  entry["checked"] = selectionHas(selection.checked, selection.checkedCount, site.id);
  entry["favorite"] = selectionHas(selection.favorites, selection.favoriteCount, site.id);
}

// Bounded PSRAM scratch for one request; freed before returning.
Candidate* scratch(int count) {
  return static_cast<Candidate*>(
      heap_caps_malloc(sizeof(Candidate) * size_t(count), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
}

}  // namespace

void sitesBegin(bool resetSettings) {
  mutex = xSemaphoreCreateMutex();
  void* memory = mutex ? heap_caps_malloc(sizeof(SitesState),
                                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr;
  if (!memory) {
    ESP_LOGE("sites", "No mutex / PSRAM for launch sites; feature unavailable");
    return;
  }
  SitesState* created = new(memory) SitesState();
  Preferences storage;
  if (!storage.begin("flat_sites", false)) {
    ESP_LOGE("sites", "Cannot open settings; launch sites unavailable");
    heap_caps_free(memory);
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) ESP_LOGE("sites", "Cannot reset settings");
  } else if (storage.isKey("config")) {
    flat::SitesSelection saved;
    if (storage.getBytesLength("config") == sizeof(saved) &&
        storage.getBytes("config", &saved, sizeof(saved)) == sizeof(saved) &&
        validSelection(saved))
      created->selection = saved;
    else ESP_LOGE("sites", "Invalid stored configuration; defaults active (nothing watched)");
  }
  storage.end();
  state = created;
  ESP_LOGI("sites", "Launch sites: %d in flash (%s), %u bytes state in PSRAM",
           flat::kSiteDbCount, flat::kSiteDbSource, unsigned(sizeof(SitesState)));
}

void sitesRead(flat::SitesView& view, double latitude, double longitude,
               bool stationValid, const flat::Forecast& forecast) {
  if (!state) { view = flat::SitesView(); return; }
  // Never stall the snapshot publisher: on contention the page shows later.
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  const uint32_t fingerprint = flat::sitesForecastFingerprint(forecast);
  const bool fresh = state->cacheValid && state->cacheRevision == state->revision &&
      state->cacheLat == latitude && state->cacheLon == longitude &&
      state->cacheStation == stationValid &&
      state->cacheFingerprint == fingerprint;
  if (!fresh) {
    flat::sitesCompute(state->view, state->selection, stationValid, latitude, longitude,
                       forecast);
    state->cacheValid = true;
    state->cacheRevision = state->revision;
    state->cacheLat = latitude;
    state->cacheLon = longitude;
    state->cacheStation = stationValid;
    state->cacheFingerprint = fingerprint;
  }
  // The "Stand" time stays truthful even when identical re-fetched weather
  // reuses the cached proposals.
  state->view.forecastFetchedAt = forecast.fetchedAt;
  view = state->view;
  xSemaphoreGive(mutex);
}

void sitesReadStatus(JsonDocument& response) {
  if (!state) { response["sitesStatus"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)"; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  char text[160];
  snprintf(text, sizeof(text),
           "%d Gelaende in der Datenbank. %u im Umkreis angehakt, %u Favoriten. %s",
           flat::kSiteDbCount, unsigned(state->selection.checkedCount),
           unsigned(state->selection.favoriteCount),
           state->selection.limitsConfigured ? "Windgrenzen gesetzt."
                                             : "Windgrenzen noch nicht gesetzt.");
  response["sitesStatus"] = text;
  xSemaphoreGive(mutex);
}

void sitesReadSettings(JsonDocument& response, double latitude, double longitude,
                       bool stationValid) {
  sitesReadStatus(response);
  // Without the service nothing is reported: a backup must not claim "nothing watched".
  if (!state) return;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const flat::SitesSelection& config = state->selection;
  response["sitesEnabled"] = config.enabled;
  response["sitesRadius"] = config.radiusKm;
  response["sitesLimitsConfigured"] = config.limitsConfigured;
  // Always present so backups stay complete; a restore only applies them
  // when sitesLimitsConfigured says the user had entered limits.
  response["sitesMinWind"] = config.minWind;
  response["sitesMaxWind"] = config.maxWind;
  response["sitesMaxGust"] = config.maxGust;
  JsonArray checked = response["sitesChecked"].to<JsonArray>();
  for (int i = 0; i < config.checkedCount; ++i) checked.add(config.checked[i]);
  JsonArray favorites = response["sitesFavorites"].to<JsonArray>();
  for (int i = 0; i < config.favoriteCount; ++i) favorites.add(config.favorites[i]);
  // Resolved entries, nearest first, so the settings page can show names and
  // distances without loading the whole database.
  const auto emit = [&](const char* key, const uint32_t* ids, int count) {
    Candidate list[flat::SITES_MAX_CHECKED];
    int found = 0;
    for (int i = 0; i < count && i < flat::SITES_MAX_CHECKED; ++i) {
      const int index = flat::siteIndexById(ids[i]);
      if (index < 0) continue;
      list[found].index = index;
      list[found].km = stationValid
          ? flat::siteDistanceKm(latitude, longitude, flat::kSiteDb[index].latE6 / 1e6,
                                 flat::kSiteDb[index].lonE6 / 1e6)
          : 0;
      ++found;
    }
    std::sort(list, list + found, candidateBefore);
    JsonArray entries = response[key].to<JsonArray>();
    for (int i = 0; i < found; ++i)
      describeSite(entries.add<JsonObject>(), flat::kSiteDb[list[i].index], list[i].km,
                   stationValid, config);
  };
  emit("sitesCheckedInfo", config.checked, config.checkedCount);
  emit("sitesFavoritesInfo", config.favorites, config.favoriteCount);
  xSemaphoreGive(mutex);
}

bool sitesSaveSettings(JsonVariantConst request, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (!state) return fail("Fluggelaende nicht verfuegbar (PSRAM / NVS).");
  flat::SitesSelection next;
  const JsonVariantConst enabled = request["sitesEnabled"];
  if (!enabled.is<bool>()) return fail("Fluggelaende: Anzeige an/aus fehlt.");
  next.enabled = enabled.as<bool>();
  const JsonVariantConst radius = request["sitesRadius"];
  if (!radius.is<int>() || radius.as<int>() < flat::SITES_RADIUS_MIN ||
      radius.as<int>() > flat::SITES_RADIUS_MAX)
    return fail("Fluggelaende: Umkreis 5 bis 100 km angeben.");
  next.radiusKm = uint8_t(radius.as<int>());
  if (!readIdList(request["sitesChecked"], "sitesChecked", next.checked, next.checkedCount,
                  flat::SITES_MAX_CHECKED, error, errorSize) ||
      !readIdList(request["sitesFavorites"], "sitesFavorites", next.favorites,
                  next.favoriteCount, flat::SITES_MAX_FAVORITES, error, errorSize))
    return false;
  const JsonVariantConst minWind = request["sitesMinWind"], maxWind = request["sitesMaxWind"],
      maxGust = request["sitesMaxGust"];
  const int provided = int(!minWind.isNull()) + int(!maxWind.isNull()) + int(!maxGust.isNull());
  if (provided == 3) {
    if (!minWind.is<float>() || !maxWind.is<float>() || !maxGust.is<float>() ||
        !flat::validSiteLimits(minWind.as<float>(), maxWind.as<float>(), maxGust.as<float>()))
      return fail("Fluggelaende: Windgrenzen in km/h angeben (0 bis 300, Minimum <= Maximum).");
    next.limitsConfigured = true;
    next.minWind = minWind.as<float>();
    next.maxWind = maxWind.as<float>();
    next.maxGust = maxGust.as<float>();
  } else if (provided != 0) {
    return fail("Fluggelaende: bitte alle drei Windgrenzen zusammen angeben.");
  }
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(2000)) != pdTRUE)
    return fail("Fluggelaende beschaeftigt. Bitte erneut speichern.");
  if (provided == 0 && state->selection.limitsConfigured) {
    // An older backup without the limit fields keeps the stored limits.
    next.limitsConfigured = true;
    next.minWind = state->selection.minWind;
    next.maxWind = state->selection.maxWind;
    next.maxGust = state->selection.maxGust;
  }
  Preferences storage;
  const bool opened = storage.begin("flat_sites", false);
  const bool saved = opened && storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    state->selection = next;
    ++state->revision;  // invalidates the cached view promptly
  }
  xSemaphoreGive(mutex);
  return saved || fail("Fluggelaende-Einstellungen konnten nicht in NVS gespeichert werden.");
}

void sitesNearby(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid) {
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  if (!stationValid) {
    response["sitesError"] = "Stationskoordinaten fehlen; bitte zuerst Position setzen.";
    return;
  }
  Candidate* list = scratch(flat::kSiteDbCount);
  if (!list) { response["sitesError"] = "Kein PSRAM fuer die Gelaendeliste."; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  const float radius = float(state->selection.radiusKm);
  int count = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    const float km = flat::siteDistanceKm(latitude, longitude, flat::kSiteDb[i].latE6 / 1e6,
                                          flat::kSiteDb[i].lonE6 / 1e6);
    if (km > radius) continue;
    list[count].km = km;
    list[count].index = i;
    ++count;
  }
  std::sort(list, list + count, candidateBefore);
  int offset = request["offset"].is<int>() ? request["offset"].as<int>() : 0;
  offset = std::max(0, std::min(offset, count));
  response["sitesTotal"] = count;
  response["sitesOffset"] = offset;
  response["sitesRadius"] = state->selection.radiusKm;
  JsonArray entries = response["sitesList"].to<JsonArray>();
  for (int i = offset; i < count && i < offset + NEARBY_PAGE; ++i)
    describeSite(entries.add<JsonObject>(), flat::kSiteDb[list[i].index], list[i].km, true,
                 state->selection);
  xSemaphoreGive(mutex);
  heap_caps_free(list);
}

void sitesSearch(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid) {
  if (!state) { response["sitesError"] = "Fluggelaende nicht verfuegbar (PSRAM / NVS)."; return; }
  const char* query = request["query"].is<const char*>() ? request["query"].as<const char*>() : "";
  char needle[64];
  foldName(query, needle, sizeof(needle));
  if (strlen(needle) < 2) {
    response["sitesError"] = "Suche: mindestens zwei Zeichen eingeben.";
    return;
  }
  Candidate* list = scratch(flat::kSiteDbCount);
  if (!list) { response["sitesError"] = "Kein PSRAM fuer die Suche."; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  int count = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    char hay[128];
    foldName(flat::kSiteDb[i].name, hay, sizeof(hay));
    if (!strstr(hay, needle)) continue;  // partial, case- and umlaut-tolerant
    list[count].km = stationValid
        ? flat::siteDistanceKm(latitude, longitude, flat::kSiteDb[i].latE6 / 1e6,
                               flat::kSiteDb[i].lonE6 / 1e6)
        : 0;
    list[count].index = i;
    ++count;
  }
  std::sort(list, list + count, candidateBefore);
  response["sitesTotal"] = count;
  JsonArray entries = response["sitesList"].to<JsonArray>();
  for (int i = 0; i < count && i < SEARCH_LIMIT; ++i)
    describeSite(entries.add<JsonObject>(), flat::kSiteDb[list[i].index], list[i].km,
                 stationValid, state->selection);
  xSemaphoreGive(mutex);
  heap_caps_free(list);
}
