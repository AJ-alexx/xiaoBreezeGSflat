#pragma once
#include <stddef.h>
#include <stdint.h>

namespace flat {
constexpr size_t FORECAST_BODY_LIMIT = 196608;
constexpr size_t FORECAST_URL_CAPACITY = 2048;
constexpr int FORECAST_PROFILE_LEVELS[] = {1000, 975, 950, 925, 900, 850, 800, 700, 600};
constexpr int FORECAST_PROFILE_COUNT = 9;
constexpr int FORECAST_CLOUD_HOURS[] = {6, 9, 12, 15, 18, 21};
enum class ForecastSource : uint8_t { None, IconD2, IconEU, GFS };
struct ThermalEstimate {
  float height = 0, velocity = 0;
  bool valid = false, inversion = false;
};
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
  float dewPoint = 0, visibility = 0;
  bool hasDewPoint = false, hasVisibility = false, daytime = false, hasDaytime = false;
  ThermalEstimate thermal;
  ForecastWind upperWind;
  ForecastCloud clouds;
};
struct ForecastSight {
  float visibility = 0, temperature = 0, dewPoint = 0;
  bool valid = false, hasVisibility = false, hasDewPoint = false;
  ForecastSource source = ForecastSource::None;
};
constexpr int FORECAST_PERIOD_HOURS[] = {8, 12, 18};
struct ForecastDay {
  char date[11] = {};
  float low = 0, high = 0, rain = 0, wind = 0, gust = 0;
  int code = -1;
  uint8_t d2Hours = 0, euHours = 0, expectedHours = 0;
  ForecastWind winds[3];
  int weatherCodes[3] = {-1, -1, -1};
  ForecastSight sight[3];
  ForecastCloud clouds[6];
  float thermalHeight = 0, thermalVelocity = 0, thermalTemperature = 0, thermalDewPoint = 0;
  uint8_t thermalHours = 0, daylightHours = 0;
  int8_t thermalHour = -1;
  bool hasThermalDewPoint = false, inversion = false;
  ForecastSource thermalSource = ForecastSource::None;
  ForecastWind thermalWind, upperWind;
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
void addForecastVisibility(ForecastDay& day, float metres, ForecastSource source, int localHour);
ThermalEstimate estimateThermal(float temperature, float pressure, float heatFlux,
                               float elevation, const float* profileTemperature,
                               const float* profileHeight);
bool forecastUrl(double latitude, double longitude, char* output, size_t capacity);
const char* forecastSource(ForecastSource source);
const char* visibilityText(float metres);
const char* forecastWindDirection(float direction);
const char* forecastModel(const ForecastDay& day);
const char* weatherText(int code);
void rollForecast(Forecast& forecast, int64_t now);
bool showForecast(int targets, int weather, uint32_t sequence);
}
