#include "forecast_json.h"
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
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
    "dew_point_2m", "visibility", "sensible_heat_flux", "surface_pressure", "is_day",
    "wind_speed_850hPa", "wind_direction_850hPa", "cloud_cover_low", "cloud_cover_mid", "cloud_cover_high"};
static const char* const extraUnits[] = {
    "\xc2\xb0" "C", "m", "W/m\xc2\xb2", "hPa", "", "km/h", "\xc2\xb0", "%", "%", "%"};

static bool number(JsonArrayConst values, size_t index, float low, float high, float& output) {
  JsonVariantConst value = values[index];
  if (!value.is<float>()) return false;
  const float parsed = value.as<float>();
  if (!isfinite(parsed) || parsed < low || parsed > high) return false;
  output = parsed;
  return true;
}
#ifdef ESP_PLATFORM
class ForecastAllocator final : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override {
    void* pointer = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return pointer ? pointer : heap_caps_malloc(size, MALLOC_CAP_8BIT);
  }
  void deallocate(void* pointer) override { free(pointer); }
  void* reallocate(void* pointer, size_t size) override {
    if (!size) { free(pointer); return nullptr; }
    void* next = heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return next ? next : heap_caps_realloc(pointer, size, MALLOC_CAP_8BIT);
  }
};
#endif

bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize) {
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
  JsonArrayConst extraValues[2][10], profiles[2][FORECAST_PROFILE_COUNT][2], gfsVisibility;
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
    for (int field = 0; field < 10; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", extras[field], model ? "eu" : "d2");
      if (!optional(key, extraUnits[field], extraValues[model][field]))
        return fail("Zusatzdaten: Zeitachse oder Einheit ungueltig");
    }
    for (int level = 0; level < FORECAST_PROFILE_COUNT; ++level) {
      for (int field = 0; field < 2; ++field) {
        char key[64];
        snprintf(key, sizeof(key), "%s_%dhPa_icon_%s",
                 field ? "geopotential_height" : "temperature",
                 FORECAST_PROFILE_LEVELS[level], model ? "eu" : "d2");
        if (!optional(key, field ? "m" : "\xc2\xb0" "C", profiles[model][level][field]))
          return fail("Hoehenprofil: Zeitachse oder Einheit ungueltig");
      }
    }
  }
  if (!optional("visibility_gfs_seamless", "m", gfsVisibility))
    return fail("GFS-Sichtweite: Zeitachse oder Einheit ungueltig");
  const float elevation = doc["elevation"].is<float>() ? doc["elevation"].as<float>() : NAN;
  Forecast next;
  next.utcOffset = doc["utc_offset_seconds"].as<int>();
  if (next.utcOffset < -50400 || next.utcOffset > 50400) return fail("Ungueltige Zeitzone");
  next.fetchedAt = now;
  int dayIndex = -1, validHours = 0;
  char previous[17] = {};
  for (size_t hour = 0; hour < count; ++hour) {
    const char* stamp = times[hour] | "";
    if (strlen(stamp) != 16 || stamp[4] != '-' || stamp[7] != '-' ||
        stamp[10] != 'T' || stamp[13] != ':' ||
        (hour && strcmp(stamp, previous) < 0)) return fail("Ungueltige Zeitachse");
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
    for (int model = 0; model < 2; ++model) {
      float daylight = 0;
      models[model].hasDaytime = number(extraValues[model][4], hour, 0, 1, daylight) &&
          (daylight == 0 || daylight == 1);
      models[model].daytime = models[model].hasDaytime && daylight == 1;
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
      models[model].valid = true;
      models[model].hasDewPoint = number(extraValues[model][0], hour, -100, 80,
                                        models[model].dewPoint) &&
          models[model].dewPoint <= models[model].temperature+0.5f;
      models[model].hasVisibility = number(extraValues[model][1], hour, 0, 200000,
                                          models[model].visibility);
      float pressure = 0, flux = 0, upperSpeed = 0, upperDirection = 0;
      const bool hasPressure = number(extraValues[model][3], hour, 100, 1100, pressure);
      if (hasPressure && pressure > 850 && number(extraValues[model][5], hour, 0, 500, upperSpeed) &&
          number(extraValues[model][6], hour, 0, 360, upperDirection))
        models[model].upperWind = {upperSpeed, 0, upperDirection == 360 ? 0 : upperDirection, true};
      for (int layer = 0; layer < 3; ++layer) {
        float cover = 0;
        models[model].clouds.valid[layer] = number(extraValues[model][7+layer], hour, 0, 100, cover);
        if (models[model].clouds.valid[layer])
          models[model].clouds.cover[layer] = static_cast<uint8_t>(lroundf(cover));
      }
      models[model].clouds.source = model ? ForecastSource::IconEU : ForecastSource::IconD2;
      if (models[model].daytime && hasPressure &&
          number(extraValues[model][2], hour, -2000, 2000, flux)) {
        float temperatures[FORECAST_PROFILE_COUNT], heights[FORECAST_PROFILE_COUNT];
        for (int level = 0; level < FORECAST_PROFILE_COUNT; ++level) {
          temperatures[level] = heights[level] = NAN;
          number(profiles[model][level][0], hour, -150, 80, temperatures[level]);
          number(profiles[model][level][1], hour, -1000, 30000, heights[level]);
        }
        // ICON ASHFL_S is positive downward; the parcel calculation takes upward heat flux.
        models[model].thermal = estimateThermal(models[model].temperature, pressure, -flux,
                                                elevation, temperatures, heights);
      }
    }
    if (models[0].valid || models[1].valid) ++validHours;
    addForecastHour(next.days[dayIndex], models[0], models[1], localHour);
    if (models[0].hasVisibility)
      addForecastVisibility(next.days[dayIndex], models[0].visibility, ForecastSource::IconD2, localHour);
    else if (models[1].hasVisibility)
      addForecastVisibility(next.days[dayIndex], models[1].visibility, ForecastSource::IconEU, localHour);
    else {
      float metres = 0;
      if (number(gfsVisibility, hour, 0, 200000, metres))
        addForecastVisibility(next.days[dayIndex], metres, ForecastSource::GFS, localHour);
    }
  }
  if (dayIndex != 2 || !validHours) return fail("Keine nutzbare Dreitagesvorhersage");
  next.available = true;
  next.error[0] = '\0';
  rollForecast(next, now);
  result = next;
  return true;
}
}
