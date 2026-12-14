#include "forecast_json.h"
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <new>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include <stdlib.h>
#endif

namespace flat {
static const char* const fields[] = {
    "temperature_2m", "precipitation", "weather_code", "wind_speed_10m", "wind_gusts_10m",
    "wind_direction_10m"};
static const char* const units[] = {
    "\xc2\xb0" "C", "mm", "wmo code", "km/h", "km/h", "\xc2\xb0"};
static const char* const extras[] = {
    "cloud_cover_low", "cloud_cover_mid", "cloud_cover_high"};
static const char* const extraUnits[] = {
    "%", "%", "%"};

static bool number(JsonArrayConst values, size_t index, float low, float high, float& output) {
  JsonVariantConst value = values[index];
  if (!value.is<float>()) return false;
  const float parsed = value.as<float>();
  if (!isfinite(parsed) || parsed < low || parsed > high) return false;
  output = parsed;
  return true;
}

struct WindLevel {
  JsonArrayConst speed, direction, height;
};

static bool siteWind(const WindLevel* levels, JsonArrayConst surfacePressure, size_t hour,
                     int elevationM, float& speed, float& direction, bool bracket = false) {
  if (elevationM == INT16_MIN) return false;
  float surface;
  if (!number(surfacePressure, hour, 300, 1100, surface)) return false;
  struct Point { float height, speed, direction; };
  Point below = {}, above = {};
  bool hasBelow = false, hasAbove = false;
  for (size_t i = 0; i < FORECAST_WIND_LEVEL_COUNT; ++i) {
    if (FORECAST_WIND_LEVELS[i] > surface) continue;
    Point point;
    if (!number(levels[i].height, hour, -1000, 20000, point.height) ||
        !number(levels[i].speed, hour, 0, 500, point.speed) ||
        !number(levels[i].direction, hour, 0, 360, point.direction)) continue;
    if (point.height <= elevationM && (!hasBelow || point.height > below.height)) {
      below = point;
      hasBelow = true;
    }
    if (point.height >= elevationM && (!hasAbove || point.height < above.height)) {
      above = point;
      hasAbove = true;
    }
  }
  if (!hasAbove || (bracket && !hasBelow)) return false;
  if (!hasBelow || above.height == below.height) {
    speed = above.speed;
    direction = above.direction == 360 ? 0 : above.direction;
    return true;
  }
  const float fraction = (elevationM - below.height) / (above.height - below.height);
  constexpr float radians = 0.017453292519943295f;
  const float x = below.speed * sinf(below.direction * radians) * (1 - fraction) +
                  above.speed * sinf(above.direction * radians) * fraction;
  const float y = below.speed * cosf(below.direction * radians) * (1 - fraction) +
                  above.speed * cosf(above.direction * radians) * fraction;
  speed = hypotf(x, y);
  if (speed < 0.001f) return false;
  direction = atan2f(x, y) / radians;
  if (direction < 0) direction += 360;
  return true;
}
#ifdef ESP_PLATFORM
class ForecastAllocator final : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  void deallocate(void* pointer) override { free(pointer); }
  void* reallocate(void* pointer, size_t size) override {
    if (!size) { free(pointer); return nullptr; }
    return heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
};
#endif

bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize, int elevationM, bool siteForecast,
                   SiteForecastTimeline* timeline) {
  if (timeline) {
    timeline->~SiteForecastTimeline();
    new (timeline) SiteForecastTimeline();
  }
#ifdef ESP_PLATFORM
  ForecastAllocator allocator;
  JsonDocument doc(&allocator);
#else
  JsonDocument doc;
#endif
  const DeserializationError status = deserializeJson(doc, json, length);
  const auto fail = [&](const char* message) {
    snprintf(error, errorSize, "%s", message);
    return false;
  };
  if (status) return fail(status.c_str());
  if (doc["error"] | false) return fail(doc["reason"] | "Wetterdienst meldet einen Fehler");
  if (!doc["utc_offset_seconds"].is<int>()) return fail("UTC-Offset fehlt");
  JsonArrayConst times = doc["hourly"]["time"].as<JsonArrayConst>();
  const size_t count = times.size();
  if (count < 48 || count > 75) return fail("Unerwarteter Vorhersagezeitraum");
  JsonArrayConst values[2][6];
  JsonArrayConst extraValues[2][3];
  JsonArrayConst surfacePressure[2];
  JsonArrayConst isDay[2];
  WindLevel windLevels[2][FORECAST_WIND_LEVEL_COUNT];
  const auto optional = [&](const char* key, const char* expected, JsonArrayConst& array) {
    JsonVariantConst raw = doc["hourly"][key];
    if (raw.isNull()) return true;
    const char* unit = doc["hourly_units"][key].as<const char*>();
    if (!unit || strcmp(unit, expected) || !raw.is<JsonArrayConst>()) return false;
    array = raw.as<JsonArrayConst>();
    return array.size() == count;
  };
  for (int model = 0; model < 2; ++model) {
    for (int field = 0; field < 6; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", fields[field], model ? "eu" : "d2");
      const char* unit = doc["hourly_units"][key] | "";
      values[model][field] = doc["hourly"][key].as<JsonArrayConst>();
      if (strcmp(unit, units[field]) || values[model][field].size() != count)
        return fail("Modelldaten fehlen oder Einheiten sind ungueltig");
    }
    for (int field = 0; field < 3; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", extras[field], model ? "eu" : "d2");
      if (!optional(key, extraUnits[field], extraValues[model][field]))
        return fail("Zusatzdaten: Zeitachse oder Einheit ungueltig");
    }
    if (siteForecast) {
      char key[64];
      snprintf(key, sizeof(key), "surface_pressure_icon_%s", model ? "eu" : "d2");
      if (!optional(key, "hPa", surfacePressure[model]) ||
          surfacePressure[model].size() != count)
        return fail("Gelaendewetter: Luftdruck fehlt oder ist ungueltig");
      // Day/night only selects the symbol variant, so a missing or
      // mismatching series leaves the hours as "not reported as night".
      snprintf(key, sizeof(key), "is_day_icon_%s", model ? "eu" : "d2");
      JsonArrayConst daylight = doc["hourly"][key].as<JsonArrayConst>();
      if (daylight.size() == count) isDay[model] = daylight;
      for (size_t level = 0; level < FORECAST_WIND_LEVEL_COUNT; ++level) {
        WindLevel& wind = windLevels[model][level];
        const char* names[] = {"wind_speed", "wind_direction", "geopotential_height"};
        const char* levelUnits[] = {"km/h", "\xc2\xb0", "m"};
        JsonArrayConst* arrays[] = {&wind.speed, &wind.direction, &wind.height};
        for (int field = 0; field < 3; ++field) {
          snprintf(key, sizeof(key), "%s_%dhPa_icon_%s", names[field],
                   FORECAST_WIND_LEVELS[level], model ? "eu" : "d2");
          if (!optional(key, levelUnits[field], *arrays[field]) ||
              arrays[field]->size() != count)
            return fail("Gelaendewetter: Hoehenwind fehlt oder ist ungueltig");
        }
      }
    }
  }
  Forecast next;
  next.utcOffset = doc["utc_offset_seconds"].as<int>();
  if (next.utcOffset < -50400 || next.utcOffset > 50400) return fail("Ungueltige Zeitzone");
  next.fetchedAt = now;
  int dayIndex = -1, validHours = 0;
  float siteDailyWindMax[3] = {};
  bool siteDailyWindAvailable[3] = {};
  char previous[17] = {};
  for (size_t hour = 0; hour < count; ++hour) {
    const char* stamp = times[hour] | "";
    if (strlen(stamp) != 16 || stamp[4] != '-' || stamp[7] != '-' ||
        stamp[10] != 'T' || stamp[13] != ':' ||
        (hour && strcmp(stamp, previous) <= 0)) return fail("Ungueltige Zeitachse");
    if (stamp[11] < '0' || stamp[11] > '2' || stamp[12] < '0' || stamp[12] > '9' ||
        strcmp(stamp + 13, ":00")) return fail("Ungueltige Stundenangabe");
    const int localHour = (stamp[11] - '0') * 10 + stamp[12] - '0';
    if (localHour > 23) return fail("Ungueltige Stundenangabe");
    snprintf(previous, sizeof(previous), "%s", stamp);
    if (dayIndex < 0 || strncmp(stamp, next.days[dayIndex].date, 10)) {
      if (++dayIndex >= 3) return fail("Mehr als drei Kalendertage");
      memcpy(next.days[dayIndex].date, stamp, 10);
    }
    ForecastHour models[2];
    ForecastWind ground[2];
    for (int model = 0; model < 2; ++model) {
      ground[model].valid = number(values[model][3], hour, 0, 500, ground[model].speed) &&
          number(values[model][4], hour, 0, 600, ground[model].gust) &&
          number(values[model][5], hour, 0, 360, ground[model].direction);
      if (ground[model].direction == 360) ground[model].direction = 0;
      float numbers[5];
      bool valid = true;
      for (int field = 0; field < 5; ++field) {
        JsonVariantConst value = values[model][field][hour];
        if (!value.is<float>() || !isfinite(numbers[field] = value.as<float>())) {
          valid = false;
          break;
        }
      }
      if (!valid) continue;
      if (numbers[2] < 0 || numbers[2] > 99) continue;
      const int code = static_cast<int>(numbers[2]);
      if (numbers[0] < -100 || numbers[0] > 80 || numbers[1] < 0 ||
          numbers[1] > 500 || numbers[3] < 0 || numbers[3] > 500 ||
          numbers[4] < 0 || numbers[4] > 600 ||
          numbers[2] != code || !knownWeatherCode(code)) continue;
      models[model].temperature = numbers[0];
      models[model].precipitation = numbers[1];
      models[model].code = code;
      models[model].wind = numbers[3];
      models[model].gust = numbers[4];
      JsonVariantConst direction = values[model][5][hour];
      if (direction.is<float>()) {
        const float degrees = direction.as<float>();
        if (isfinite(degrees) && degrees >= 0 && degrees <= 360) {
          models[model].direction = degrees == 360 ? 0 : degrees;
          models[model].hasDirection = true;
        }
      }
      if (siteForecast) {
        models[model].hasDirection = siteWind(windLevels[model], surfacePressure[model],
                                               hour, elevationM, models[model].wind,
                                               models[model].direction);
      }
      models[model].valid = true;
      for (int layer = 0; layer < 3; ++layer) {
        float cover = 0;
        models[model].clouds.valid[layer] = number(extraValues[model][layer], hour, 0, 100, cover);
        if (models[model].clouds.valid[layer])
          models[model].clouds.cover[layer] = static_cast<uint8_t>(lroundf(cover));
      }
      models[model].clouds.source = model ? ForecastSource::IconEU : ForecastSource::IconD2;
    }
    const bool daytime = localHour >= SITE_FORECAST_FIRST_HOUR &&
        localHour < SITE_FORECAST_FIRST_HOUR+SITE_FORECAST_HOURS;
    if (daytime && (models[0].valid || models[1].valid)) ++validHours;
    if (daytime) addForecastHour(next.days[dayIndex], models[0], models[1], localHour);
    if (siteForecast) {
      const ForecastHour& wind = preferredForecastHour(models[0], models[1]);
      if (timeline) {
        SiteForecastDay& day = timeline->days[dayIndex];
        memcpy(day.date, next.days[dayIndex].date, sizeof(day.date));
        if (localHour >= SITE_FORECAST_FIRST_HOUR &&
            localHour < SITE_FORECAST_FIRST_HOUR+SITE_FORECAST_HOURS) {
          SiteForecastHour& saved = day.hours[localHour-SITE_FORECAST_FIRST_HOUR];
          const int groundModel = ground[0].valid ? 0 : 1;
          if (ground[groundModel].valid) {
            saved.wind = ground[groundModel];
            saved.source = groundModel ? ForecastSource::IconEU : ForecastSource::IconD2;
          }
          if (wind.valid && wind.hasDirection) {
            saved.launch.valid = true;
            saved.launch.speed = wind.wind;
            saved.launch.gust = wind.gust;
            saved.launch.direction = wind.direction;
          }
          for (int model = 0; model < 2 && saved.weatherCode < 0; ++model) {
            float code;
            if (number(values[model][2], hour, 0, 99, code) && code == int(code) &&
                knownWeatherCode(int(code))) saved.weatherCode = int8_t(code);
          }
          for (int model = 0; model < 2; ++model) {
            float daylight;
            if (!number(isDay[model], hour, 0, 1, daylight)) continue;
            saved.night = daylight == 0;
            break;
          }
          for (int level = 0; level < FORECAST_PROFILE_LEVELS; ++level) {
            const int height = FORECAST_PROFILE_HEIGHTS[level];
            if (elevationM == INT16_MIN || height <= elevationM) continue;
            for (int model = 0; model < 2; ++model) {
              ForecastWind& profile = saved.profile[level];
              if (!siteWind(windLevels[model], surfacePressure[model], hour, height,
                            profile.speed, profile.direction, true)) continue;
              profile.valid = true;
              saved.profileSource[level] = model ? ForecastSource::IconEU : ForecastSource::IconD2;
              break;
            }
          }
        }
      }
      if (daytime && wind.valid && wind.hasDirection) {
        siteDailyWindMax[dayIndex] = fmaxf(siteDailyWindMax[dayIndex], wind.wind);
        siteDailyWindAvailable[dayIndex] = true;
      }
    }
  }
  if (dayIndex != 2 || !validHours) return fail("Keine nutzbare Dreitagesvorhersage");
  if (siteForecast) {
    for (int day = 0; day < 3; ++day) {
      if (!siteDailyWindAvailable[day]) continue;
      for (ForecastWind& wind : next.days[day].winds) {
        if (wind.valid && wind.gust < wind.speed)
          wind.gust = siteDailyWindMax[day];
      }
      // The same rule for every hour, so both checks see the same values.
      if (!timeline) continue;
      for (SiteForecastHour& hour : timeline->days[day].hours) {
        if (hour.launch.valid && hour.launch.gust < hour.launch.speed)
          hour.launch.gust = siteDailyWindMax[day];
      }
    }
  }
  next.available = true;
  next.error[0] = '\0';
  rollForecast(next, now);
  result = next;
  if (timeline && siteForecast) timeline->available = true;
  return true;
}
}
