#include "forecast_model.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <math.h>

namespace flat {
bool forecastUrl(double latitude, double longitude, char* output, size_t capacity) {
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 || latitude > 90 ||
      longitude < -180 || longitude > 180 || !capacity) return false;
  int length = snprintf(output, capacity,
      "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f"
      "&hourly=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m"
      ",dew_point_2m,visibility,sensible_heat_flux,surface_pressure,is_day"
      ",wind_speed_850hPa,wind_direction_850hPa,cloud_cover_low,cloud_cover_mid,cloud_cover_high",
      latitude, longitude);
  if (length < 0 || static_cast<size_t>(length) >= capacity) return false;
  size_t used = length;
  for (int level : FORECAST_PROFILE_LEVELS) {
    length = snprintf(output+used, capacity-used, ",temperature_%dhPa,geopotential_height_%dhPa",
                      level, level);
    if (length < 0 || static_cast<size_t>(length) >= capacity-used) return false;
    used += length;
  }
  length = snprintf(output+used, capacity-used,
      "&models=icon_d2,icon_eu,gfs_seamless&forecast_days=3&timezone=auto"
      "&wind_speed_unit=kmh&temperature_unit=celsius&precipitation_unit=mm");
  return length >= 0 && static_cast<size_t>(length) < capacity-used;
}

ThermalEstimate estimateThermal(float temperature, float pressure, float heatFlux,
                               float elevation, const float* profileTemperature,
                               const float* profileHeight) {
  ThermalEstimate result;
  if (!isfinite(temperature) || temperature < -100 || temperature > 80 ||
      !isfinite(pressure) || pressure < 100 || pressure > 1100 ||
      !isfinite(heatFlux) || heatFlux < -2000 || heatFlux > 2000 ||
      !isfinite(elevation) || elevation < -500 || elevation > 9000) return result;
  float previousHeight = elevation+2, previousTemperature = temperature;
  int levels = 0;
  for (int i = 0; i < FORECAST_PROFILE_COUNT; ++i) {
    if (FORECAST_PROFILE_LEVELS[i] >= pressure) continue;
    const float t = profileTemperature[i], z = profileHeight[i];
    if (!isfinite(t) || !isfinite(z) || t < -150 || t > 80 ||
        z <= previousHeight || z > 30000) return result;
    if (t > previousTemperature+0.5f) result.inversion = true;
    previousTemperature = t;
    previousHeight = z;
    ++levels;
  }
  if (levels < 2) return ThermalEstimate();
  if (heatFlux <= 0) {
    result.valid = true;
    return result;
  }
  const float kelvin = temperature+273.15f;
  // Intersect a dry surface parcel with the pressure-level potential-temperature profile.
  const float surfaceTheta = kelvin*powf(1000/pressure, 0.286f);
  float previousTheta = surfaceTheta;
  previousHeight = elevation+2;
  bool rising = false;
  for (int i = 0; i < FORECAST_PROFILE_COUNT; ++i) {
    if (FORECAST_PROFILE_LEVELS[i] >= pressure) continue;
    const float theta = (profileTemperature[i]+273.15f)*
        powf(1000.0f/FORECAST_PROFILE_LEVELS[i], 0.286f);
    const float z = profileHeight[i];
    if (theta >= surfaceTheta) {
      if (rising) {
        const float fraction = (surfaceTheta-previousTheta)/(theta-previousTheta);
        result.height = previousHeight+fraction*(z-previousHeight)-elevation;
        const float density = pressure*100/(287.05f*kelvin);
        result.velocity = cbrtf(9.80665f*heatFlux*result.height/(density*1004.0f*kelvin));
      }
      result.valid = true;
      return result;
    }
    rising = true;
    previousHeight = z;
    previousTheta = theta;
  }
  return ThermalEstimate();
}

const char* forecastSource(ForecastSource source) {
  switch (source) {
    case ForecastSource::IconD2: return "ICON-D2";
    case ForecastSource::IconEU: return "ICON-EU";
    case ForecastSource::GFS: return "GFS";
    default: return "Keine Daten";
  }
}
const char* visibilityText(float metres) {
  if (metres >= 10000) return "Sehr gut";
  if (metres >= 5000) return "Gut";
  if (metres >= 2000) return "Eingeschränkt";
  if (metres >= 1000) return "Gering";
  return "Sehr gering";
}
void addForecastVisibility(ForecastDay& day, float metres, ForecastSource source, int localHour) {
  for (int i = 0; i < 3; ++i)
    if (localHour == FORECAST_PERIOD_HOURS[i]) {
      day.sight[i].visibility = metres;
      day.sight[i].hasVisibility = true;
      day.sight[i].source = source;
    }
}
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
  const ForecastHour& daylight = d2.hasDaytime ? d2 : eu;
  if (daylight.hasDaytime && daylight.daytime) ++day.daylightHours;
  const ForecastHour& thermal = d2.valid && d2.daytime && d2.thermal.valid ? d2 : eu;
  if (thermal.valid && thermal.daytime && thermal.thermal.valid) {
    const bool best = !day.thermalHours || thermal.thermal.height > day.thermalHeight;
    ++day.thermalHours;
    day.inversion = day.inversion || thermal.thermal.inversion;
    if (best) {
      day.thermalHeight = thermal.thermal.height;
      day.thermalHour = localHour;
      day.thermalSource = &thermal == &d2 ? ForecastSource::IconD2 : ForecastSource::IconEU;
      day.thermalTemperature = thermal.temperature;
      day.thermalDewPoint = thermal.dewPoint;
      day.hasThermalDewPoint = thermal.hasDewPoint;
      day.thermalWind.speed = thermal.wind;
      day.thermalWind.gust = thermal.gust;
      day.thermalWind.direction = thermal.direction;
      day.thermalWind.valid = thermal.hasDirection;
      day.upperWind = thermal.upperWind;
    }
    day.thermalVelocity = std::max(day.thermalVelocity, thermal.thermal.velocity);
  }
  const auto cloudCount = [](const ForecastCloud& clouds) {
    return int(clouds.valid[0])+int(clouds.valid[1])+int(clouds.valid[2]);
  };
  const ForecastHour& cloud = cloudCount(d2.clouds) >= cloudCount(eu.clouds) ? d2 : eu;
  for (int i = 0; i < 6; ++i)
    if (localHour == FORECAST_CLOUD_HOURS[i]) day.clouds[i] = cloud.clouds;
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
      day.sight[i].valid = true;
      day.sight[i].temperature = hour.temperature;
      day.sight[i].dewPoint = hour.dewPoint;
      day.sight[i].hasDewPoint = hour.hasDewPoint;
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
