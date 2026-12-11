#include "sites_model.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {

namespace {
const char* const kSectors[16] = {"N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO",
                                  "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
}

int siteWindSector(float degrees) {
  if (!isfinite(degrees)) return -1;
  float value = fmodf(degrees, 360.0f);
  if (value < 0) value += 360.0f;
  return int((value + 11.25f) / 22.5f) % 16;
}

bool siteMatchesWind(uint16_t directions, float degrees) {
  const int sector = siteWindSector(degrees);
  return sector >= 0 && (directions & (1u << sector));
}

const char* siteSectorName(int sector) {
  return sector >= 0 && sector < 16 ? kSectors[sector] : "?";
}

void siteDirectionsText(uint16_t directions, char* output, size_t capacity) {
  if (!capacity) return;
  output[0] = '\0';
  if (!directions) { snprintf(output, capacity, "keine Angabe"); return; }
  if (directions == 0xFFFF) { snprintf(output, capacity, "alle"); return; }
  // Maximal clockwise runs; scan after a gap so wraps across north stay one
  // run, then emit the runs in natural compass order.
  int start = 0;
  while (directions & (1u << start)) ++start;  // a gap exists: mask != 0xFFFF
  int runStart[8], runLength[8], runs = 0;
  for (int step = 0; step < 16; ++step) {
    const int sector = (start + step) % 16;
    if (!(directions & (1u << sector))) continue;
    int length = 1;
    while (length < 16 && (directions & (1u << ((sector + length) % 16)))) ++length;
    runStart[runs] = sector;
    runLength[runs] = length;
    ++runs;
    step += length - 1;
  }
  // Insertion sort of the runs by start sector for natural compass order.
  for (int i = 1; i < runs; ++i)
    for (int j = i; j > 0 && runStart[j - 1] > runStart[j]; --j) {
      std::swap(runStart[j - 1], runStart[j]);
      std::swap(runLength[j - 1], runLength[j]);
    }
  size_t used = 0;
  for (int i = 0; i < runs; ++i) {
    char run[12];
    if (runLength[i] == 1) snprintf(run, sizeof(run), "%s", kSectors[runStart[i]]);
    else snprintf(run, sizeof(run), "%s-%s", kSectors[runStart[i]],
                  kSectors[(runStart[i] + runLength[i] - 1) % 16]);
    const int count = snprintf(output + used, capacity - used, "%s%s", used ? " " : "", run);
    if (count < 0 || size_t(count) >= capacity - used) return;
    used += size_t(count);
  }
}

const char* siteKindText(uint8_t kind) {
  return kind == SITE_SLOPE ? "Hangstart" : "Schlepp";
}

int siteIndexById(uint32_t id) {
  for (int i = 0; i < kSiteDbCount; ++i)
    if (kSiteDb[i].id == id) return i;
  return -1;
}

float siteDistanceKm(double lat1, double lon1, double lat2, double lon2) {
  // Same haversine as the radar (display_model.cpp), kept in double here so
  // the 30 km cutoff and the nearest-first order are stable at the boundary.
  constexpr double RAD = 3.14159265358979323846 / 180.0;
  const double a = pow(sin((lat2 - lat1) * RAD / 2), 2) +
      cos(lat1 * RAD) * cos(lat2 * RAD) * pow(sin((lon2 - lon1) * RAD / 2), 2);
  return static_cast<float>(12742.0 * asin(sqrt(std::min(1.0, std::max(0.0, a)))));
}

bool validSiteLimits(float minWind, float maxWind, float maxGust) {
  return isfinite(minWind) && isfinite(maxWind) && isfinite(maxGust) &&
      minWind >= 0 && maxWind >= 0 && maxGust >= 0 &&
      maxWind <= SITES_WIND_LIMIT_MAX && maxGust <= SITES_WIND_LIMIT_MAX &&
      minWind <= maxWind;
}

SlotState siteSlotState(const ForecastWind& wind, const SitesSelection& selection) {
  if (!wind.valid || !isfinite(wind.direction) || !isfinite(wind.speed) ||
      wind.speed < 0) return SlotState::Missing;
  if (!selection.limitsConfigured ||
      !validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust))
    return SlotState::NoLimits;
  if (wind.speed < selection.minWind) return SlotState::WindLow;
  if (wind.speed > selection.maxWind) return SlotState::WindHigh;
  // A missing or broken gust value is never read as "no gusts".
  if (!isfinite(wind.gust) || wind.gust < 0) return SlotState::GustMissing;
  if (wind.gust > selection.maxGust) return SlotState::GustHigh;
  return SlotState::Eligible;
}

int sitesActive(const SitesSelection& selection, double lat, double lon,
                ActiveSite* output, int capacity) {
  int count = 0;
  const auto add = [&](uint32_t id, bool favorite) {
    const int index = siteIndexById(id);
    if (index < 0) return;  // unknown ID (older database); kept stored, not watched
    for (int i = 0; i < count; ++i) {
      if (output[i].index != index) continue;
      output[i].favorite = output[i].favorite || favorite;
      return;
    }
    const float km = siteDistanceKm(lat, lon, kSiteDb[index].latE6 / 1e6,
                                    kSiteDb[index].lonE6 / 1e6);
    if (!favorite && km > float(selection.radiusKm)) return;
    if (count >= capacity) return;
    output[count].index = index;
    output[count].km = km;
    output[count].favorite = favorite;
    ++count;
  };
  const int checked = std::min<int>(selection.checkedCount, SITES_MAX_CHECKED);
  for (int i = 0; i < checked; ++i) add(selection.checked[i], false);
  const int favorites = std::min<int>(selection.favoriteCount, SITES_MAX_FAVORITES);
  for (int i = 0; i < favorites; ++i) add(selection.favorites[i], true);
  std::sort(output, output + count, [](const ActiveSite& a, const ActiveSite& b) {
    if (a.km != b.km) return a.km < b.km;
    const int names = strcmp(kSiteDb[a.index].name, kSiteDb[b.index].name);
    if (names) return names < 0;
    return kSiteDb[a.index].id < kSiteDb[b.index].id;
  });
  return count;
}

void sitesCompute(SitesView& view, const SitesSelection& selection, bool stationValid,
                  double lat, double lon, const Forecast& forecast) {
  view = SitesView();
  view.enabled = selection.enabled;
  view.stationValid = stationValid;
  view.limitsConfigured = selection.limitsConfigured &&
      validSiteLimits(selection.minWind, selection.maxWind, selection.maxGust);
  view.radiusKm = selection.radiusKm;
  view.minWind = selection.minWind;
  view.maxWind = selection.maxWind;
  view.maxGust = selection.maxGust;
  view.forecastAvailable = forecast.available;
  view.forecastStale = forecast.stale;
  view.forecastFetchedAt = forecast.fetchedAt;
  if (!stationValid) return;
  ActiveSite active[SITES_MAX_ACTIVE];
  const int count = sitesActive(selection, lat, lon, active, SITES_MAX_ACTIVE);
  view.watched = uint16_t(count);
  for (int i = 0; i < count; ++i)
    if (!kSiteDb[active[i].index].directions) ++view.unknownDirection;
  for (int day = 0; day < 3; ++day) {
    SitesDay& target = view.days[day];
    const ForecastDay& source = forecast.days[day];
    memcpy(target.date, source.date, sizeof(target.date));
    target.date[sizeof(target.date) - 1] = '\0';
    uint8_t eligible = 0;
    for (int slot = 0; slot < SITES_SLOTS; ++slot) {
      const ForecastWind& wind = source.winds[slot];
      SitesSlot& state = target.slots[slot];
      state.state = forecast.available ? siteSlotState(wind, selection) : SlotState::Missing;
      state.valid = state.state != SlotState::Missing;
      if (state.valid) {
        state.direction = wind.direction;
        state.speed = wind.speed;
        state.hasGust = isfinite(wind.gust) && wind.gust >= 0;
        state.gust = state.hasGust ? wind.gust : 0;
      }
      if (state.state == SlotState::Eligible) eligible |= uint8_t(1) << slot;
    }
    // A stale forecast still shows its reported winds, but never recommends.
    if (forecast.stale) eligible = 0;
    if (!eligible) continue;
    for (int i = 0; i < count; ++i) {
      const SiteRecord& site = kSiteDb[active[i].index];
      if (!site.directions) continue;  // not assessable, counted separately
      uint8_t slots = 0;
      for (int slot = 0; slot < SITES_SLOTS; ++slot) {
        if (!(eligible & (uint8_t(1) << slot))) continue;
        if (siteMatchesWind(site.directions, target.slots[slot].direction))
          slots |= uint8_t(1) << slot;
      }
      if (!slots) continue;
      ++target.matched;
      if (target.rowCount >= SITES_DAY_ROWS) continue;
      SiteRow& row = target.rows[target.rowCount++];
      row.name = site.name;
      row.km = active[i].km;
      row.directions = site.directions;
      row.kind = site.kind;
      row.favorite = active[i].favorite;
      row.slots = slots;
    }
  }
}

uint32_t sitesForecastFingerprint(const Forecast& forecast) {
  uint32_t hash = 2166136261u;
  const auto mix = [&hash](const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
  };
  const uint8_t flags = uint8_t(forecast.available ? 1 : 0) |
      uint8_t(forecast.stale ? 2 : 0);
  mix(&flags, sizeof(flags));
  for (int day = 0; day < 3; ++day) {
    const ForecastDay& source = forecast.days[day];
    mix(source.date, sizeof(source.date));
    for (int slot = 0; slot < SITES_SLOTS; ++slot) {
      const ForecastWind& wind = source.winds[slot];
      const uint8_t valid = wind.valid ? 1 : 0;
      mix(&valid, sizeof(valid));
      if (!wind.valid) continue;
      mix(&wind.direction, sizeof(wind.direction));
      mix(&wind.speed, sizeof(wind.speed));
      mix(&wind.gust, sizeof(wind.gust));
    }
  }
  return hash;
}

}  // namespace flat
