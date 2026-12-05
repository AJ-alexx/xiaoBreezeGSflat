#pragma once
#include <stddef.h>
#include <stdint.h>

namespace flat {
struct ForecastHour {
  float temperature = 0, precipitation = 0, wind = 0, gust = 0;
  float direction = 0;
  int code = -1;
  bool valid = false, hasDirection = false;
};
struct ForecastWind {
  float speed = 0, gust = 0, direction = 0;
  bool valid = false;
};
constexpr int FORECAST_PERIOD_HOURS[] = {8, 12, 18};
struct ForecastDay {
  char date[11] = {};
  float low = 0, high = 0, rain = 0, wind = 0, gust = 0;
  int code = -1;
  uint8_t d2Hours = 0, euHours = 0, expectedHours = 0;
  ForecastWind winds[3];
  int weatherCodes[3] = {-1, -1, -1};
};
struct Forecast {
  ForecastDay days[3];
  bool available = false, stale = false, fetching = false;
  int32_t utcOffset = 0;
  int64_t fetchedAt = 0;
  char error[112] = "Warte auf WLAN, Uhrzeit und Stationskoordinaten";
};
bool knownWeatherCode(int code);
void addForecastHour(ForecastDay& day, const ForecastHour& d2, const ForecastHour& eu,
                     int localHour = -1);
const char* forecastWindDirection(float direction);
const char* forecastModel(const ForecastDay& day);
const char* weatherText(int code);
void rollForecast(Forecast& forecast, int64_t now);
bool showForecast(int targets, int weather, uint32_t sequence);
}
