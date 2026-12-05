#include "forecast_json.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <ctime>
#include <cmath>
#include <cstring>

int main(int argc, char** argv) {
  if (argc == 2 && !strcmp(argv[1], "--request")) {
    char url[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(48.14, 11.58, url, sizeof(url)));
    std::printf("{\"url\":\"%s\",\"max_body\":%zu}\n", url, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--thermal")) {
    float temperatures[flat::FORECAST_PROFILE_COUNT];
    float heights[] = {100, 300, 500, 750, 1000, 1600, 2200, 3400, 4700};
    const float differences[] = {0, 0, 0, -1, -2, 1, 3, 5, 8};
    const float theta = 278.15f*std::pow(1000.0f/950, 0.286f);
    for (int i = 0; i < flat::FORECAST_PROFILE_COUNT; ++i)
      temperatures[i] = (theta+differences[i])*
          std::pow(flat::FORECAST_PROFILE_LEVELS[i]/1000.0f, 0.286f)-273.15f;
    auto estimate = [&](float flux = 150, float elevation = 500) {
      return flat::estimateThermal(5, 950, flux, elevation, temperatures, heights);
    };
    auto result = estimate();
    assert(result.valid && std::abs(result.height-900) < 0.1f);
    assert(std::abs(result.velocity-1.586f) < 0.02f);
    for (float& height : heights) height += 1000;
    assert(std::abs(estimate(150, 1500).height-result.height) < 0.1f);
    for (float& height : heights) height -= 1000;
    assert(estimate(-10).valid && estimate(-10).height == 0 && estimate(-10).velocity == 0);
    assert(!estimate(NAN).valid);
    const float saved = temperatures[5];
    temperatures[5] = NAN;
    assert(!estimate().valid);
    temperatures[5] = saved;
    heights[5] = 900;
    assert(!estimate().valid);
    heights[5] = 1600;
    for (int i = 0; i < flat::FORECAST_PROFILE_COUNT; ++i)
      temperatures[i] = (theta-2)*std::pow(flat::FORECAST_PROFILE_LEVELS[i]/1000.0f, 0.286f)-273.15f;
    assert(!estimate().valid);
    for (int i = 0; i < flat::FORECAST_PROFILE_COUNT; ++i)
      temperatures[i] = (theta+2)*std::pow(flat::FORECAST_PROFILE_LEVELS[i]/1000.0f, 0.286f)-273.15f;
    assert(estimate().valid && estimate().height == 0 && estimate().velocity == 0);
    char url[flat::FORECAST_URL_CAPACITY], shortUrl[32];
    assert(flat::forecastUrl(-33.123456, 151.234567, url, sizeof(url)));
    assert(strstr(url, "latitude=-33.123456&longitude=151.234567"));
    assert(!flat::forecastUrl(91, 0, url, sizeof(url)));
    assert(!flat::forecastUrl(0, 0, shortUrl, sizeof(shortUrl)));
    return 0;
  }
  assert(argc == 3);
  std::ifstream input(argv[1]);
  std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  flat::Forecast result;
  char error[128] = {};
  const std::string mode = argv[2];
  const int64_t now = mode == "live" ? time(nullptr) : 1700000000;
  const bool ok = flat::parseForecast(&json[0], json.size(), now, result, error, sizeof(error));
  if (!ok) std::fprintf(stderr, "%s\n", error);
  if (mode == "invalid") {
    assert(!ok && error[0] && !result.available);
    return 0;
  }
  assert(ok && result.available && result.days[0].date[0]);
  if (mode == "live") {
    assert(result.days[0].d2Hours + result.days[1].d2Hours > 0);
    assert(result.days[2].euHours > 0);
    for (const auto& day : result.days) {
      assert(day.d2Hours+day.euHours > 0);
      std::printf("%s: %s (%d/%d hours)\n", day.date, flat::forecastModel(day),
                  day.d2Hours+day.euHours, day.expectedHours);
      assert(day.daylightHours);
      assert(day.sight[1].hasVisibility);
      assert(day.clouds[2].valid[0] && day.clouds[2].valid[1] && day.clouds[2].valid[2]);
      std::printf("  thermal %.0f m AGL (%u/%u daylight hours), visibility %.0f m (%s)\n",
                  day.thermalHeight, unsigned(day.thermalHours), unsigned(day.daylightHours),
                  day.sight[1].visibility, flat::forecastSource(day.sight[1].source));
    }
    if (mode == "extras" || mode == "thermal_eu" || mode == "missing_cloud") {
      assert(result.days[0].thermalHours == 11 && result.days[0].daylightHours == 11);
      assert(std::abs(result.days[0].thermalHeight-900) < 0.1f);
      assert(result.days[0].thermalSource ==
             (mode == "thermal_eu" ? flat::ForecastSource::IconEU : flat::ForecastSource::IconD2));
      assert(result.days[2].thermalSource == flat::ForecastSource::IconEU);
      assert(result.days[0].sight[0].source == flat::ForecastSource::IconEU);
      assert(result.days[0].sight[0].visibility == 6000);
      assert(result.days[0].sight[1].source == flat::ForecastSource::GFS);
      assert(result.days[0].sight[1].visibility == 1500);
      assert(result.days[0].sight[2].hasVisibility && result.days[0].sight[2].visibility == 0);
      assert(result.days[0].clouds[0].cover[0] == 25);
      assert(result.days[0].clouds[0].cover[1] == 50);
      assert(result.days[0].clouds[0].valid[2] == (mode != "missing_cloud"));
      assert(result.days[2].clouds[0].source == flat::ForecastSource::IconEU);
    } else if (mode == "missing_thermal") {
      assert(!result.days[0].thermalHours && result.days[0].daylightHours == 11);
      assert(result.days[0].thermalSource == flat::ForecastSource::None);
    } else if (mode == "no_daylight") {
      assert(!result.days[0].thermalHours && !result.days[0].daylightHours);
    } else if (mode == "no_heat") {
      assert(result.days[0].thermalHours == 11 && result.days[0].thermalHeight == 0);
      assert(result.days[0].thermalVelocity == 0 && result.days[0].thermalHour == 8);
    } else if (mode == "cloud_eu") {
      const auto& cloud = result.days[0].clouds[0];
      assert(cloud.source == flat::ForecastSource::IconEU);
      assert(cloud.valid[0] && cloud.valid[1] && !cloud.valid[2]);
      assert(cloud.cover[0] == 100 && cloud.cover[1] == 0);
    }
    return 0;
  }
  assert(!std::string(result.days[2].date).compare("2023-11-16"));
  assert(result.days[2].d2Hours == 0 && result.days[2].euHours == 24);
  assert(result.days[2].rain == 48 && result.days[2].low == 22);
  for (const auto& wind : result.days[2].winds)
    assert(wind.valid && wind.direction == 270 && wind.speed == 10 && wind.gust == 20);
  if (mode == "periods") {
    assert(result.days[0].weatherCodes[0] == 45);
    assert(result.days[0].weatherCodes[1] == 0);
    assert(result.days[0].weatherCodes[2] == 3);
    assert(result.days[0].code == 45);
  } else if (mode == "missing_period") {
    assert(result.days[0].weatherCodes[0] == 2);
    assert(result.days[0].weatherCodes[1] == -1 && !result.days[0].winds[1].valid);
    assert(result.days[0].weatherCodes[2] == 2);
  } else if (mode == "mixed") {
    assert(result.days[0].weatherCodes[0] == 2);
    assert(result.days[0].weatherCodes[1] == 95);
    assert(result.days[0].weatherCodes[2] == 2);
  } else {
    for (int code : result.days[0].weatherCodes) assert(code == 2);
  }
  for (int code : result.days[2].weatherCodes) assert(code == 2);
  if (mode == "wind") {
    assert(result.days[0].winds[0].direction == 0);
    assert(result.days[0].winds[1].direction == 270 && result.days[0].winds[1].speed == 35);
    assert(result.days[0].winds[1].gust == 50);
    assert(result.days[0].winds[2].direction == 359);
    assert(std::string(flat::forecastWindDirection(result.days[0].winds[2].direction)) == "N");
  } else if (mode == "missing_wind") {
    assert(!result.days[0].winds[0].valid);
    assert(result.days[0].winds[1].valid && result.days[0].winds[2].valid);
  } else {
    assert(result.days[0].winds[0].valid && result.days[0].winds[0].direction == 120);
    assert(result.days[0].winds[2].valid && result.days[0].winds[2].direction == 270);
  }
  if (mode == "mixed" || mode == "wind") {
    assert(result.days[0].d2Hours == 23 && result.days[0].euHours == 1);
    assert(result.days[0].rain == 25);
    if (mode == "mixed") assert(result.days[0].code == 95);
    assert(std::string(flat::forecastModel(result.days[0])) == "ICON-D2 + ICON-EU");
  } else if (mode == "partial" || mode == "missing_period") {
    assert(result.days[0].d2Hours == 23 && result.days[0].euHours == 0);
    assert(result.days[0].expectedHours == 24 && result.days[0].rain == 23);
    assert(result.days[0].low == 5);
  } else {
    assert(result.days[0].d2Hours == 24 && !result.days[0].euHours);
    assert(result.days[1].d2Hours == 24 && result.days[0].rain == 24);
    assert(result.days[0].low == 5 && result.days[1].high == 6);
  }
  flat::rollForecast(result, now+86400);
  assert(std::string(result.days[0].date) == "2023-11-15");
  assert(std::string(result.days[2].date) == "2023-11-17");
  assert(result.days[2].code == -1 && !result.days[2].euHours);
  assert(result.stale);
  assert(!result.days[2].winds[0].valid);
  assert(result.days[2].weatherCodes[0] == -1);
  assert(!result.days[2].thermalHours && !result.days[2].sight[0].hasVisibility);
  assert(!result.days[2].clouds[0].valid[0]);
  assert(!flat::showForecast(1, 0, 3));
  assert(!flat::showForecast(1, 1, 3));
  assert(flat::showForecast(0, 0, 0));
  assert(!flat::showForecast(0, 1, 0));
  assert(flat::showForecast(0, 1, 3));
  assert(!flat::showForecast(0, 1, 6));
}
