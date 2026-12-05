#include "forecast_model.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>

namespace flat {
bool knownWeatherCode(int code) {
  switch (code) {
    case 0: case 1: case 2: case 3: case 45: case 48:
    case 51: case 53: case 55: case 56: case 57:
    case 61: case 63: case 65: case 66: case 67:
    case 71: case 73: case 75: case 77: case 80: case 81: case 82:
    case 85: case 86: case 95: case 96: case 97: case 99: return true;
    default: return false;
  }
}
static int severity(int code) {
  if (code >= 95) return 9;
  if (code == 56 || code == 57 || code == 66 || code == 67) return 8;
  if (code >= 71 && code <= 86) return 7;
  if (code >= 61) return 6;
  if (code >= 51) return 5;
  if (code >= 45) return 4;
  return code;
}
void addForecastHour(ForecastDay& day, const ForecastHour& d2, const ForecastHour& eu,
                     int localHour) {
  ++day.expectedHours;
  const ForecastHour& hour =
      d2.valid && (d2.hasDirection || !(eu.valid && eu.hasDirection)) ? d2 : eu;
  if (!hour.valid) return;
  if (!day.d2Hours && !day.euHours) day.low = day.high = hour.temperature;
  day.low = std::min(day.low, hour.temperature);
  day.high = std::max(day.high, hour.temperature);
  day.rain += hour.precipitation;
  day.wind = std::max(day.wind, hour.wind);
  day.gust = std::max(day.gust, hour.gust);
  if (day.code < 0 || severity(hour.code) > severity(day.code)) day.code = hour.code;
  if (&hour == &d2) ++day.d2Hours;
  else ++day.euHours;
  const ForecastHour& wind = hour;
  for (int i = 0; i < 3; ++i) {
    if (localHour == FORECAST_PERIOD_HOURS[i]) {
      day.weatherCodes[i] = hour.code;
      if (wind.hasDirection) {
        day.winds[i].speed = wind.wind;
        day.winds[i].gust = wind.gust;
        day.winds[i].direction = wind.direction;
        day.winds[i].valid = true;
      }
    }
  }
}
const char* forecastWindDirection(float direction) {
  static const char* const compass[] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
  return compass[static_cast<int>((direction + 22.5f) / 45) % 8];
}
const char* forecastModel(const ForecastDay& day) {
  if (day.d2Hours && day.euHours) return "ICON-D2 + ICON-EU";
  if (day.d2Hours) return "ICON-D2";
  if (day.euHours) return "ICON-EU";
  return "Keine Modelldaten";
}
const char* weatherText(int code) {
  if (code < 0) return "Keine Daten";
  if (code >= 95) return "Gewitter";
  if (code == 56 || code == 57 || code == 66 || code == 67) return "Glatteisregen";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Schnee";
  if (code >= 80) return "Regenschauer";
  if (code >= 61) return "Regen";
  if (code >= 51) return "Nieselregen";
  if (code >= 45) return "Nebel";
  if (code == 3) return "Bedeckt";
  if (code == 2) return "Wolkig";
  if (code == 1) return "Meist sonnig";
  return "Sonnig";
}
void rollForecast(Forecast& forecast, int64_t now) {
  if (!forecast.available) return;
  ForecastDay next[3];
  const time_t local = static_cast<time_t>(now + forecast.utcOffset);
  for (int i = 0; i < 3; ++i) {
    time_t dayTime = local + i * 86400;
    struct tm date;
    gmtime_r(&dayTime, &date);
    strftime(next[i].date, sizeof(next[i].date), "%Y-%m-%d", &date);
    for (const ForecastDay& day : forecast.days)
      if (!strcmp(day.date, next[i].date)) next[i] = day;
  }
  for (int i = 0; i < 3; ++i) forecast.days[i] = next[i];
  forecast.stale = now < forecast.fetchedAt || now - forecast.fetchedAt > 10800;
}
bool showForecast(int targets, int weather, uint32_t sequence) {
  return !targets && (!weather || (sequence / 3) % 2);
}
}
