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
constexpr int FORECAST_CLOUD_HOURS[] = {9, 11, 13, 15, 17, 20};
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
constexpr int FORECAST_PROFILE_HEIGHTS[] = {500, 1000, 1500, 2000};
constexpr int FORECAST_PROFILE_LEVELS = 4;
constexpr int SITE_FORECAST_FIRST_HOUR = 9, SITE_FORECAST_HOURS = 12;
struct SiteForecastHour {
  ForecastWind wind;
  // The model's 10 m wind, direction and gust of the request made for the
  // launch height, as delivered: the values the launch-site limit check
  // uses. Not available without a stored launch height.
  ForecastWind launch;
  ForecastWind profile[FORECAST_PROFILE_LEVELS];
  ForecastSource source = ForecastSource::None;
  ForecastSource profileSource[FORECAST_PROFILE_LEVELS] = {};
  // WMO code reported for this site and hour; -1 = not delivered. `night` is
  // set only when the weather service reports the hour as not daylight.
  int8_t weatherCode = -1;
  bool night = false;
};
struct SiteForecastDay {
  char date[11] = {};
  SiteForecastHour hours[SITE_FORECAST_HOURS];
};
// Kept separately from Forecast so station forecasts and task stacks stay small.
struct SiteForecastTimeline {
  SiteForecastDay days[3];
  bool available = false;
};
struct ForecastHour {
  float temperature = 0, precipitation = 0, wind = 0, gust = 0;
  float direction = 0;
  int code = -1;
  bool valid = false, hasDirection = false;
  ForecastCloud clouds;
};
constexpr int FORECAST_PERIOD_HOURS[] = {9, 12, 18};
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
bool knownWeatherCode(int code);
// WMO weather codes that report rain or snow for the hour: drizzle (51-57),
// rain (61-67), snow (71-77), rain and snow showers (80-86) and
// thunderstorms (95-99), which by definition come with precipitation.
// Clear, cloudy and fog codes do not; a code that was not delivered (-1) is
// unknown and never counts as dry or as wet.
inline bool precipitationWeatherCode(int code) {
  return (code >= 51 && code <= 67) || (code >= 71 && code <= 77) ||
      (code >= 80 && code <= 86) || (code >= 95 && code <= 99);
}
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
// The hour `hour`:00 of the forecast day `date` (YYYY-MM-DD, local time of
// the forecast) is over: the forecast's local clock shows a later hour or a
// later day. Never true without a set clock, a valid date and a valid UTC
// offset: an unknown time marks nothing as past.
bool forecastHourPassed(const char* date, int hour, int64_t now, int32_t utcOffset);
bool showForecast(int targets, int weather, uint32_t sequence);
}
