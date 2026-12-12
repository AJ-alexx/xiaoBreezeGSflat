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
    if (flat::siteIndexById(candidate) < 0 && flat::sitesEffectiveIndexById(candidate) < 0)
      return candidate;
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
  assert(settings["sitesShowSlope"] == true && settings["sitesShowTowing"] == true);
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
  request["sitesShowSlope"] = "ja";
  assert(!save(request, error, sizeof(error)) && strstr(error, "Gelaendearten"));
  request["sitesShowSlope"] = nullptr;
  assert(!save(request, error, sizeof(error)) && strstr(error, "Gelaendearten"));
  request.remove("sitesShowSlope");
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

  // Saving the kind filter invalidates the cached view without removing the site.
  request["sitesShowSlope"] = site.kind != flat::SITE_SLOPE;
  request["sitesShowTowing"] = site.kind != flat::SITE_TOWING;
  assert(save(request, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.watched == 1 && view.days[0].matched == 0);
  sitesBegin(false);
  JsonDocument filtered;
  sitesReadSettings(filtered, LAT, LON, true);
  assert(filtered["sitesShowSlope"].as<bool>() == (site.kind != flat::SITE_SLOPE));
  assert(filtered["sitesShowTowing"].as<bool>() == (site.kind != flat::SITE_TOWING));
  assert(filtered["sitesChecked"].size() == 1);
  request.remove("sitesShowSlope");
  request.remove("sitesShowTowing");
  assert(save(request, error, sizeof(error)));  // legacy clients preserve filters
  JsonDocument legacy;
  sitesReadSettings(legacy, LAT, LON, true);
  assert(legacy["sitesShowSlope"].as<bool>() == (site.kind != flat::SITE_SLOPE));
  assert(legacy["sitesShowTowing"].as<bool>() == (site.kind != flat::SITE_TOWING));
  request["sitesShowSlope"] = true;
  request["sitesShowTowing"] = true;
  assert(save(request, error, sizeof(error)));
  sitesRead(view, LAT, LON, true, forecast);
  assert(view.days[0].matched == 1);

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

int searchTotal(const char* text) {
  JsonDocument query, out;
  query["query"] = text;
  sitesSearch(query.as<JsonVariantConst>(), out, LAT, LON, true);
  return out["sitesTotal"].as<int>();
}

int nearbyTotal() {
  JsonDocument query, out;
  sitesNearby(query.as<JsonVariantConst>(), out, LAT, LON, true);
  return out["sitesTotal"].as<int>();
}

void fillSiteFields(JsonDocument& request, const char* name, double lat, double lon,
                    int kind, int dirs) {
  request["name"] = name;
  request["lat"] = lat;
  request["lon"] = lon;
  request["kind"] = kind;
  request["dirs"] = dirs;
}

void checkEditorPersistence() {
  sitesBegin(true);
  char error[160];
  // Every field of a base record is editable; the ID stays the identity.
  int nearest = 0;
  for (int i = 1; i < flat::kSiteDbCount; ++i)
    if (km(i) < km(nearest)) nearest = i;
  const uint32_t baseId = flat::kSiteDb[nearest].id;
  JsonDocument edit, response;
  edit["id"] = baseId;
  fillSiteFields(edit, "Testwiese Pr\u00fcfstand", LAT + 0.01, LON + 0.01,
                 flat::kSiteDb[nearest].kind == flat::SITE_SLOPE ? flat::SITE_TOWING
                                                                 : flat::SITE_SLOPE,
                 0x0101);
  assert(sitesSaveSite(edit.as<JsonVariantConst>(), response, error, sizeof(error)));
  assert(response["sitesSavedId"].as<uint32_t>() == baseId);
  assert(response["sitesUserCount"].as<int>() == 1);
  flat::EffectiveSite effective;
  assert(flat::sitesEffectiveById(baseId, effective));
  assert(!strcmp(effective.name, "Testwiese Pr\u00fcfstand"));
  assert(effective.directions == 0x0101 && !effective.custom);
  assert(searchTotal("pr\u00fcfstand") == 1);  // the effective database answers

  // Survives a restart; the overlay is the persisted source of the edit.
  sitesBegin(false);
  assert(flat::sitesEffectiveById(baseId, effective));
  assert(!strcmp(effective.name, "Testwiese Pr\u00fcfstand"));

  // Reverting to the exact base values drops the stored override.
  JsonDocument revert, revertOut;
  revert["id"] = baseId;
  fillSiteFields(revert, flat::kSiteDb[nearest].name, flat::kSiteDb[nearest].latE6 / 1e6,
                 flat::kSiteDb[nearest].lonE6 / 1e6, flat::kSiteDb[nearest].kind,
                 flat::kSiteDb[nearest].directions);
  assert(sitesSaveSite(revert.as<JsonVariantConst>(), revertOut, error, sizeof(error)));
  assert(revertOut["sitesUserCount"].as<int>() == 0);
  assert(searchTotal("pr\u00fcfstand") == 0);

  // A new user site gets a collision-free stable ID and is a real database
  // row: name search and the nearby list both find it.
  const int nearbyBefore = nearbyTotal();
  JsonDocument create, created;
  fillSiteFields(create, "Hauswiese \u00dcbungshang", LAT + 0.02, LON - 0.02,
                 flat::SITE_SLOPE, 0x8001);
  assert(sitesSaveSite(create.as<JsonVariantConst>(), created, error, sizeof(error)));
  const uint32_t customId = created["sitesSavedId"].as<uint32_t>();
  assert(customId && flat::siteIndexById(customId) < 0);
  assert(created["site"]["custom"] == true);
  assert(searchTotal("\u00fcbungshang") == 1);
  assert(nearbyTotal() == nearbyBefore + 1);
  sitesBegin(false);  // restart: still there
  assert(flat::sitesEffectiveById(customId, effective) && effective.custom);

  // Validation: explicit errors, nothing written.
  struct { const char* name; double lat; int kind, dirs; const char* message; } bad[] = {
      {"", LAT, 1, 1, "Name"},
      {"Ok", 95.0, 1, 1, "Breite"},
      {"Ok", LAT, 2, 1, "Art"},
      {"Ok", LAT, 1, 70000, "Startrichtungen"},
  };
  for (const auto& probe : bad) {
    JsonDocument invalid, out;
    fillSiteFields(invalid, probe.name, probe.lat, LON, probe.kind, probe.dirs);
    assert(!sitesSaveSite(invalid.as<JsonVariantConst>(), out, error, sizeof(error)));
    assert(strstr(error, probe.message));
  }
  JsonDocument unknown, unknownOut;
  unknown["id"] = unknownId();
  fillSiteFields(unknown, "Ok", LAT, LON, 1, 1);
  assert(!sitesSaveSite(unknown.as<JsonVariantConst>(), unknownOut, error, sizeof(error)));
  assert(strstr(error, "unbekannte Gelaende-ID"));

  // A failing NVS write keeps the previous database (atomic save).
  nvsOpenable = false;
  JsonDocument blocked, blockedOut;
  fillSiteFields(blocked, "Nie gespeichert", LAT, LON, 1, 1);
  assert(!sitesSaveSite(blocked.as<JsonVariantConst>(), blockedOut, error, sizeof(error)));
  assert(strstr(error, "alte Daten bleiben erhalten"));
  nvsOpenable = true;
  assert(searchTotal("nie gespeichert") == 0);
  sitesBegin(false);
  assert(flat::sitesEffectiveById(customId, effective));  // unharmed

  // Capacity is the real overlay limit, with an explicit error beyond it.
  for (int i = 1; flat::sitesEffectiveCount() - flat::kSiteDbCount < flat::SITES_USER_MAX; ++i) {
    JsonDocument more, moreOut;
    char name[32];
    snprintf(name, sizeof(name), "Feld %d", i);
    fillSiteFields(more, name, 45.0 + (i % 400) * 0.01, 5.0 + (i / 400) * 0.01, 1, 1);
    assert(sitesSaveSite(more.as<JsonVariantConst>(), moreOut, error, sizeof(error)));
  }
  JsonDocument full, fullOut;
  fillSiteFields(full, "Einer zu viel", LAT, LON, 1, 1);
  assert(!sitesSaveSite(full.as<JsonVariantConst>(), fullOut, error, sizeof(error)));
  assert(strstr(error, "Speicher voll"));
}

void checkDeleteAndImport() {
  sitesBegin(true);
  char error[160];
  int nearest = 0, second = -1;
  for (int i = 1; i < flat::kSiteDbCount; ++i)
    if (km(i) < km(nearest)) { second = nearest; nearest = i; }
    else if (second < 0 || km(i) < km(second)) second = i;
  const uint32_t deleteId = flat::kSiteDb[nearest].id, keepId = flat::kSiteDb[second].id;

  // Watch the soon-to-be-deleted base site (checked and favorite).
  JsonDocument select;
  select["sitesEnabled"] = true;
  select["sitesRadius"] = 30;
  JsonArray checked = select["sitesChecked"].to<JsonArray>();
  checked.add(deleteId);
  checked.add(keepId);
  select["sitesFavorites"].to<JsonArray>().add(deleteId);
  assert(save(select, error, sizeof(error)));

  const int nearbyBefore = nearbyTotal();
  const int effectiveBefore = flat::sitesEffectiveCount();

  // Deleting a base site stores a tombstone; the flash database is untouched
  // but the effective database, search, nearby and the selection drop it.
  JsonDocument remove, removed;
  remove["id"] = deleteId;
  assert(sitesDeleteSite(remove.as<JsonVariantConst>(), removed, error, sizeof(error)));
  assert(removed["sitesDeletedId"].as<uint32_t>() == deleteId);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);
  assert(flat::siteIndexById(deleteId) == nearest);  // base data untouched
  assert(flat::sitesEffectiveCount() == effectiveBefore - 1);
  assert(nearbyTotal() == nearbyBefore - 1);
  JsonDocument settings;
  sitesReadSettings(settings, LAT, LON, true);
  assert(settings["sitesChecked"].size() == 1);
  assert(settings["sitesChecked"][0].as<uint32_t>() == keepId);
  assert(settings["sitesFavorites"].size() == 0);

  // Deleted means deleted - across restarts, in the index space and for the
  // editor (restore only via backup import).
  sitesBegin(false);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);
  for (int i = 0; i < flat::sitesEffectiveCount(); ++i)
    assert(flat::sitesEffectiveByIndex(i).id != deleteId);
  JsonDocument reloaded;
  sitesReadSettings(reloaded, LAT, LON, true);
  assert(reloaded["sitesChecked"].size() == 1 && reloaded["sitesFavorites"].size() == 0);
  JsonDocument again, againOut;
  again["id"] = deleteId;
  assert(!sitesDeleteSite(again.as<JsonVariantConst>(), againOut, error, sizeof(error)));
  assert(strstr(error, "bereits geloescht"));
  JsonDocument editDeleted, editOut;
  editDeleted["id"] = deleteId;
  fillSiteFields(editDeleted, "Zombie", LAT, LON, 1, 1);
  assert(!sitesSaveSite(editDeleted.as<JsonVariantConst>(), editOut, error, sizeof(error)));
  assert(strstr(error, "geloescht"));
  JsonDocument ghost, ghostOut;
  ghost["id"] = unknownId();
  assert(!sitesDeleteSite(ghost.as<JsonVariantConst>(), ghostOut, error, sizeof(error)));
  assert(strstr(error, "unbekannte Gelaende-ID"));

  // A deleted user-created site never hands its ID to a later new site.
  JsonDocument createA, createdA;
  fillSiteFields(createA, "Kurzzeitwiese", LAT, LON, 1, 1);
  assert(sitesSaveSite(createA.as<JsonVariantConst>(), createdA, error, sizeof(error)));
  const uint32_t firstCustom = createdA["sitesSavedId"].as<uint32_t>();
  JsonDocument removeA, removedA;
  removeA["id"] = firstCustom;
  assert(sitesDeleteSite(removeA.as<JsonVariantConst>(), removedA, error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(firstCustom) < 0);
  JsonDocument createB, createdB;
  fillSiteFields(createB, "Nachfolgewiese", LAT, LON, 1, 1);
  assert(sitesSaveSite(createB.as<JsonVariantConst>(), createdB, error, sizeof(error)));
  assert(createdB["sitesSavedId"].as<uint32_t>() > firstCustom);

  // A failing NVS write keeps the site alive (atomic delete).
  nvsOpenable = false;
  JsonDocument blocked, blockedOut;
  blocked["id"] = keepId;
  assert(!sitesDeleteSite(blocked.as<JsonVariantConst>(), blockedOut, error, sizeof(error)));
  assert(strstr(error, "alte Daten bleiben erhalten"));
  nvsOpenable = true;
  assert(flat::sitesEffectiveIndexById(keepId) >= 0);

  // The backup dump lists tombstones (ID only) next to real records.
  JsonDocument listRequest, listed;
  sitesUserList(listRequest.as<JsonVariantConst>(), listed);
  const int userTotal = listed["sitesUserTotal"].as<int>();
  assert(userTotal == 3);  // base tombstone, custom tombstone, one live custom
  int tombstones = 0, live = 0;
  for (JsonVariantConst entry : listed["sitesUserDb"].as<JsonArrayConst>()) {
    if (entry["del"].as<bool>()) {
      ++tombstones;
      assert(entry["name"].isNull());
      assert(entry["id"].as<uint32_t>() == deleteId || entry["custom"] == true);
    } else {
      ++live;
      assert(entry["name"].is<const char*>());
    }
  }
  assert(tombstones == 2 && live == 1);

  // Import restores the full overlay atomically: a factory-fresh station fed
  // with the backup keeps base deletions and the custom ID space.
  JsonDocument backup;
  backup.set(listed["sitesUserDb"]);
  sitesBegin(true);
  assert(flat::sitesEffectiveIndexById(deleteId) >= 0);  // fresh: nothing deleted
  JsonDocument sliceOne;
  sliceOne["sitesUserTotal"] = userTotal;
  sliceOne["sitesUserOffset"] = 0;
  JsonArray firstRecords = sliceOne["sitesUserDb"].to<JsonArray>();
  firstRecords.add(backup[0]);
  firstRecords.add(backup[1]);
  assert(sitesImportUserDb(sliceOne.as<JsonVariantConst>(), error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(deleteId) >= 0);  // not committed yet
  JsonDocument sliceTwo;
  sliceTwo["sitesUserTotal"] = userTotal;
  sliceTwo["sitesUserOffset"] = 2;
  sliceTwo["sitesUserDb"].to<JsonArray>().add(backup[2]);
  assert(sitesImportUserDb(sliceTwo.as<JsonVariantConst>(), error, sizeof(error)));
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);  // deletion restored
  assert(flat::sitesEffectiveIndexById(firstCustom) < 0);
  assert(searchTotal("nachfolgewiese") == 1);
  sitesBegin(false);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);  // and persisted
  JsonDocument fresh, freshOut;
  fillSiteFields(fresh, "Ganz neu", LAT, LON, 1, 1);
  assert(sitesSaveSite(fresh.as<JsonVariantConst>(), freshOut, error, sizeof(error)));
  assert(freshOut["sitesSavedId"].as<uint32_t>() > firstCustom);  // IDs stay unique

  // A malformed import rejects before any write and keeps the database.
  const int before = flat::sitesEffectiveCount();
  JsonDocument broken;
  broken["sitesUserTotal"] = 2;
  broken["sitesUserOffset"] = 0;
  JsonArray brokenRecords = broken["sitesUserDb"].to<JsonArray>();
  JsonObject dupA = brokenRecords.add<JsonObject>();
  dupA["id"] = 777000111; dupA["del"] = true;
  JsonObject dupB = brokenRecords.add<JsonObject>();
  dupB["id"] = 777000111; dupB["del"] = true;
  assert(!sitesImportUserDb(broken.as<JsonVariantConst>(), error, sizeof(error)));
  assert(strstr(error, "doppelte Gelaende-ID"));
  JsonDocument outOfOrder;
  outOfOrder["sitesUserTotal"] = 5;
  outOfOrder["sitesUserOffset"] = 3;  // no transfer in progress
  outOfOrder["sitesUserDb"].to<JsonArray>();
  assert(!sitesImportUserDb(outOfOrder.as<JsonVariantConst>(), error, sizeof(error)));
  assert(strstr(error, "unvollstaendig"));
  assert(flat::sitesEffectiveCount() == before);
  assert(flat::sitesEffectiveIndexById(deleteId) < 0);
}

void checkFullBackupRoundtrip() {
  sitesBegin(true);
  char error[160];
  int index = -1;
  for (int i = 0; i < flat::kSiteDbCount; ++i)
    if (strlen(flat::kSiteDb[i].name) >= flat::SITE_NAME_BYTES) { index = i; break; }
  assert(index >= 0);
  const auto& base = flat::kSiteDb[index];
  JsonDocument edit, edited;
  edit["id"] = base.id;
  fillSiteFields(edit, base.name, base.latE6 / 1e6, base.lonE6 / 1e6,
                 base.kind, base.directions ^ 1);
  assert(sitesSaveSite(edit.as<JsonVariantConst>(), edited, error, sizeof(error)));
  JsonDocument create, created;
  fillSiteFields(create, "Eigene Wiese", LAT, LON, 1, 7);
  assert(sitesSaveSite(create.as<JsonVariantConst>(), created, error, sizeof(error)));
  const uint32_t customId = created["sitesSavedId"].as<uint32_t>();
  const uint32_t deletedId = flat::kSiteDb[(index + 1) % flat::kSiteDbCount].id;
  JsonDocument remove, removed;
  remove["id"] = deletedId;
  assert(sitesDeleteSite(remove.as<JsonVariantConst>(), removed, error, sizeof(error)));
  JsonDocument request, backup;
  sitesUserList(request.as<JsonVariantConst>(), backup);
  assert(backup["sitesUserTotal"] == 3);
  std::string file;
  serializeJson(backup["sitesUserDb"], file);
  JsonDocument fromFile;
  assert(!deserializeJson(fromFile, file));
  sitesBegin(true);
  JsonDocument restore;
  restore["sitesUserTotal"] = 3;
  restore["sitesUserOffset"] = 0;
  restore["sitesUserDb"].set(fromFile);
  assert(sitesImportUserDb(restore.as<JsonVariantConst>(), error, sizeof(error)));
  sitesBegin(false);
  flat::EffectiveSite restored;
  assert(flat::sitesEffectiveById(base.id, restored));
  assert(!strcmp(restored.name, base.name));
  assert(restored.directions == (base.directions ^ 1));
  assert(flat::sitesEffectiveById(customId, restored));
  assert(!strcmp(restored.name, "Eigene Wiese") && restored.directions == 7);
  assert(flat::sitesEffectiveIndexById(deletedId) < 0);
}

}  // namespace

int main() {
  checkDatabase();
  checkDefaultsAndValidation();
  checkSelectionPersistenceAndInfo();
  checkNearbyAndSearch();
  checkViewAndInvalidation();
  checkEditorPersistence();
  checkDeleteAndImport();
  checkFullBackupRoundtrip();
  // Bounded PSRAM state (selection + user overlay + the cached full view with
  // every match travelling in it) and all request scratch returned.
  assert(psramLive < 160*1024);
  printf("sites runtime tests passed\n");
  return 0;
}
