#pragma once
#include <stddef.h>
#include <stdint.h>

namespace flat {
constexpr size_t FORECAST_BODY_LIMIT = 196608;
constexpr size_t FORECAST_URL_CAPACITY = 2048;
// A forecast older than this is marked as old; the station forecast and each
// launch-site forecast are fetched again after the same time.
constexpr int64_t FORECAST_VALID_SECONDS = 10800;
constexpr uint32_t FORECAST_REFRESH_MS = 10800000;
constexpr int FORECAST_CLOUD_HOURS[] = {6, 9, 12, 15, 18, 21};
constexpr int FORECAST_WIND_LEVELS[] = {
    1000, 975, 950, 925, 900, 850, 800, 700, 600, 500, 400, 300, 250};
constexpr size_t FORECAST_WIND_LEVEL_COUNT =
    sizeof(FORECAST_WIND_LEVELS) / sizeof(FORECAST_WIND_LEVELS[0]);
enum class ForecastSource : uint8_t { None, IconD2, IconEU };
struct ForecastCloud {
  uint8_t cover[3] = {};
  bool valid[3] = {};
  ForecastSource source = ForecastSource::None;
};
struct ForecastWind {
  float speed = 0, gust = 0, direction = 0;
  bool valid = false;
};
struct ForecastHour {
  float temperature = 0, precipitation = 0, wind = 0, gust = 0;
  float direction = 0;
  int code = -1;
  bool valid = false, hasDirection = false;
  ForecastCloud clouds;
};
constexpr int FORECAST_PERIOD_HOURS[] = {8, 12, 18};
struct ForecastDay {
  char date[11] = {};
  float low = 0, high = 0, rain = 0, wind = 0, gust = 0;
  int code = -1;
  uint8_t d2Hours = 0, euHours = 0, expectedHours = 0;
  ForecastWind winds[3];
  int weatherCodes[3] = {-1, -1, -1};
  ForecastCloud clouds[6];
};
struct Forecast {
  ForecastDay days[3];
  bool available = false, stale = false, fetching = false;
  int32_t utcOffset = 0;
  int64_t fetchedAt = 0;
  char error[112] = "Warte auf WLAN, Uhrzeit und Stationskoordinaten";
};
// Optional, transient extraction; it is not embedded in every site cache.
struct ForecastToday {
  char date[11] = {};
  ForecastWind winds[24];
};
void rollForecastToday(ForecastToday& today, const Forecast& forecast);
bool knownWeatherCode(int code);
const ForecastHour& preferredForecastHour(const ForecastHour& d2, const ForecastHour& eu);
void addForecastHour(ForecastDay& day, const ForecastHour& d2, const ForecastHour& eu,
                     int localHour = -1);
bool forecastUrl(double latitude, double longitude, char* output, size_t capacity,
                 int elevationM = INT16_MIN, bool siteForecast = false);
const char* forecastSource(ForecastSource source);
const char* forecastWindDirection(float direction);
const char* forecastModel(const ForecastDay& day);
const char* weatherText(int code);
void rollForecast(Forecast& forecast, int64_t now);
int cloudForecastDay(const Forecast& forecast, int64_t now);
bool showForecast(int targets, int weather, uint32_t sequence);
}
