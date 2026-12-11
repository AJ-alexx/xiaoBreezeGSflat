// Host test of the launch-site runtime (sites.cpp): persistence, the save
// validation, the nearby/search handlers and the cached 3-day view - all on
// the real generated database. The firmware services are header stubs the
// test harness provides (see tests/test_sites.py).
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

#include "esp_heap_caps.h"
#include "sites.h"

int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> psramAllocations;
size_t psramLive = 0, psramPeak = 0, psramLargest = 0;
std::map<std::string, std::string> nvsStore;
bool nvsOpenable = true;

namespace {

// Zugspitze region; the database is Germany-wide, so plenty of sites around.
const double LAT = 47.5, LON = 11.0;

float km(int index) {
  return flat::siteDistanceKm(LAT, LON, flat::kSiteDb[index].latE6 / 1e6,
                              flat::kSiteDb[index].lonE6 / 1e6);
}

uint32_t unknownId() {
  for (uint32_t candidate = 1;; ++candidate)
    if (flat::siteIndexById(candidate) < 0) return candidate;
}

void checkDatabase() {
  assert(flat::kSiteDbCount == 982);
  int unknownDirections = 0, hangstart = 0, schlepp = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    const auto& site = flat::kSiteDb[i];
    assert(site.name && site.name[0]);
    assert(site.kind == flat::SITE_TOWING || site.kind == flat::SITE_SLOPE);
    site.kind == flat::SITE_SLOPE ? ++hangstart : ++schlepp;
    // DHV data is Germany-centric but holds a few foreign sites (e.g. Moel
    // Wnion in Wales): plausibility only, central/western Europe.
    assert(site.latE6 > 44000000 && site.latE6 < 56000000);
    assert(site.lonE6 > -11000000 && site.lonE6 < 20000000);
    if (!site.directions) ++unknownDirections;
    for (int j = i + 1; j < flat::kSiteDbCount; ++j)
      assert(site.id != flat::kSiteDb[j].id);
    // UTF-8 well-formed (the panel helper expects it).
    for (const unsigned char* c = (const unsigned char*)site.name; *c;) {
      if (*c < 0x80) { ++c; continue; }
      assert((*c & 0xE0) == 0xC0 && (c[1] & 0xC0) == 0x80);  // two-byte letters only
      c += 2;
    }
  }
  assert(hangstart == 551 && schlepp == 431);
  assert(unknownDirections == 4);
}

bool save(JsonDocument& request, char* error, size_t size) {
  error[0] = '\0';
  return sitesSaveSettings(request.as<JsonVariantConst>(), error, size);
}

void checkDefaultsAndValidation() {
  sitesBegin(true);
  JsonDocument settings;
  sitesReadSettings(settings, LAT, LON, true);
  assert(settings["sitesEnabled"] == true);
  assert(settings["sitesRadius"] == 30);
  assert(settings["sitesLimitsConfigured"] == false);
  assert(settings["sitesChecked"].size() == 0);   // nothing watched initially
  assert(settings["sitesFavorites"].size() == 0);
  assert(strstr(settings["sitesStatus"].as<const char*>(), "982"));

  char error[160];
  JsonDocument request;
  // The enable flag and a sane radius are required.
  assert(!save(request, error, sizeof(error)) && strstr(error, "Anzeige an/aus"));
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 4;
  assert(!save(request, error, sizeof(error)) && strstr(error, "5 bis 100"));
  request["sitesRadius"] = 101;
  assert(!save(request, error, sizeof(error)) && strstr(error, "5 bis 100"));
  request["sitesRadius"] = 30;
  // Unknown IDs never create phantom sites - a hard error, not a skip.
  request["sitesChecked"].to<JsonArray>().add(unknownId());
  assert(!save(request, error, sizeof(error)) && strstr(error, "unbekannte Gelaende-ID"));
  request.remove("sitesChecked");
  // Text instead of an ID list fails.
  request["sitesFavorites"] = "Brauneck";
  assert(!save(request, error, sizeof(error)) && strstr(error, "Liste von IDs"));
  request.remove("sitesFavorites");
  // Wind limits: all three together, finite, ordered.
  request["sitesMinWind"] = 10;
  assert(!save(request, error, sizeof(error)) && strstr(error, "alle drei Windgrenzen"));
  request["sitesMaxWind"] = 5;
  request["sitesMaxGust"] = 40;
  assert(!save(request, error, sizeof(error)) && strstr(error, "Windgrenzen in km/h"));
  request["sitesMaxWind"] = 400;
  assert(!save(request, error, sizeof(error)));
  request["sitesMaxWind"] = 40;
  assert(save(request, error, sizeof(error)));

  JsonDocument saved;
  sitesReadSettings(saved, LAT, LON, true);
  assert(saved["sitesLimitsConfigured"] == true);
  assert(saved["sitesMinWind"].as<float>() == 10);
  assert(saved["sitesMaxWind"].as<float>() == 40);
  assert(saved["sitesMaxGust"].as<float>() == 40);
}

void checkSelectionPersistenceAndInfo() {
  // Nearest database sites from the real data, computed independently.
  int nearest = -1, second = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i) {
    if (nearest < 0 || km(i) < km(nearest)) { second = nearest; nearest = i; }
    else if (second < 0 || km(i) < km(second)) second = i;
  }
  assert(km(nearest) <= 30);  // the region has nearby sites
  int far = -1;  // a site far beyond the radius as outside favorite
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (km(i) > 100 && (far < 0 || km(i) < km(far))) far = i;
  const uint32_t nearId = flat::kSiteDb[nearest].id, secondId = flat::kSiteDb[second].id,
      farId = flat::kSiteDb[far].id;

  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  JsonArray checked = request["sitesChecked"].to<JsonArray>();
  checked.add(nearId);
  checked.add(secondId);
  checked.add(nearId);  // duplicates collapse silently
  request["sitesFavorites"].to<JsonArray>().add(farId);
  assert(save(request, error, sizeof(error)));

  JsonDocument settings;
  sitesReadSettings(settings, LAT, LON, true);
  assert(settings["sitesChecked"].size() == 2);
  assert(settings["sitesFavorites"].size() == 1);
  // Resolved info lists are nearest first with name, kind and distance.
  const auto info = settings["sitesCheckedInfo"];
  assert(info.size() == 2);
  assert(info[0]["id"].as<uint32_t>() == (km(nearest) < km(second) ? nearId : secondId));
  assert(!strcmp(info[0]["name"].as<const char*>(), flat::kSiteDb[nearest].name));
  assert(info[0]["checked"] == true && info[0]["favorite"] == false);
  assert(info[0]["km"].as<double>() <= info[1]["km"].as<double>());
  const auto favorites = settings["sitesFavoritesInfo"];
  assert(favorites.size() == 1 && favorites[0]["favorite"] == true);
  assert(favorites[0]["km"].as<double>() > 100);

  // Survives a restart (NVS), limits kept when a backup omits them.
  sitesBegin(false);
  JsonDocument reloaded;
  sitesReadSettings(reloaded, LAT, LON, true);
  assert(reloaded["sitesChecked"].size() == 2);
  assert(reloaded["sitesFavorites"].size() == 1);
  assert(reloaded["sitesLimitsConfigured"] == true);
  assert(reloaded["sitesMaxGust"].as<float>() == 40);
  JsonDocument withoutLimits;
  withoutLimits["sitesEnabled"] = true;
  withoutLimits["sitesRadius"] = 30;
  JsonArray keep = withoutLimits["sitesChecked"].to<JsonArray>();
  keep.add(nearId);
  keep.add(secondId);
  withoutLimits["sitesFavorites"].to<JsonArray>().add(farId);
  assert(save(withoutLimits, error, sizeof(error)));
  JsonDocument after;
  sitesReadSettings(after, LAT, LON, true);
  assert(after["sitesLimitsConfigured"] == true);  // an older backup keeps them
  assert(after["sitesMinWind"].as<float>() == 10);
}

void checkNearbyAndSearch() {
  JsonDocument request, response;
  // Nearby needs the station position.
  sitesNearby(request.as<JsonVariantConst>(), response, 0, 0, false);
  assert(strstr(response["sitesError"].as<const char*>(), "Stationskoordinaten"));

  response.clear();
  sitesNearby(request.as<JsonVariantConst>(), response, LAT, LON, true);
  const int total = response["sitesTotal"].as<int>();
  int expected = 0;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (km(i) <= 30) ++expected;
  assert(total == expected && total > 2);
  const auto list = response["sitesList"];
  for (size_t i = 1; i < list.size(); ++i)  // ascending distance, nearest first
    assert(list[i - 1]["km"].as<double>() <= list[i]["km"].as<double>());

  // Paging: the second page starts where the first ended.
  if (total > 40) {
    JsonDocument paged, pagedResponse;
    paged["offset"] = 40;
    sitesNearby(paged.as<JsonVariantConst>(), pagedResponse, LAT, LON, true);
    assert(pagedResponse["sitesOffset"] == 40);
    assert(pagedResponse["sitesList"].size() == size_t(std::min(total - 40, 40)));
  }

  // Search: partial names, case- and umlaut-tolerant, never phantom results.
  JsonDocument query, found;
  query["query"] = "a";
  sitesSearch(query.as<JsonVariantConst>(), found, LAT, LON, true);
  assert(strstr(found["sitesError"].as<const char*>(), "zwei Zeichen"));
  found.clear();
  query["query"] = "brauneck";
  sitesSearch(query.as<JsonVariantConst>(), found, LAT, LON, true);
  assert(found["sitesTotal"].as<int>() >= 1);
  assert(strstr(found["sitesList"][0]["name"].as<const char*>(), "Brauneck"));
  // Mueller finds Müller-style names and the other way round: fold both ways.
  JsonDocument folded, foldedOut, umlaut, umlautOut;
  folded["query"] = "ruecken";
  sitesSearch(folded.as<JsonVariantConst>(), foldedOut, LAT, LON, true);
  bool foundUmlautName = false;
  for (JsonVariantConst entry : foldedOut["sitesList"].as<JsonArrayConst>())
    foundUmlautName = foundUmlautName ||
        strstr(entry["name"].as<const char*>(), "Aasr\u00fccken") != nullptr;
  assert(foldedOut["sitesTotal"].as<int>() >= 1);
  umlaut["query"] = "AASR\u00dcCKEN";  // upper-case query with umlaut
  sitesSearch(umlaut.as<JsonVariantConst>(), umlautOut, LAT, LON, true);
  assert(umlautOut["sitesTotal"].as<int>() >= 1);
  assert(strstr(umlautOut["sitesList"][0]["name"].as<const char*>(), "Aasr\u00fccken"));
  // Gibberish: zero results (the UI explains the database-snapshot wording).
  JsonDocument none, noneOut;
  none["query"] = "qqxyzzynotasite";
  sitesSearch(none.as<JsonVariantConst>(), noneOut, LAT, LON, true);
  assert(noneOut["sitesTotal"].as<int>() == 0 && noneOut["sitesList"].size() == 0);
}

void checkViewAndInvalidation() {
  // Fresh start: one checked site with known directions.
  sitesBegin(true);
  int chosen = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (flat::kSiteDb[i].directions && flat::kSiteDb[i].directions != 0xFFFF && km(i) <= 30 &&
        (chosen < 0 || km(i) < km(chosen))) chosen = i;
  assert(chosen >= 0);
  const auto& site = flat::kSiteDb[chosen];
  int sector = 0;
  while (!(site.directions & (1u << sector))) ++sector;

  char error[160];
  JsonDocument request;
  request["sitesEnabled"] = true;
  request["sitesRadius"] = 30;
  request["sitesChecked"].to<JsonArray>().add(site.id);
  request["sitesMinWind"] = 5;
  request["sitesMaxWind"] = 40;
  request["sitesMaxGust"] = 60;
  assert(save(request, error, sizeof(error)));

  flat::Forecast forecast;
  forecast.available = true;
  forecast.fetchedAt = 1700000000;
  strcpy(forecast.days[0].date, "2024-05-01");
  forecast.days[0].winds[0].valid = true;
  forecast.days[0].winds[0].direction = sector * 22.5f;
  forecast.days[0].winds[0].speed = 20;
  forecast.days[0].winds[0].gust = 30;

  flat::SitesView view;
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1 && view.days[0].matched == 1);
  assert(!strcmp(view.days[0].rows[0].name, site.name));

  // A re-fetch with identical weather: the cached view is reused, only the
  // "as of" time moves.
  forecast.fetchedAt += 6 * 3600;
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.forecastFetchedAt == 1700000000 + 6 * 3600);
  assert(view.days[0].matched == 1);

  // A gust now above the limit after a real weather change: no proposals.
  forecast.days[0].winds[0].gust = 80;
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.days[0].matched == 0);
  assert(view.days[0].slots[0].state == flat::SlotState::GustHigh);
  forecast.days[0].winds[0].gust = 30;

  // Unchecking promptly invalidates: saved selection empties the view.
  JsonDocument clear;
  clear["sitesEnabled"] = true;
  clear["sitesRadius"] = 30;
  clear["sitesChecked"].to<JsonArray>();
  assert(save(clear, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 0 && view.days[0].matched == 0);

  // Station moves far away: the formerly nearby site is no longer watched.
  JsonDocument again;
  again["sitesEnabled"] = true;
  again["sitesRadius"] = 30;
  again["sitesChecked"].to<JsonArray>().add(site.id);
  assert(save(again, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1);
  sitesRead(view, LAT + 5, LON, true, forecast);
  assert(view.watched == 0);  // checked, but not a favorite: radius applies
}

}  // namespace

int main() {
  checkDatabase();
  checkDefaultsAndValidation();
  checkSelectionPersistenceAndInfo();
  checkNearbyAndSearch();
  checkViewAndInvalidation();
  assert(psramLive < 16384);  // bounded PSRAM state, request scratch returned
  printf("sites runtime tests passed\n");
  return 0;
}
