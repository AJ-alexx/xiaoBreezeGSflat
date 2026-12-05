#include "forecast_json.h"
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {
static const char* const fields[] = {
    "temperature_2m", "precipitation", "weather_code", "wind_speed_10m", "wind_gusts_10m",
    "wind_direction_10m"};
static const char* const units[] = {
    "\xc2\xb0" "C", "mm", "wmo code", "km/h", "km/h", "\xc2\xb0"};

bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize) {
  JsonDocument doc;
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
  for (int model = 0; model < 2; ++model) {
    for (int field = 0; field < 6; ++field) {
      char key[64];
      snprintf(key, sizeof(key), "%s_icon_%s", fields[field], model ? "eu" : "d2");
      const char* unit = doc["hourly_units"][key] | "";
      values[model][field] = doc["hourly"][key].as<JsonArrayConst>();
      if (strcmp(unit, units[field]) || values[model][field].size() != count)
        return fail("Modelldaten fehlen oder Einheiten sind ungueltig");
    }
  }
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
    }
    if (models[0].valid || models[1].valid) ++validHours;
    addForecastHour(next.days[dayIndex], models[0], models[1], localHour);
  }
  if (dayIndex != 2 || !validHours) return fail("Keine nutzbare Dreitagesvorhersage");
  next.available = true;
  next.error[0] = '\0';
  rollForecast(next, now);
  result = next;
  return true;
}
}
