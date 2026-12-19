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
  if (argc == 2 && !strcmp(argv[1], "--site-request")) {
    char url[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(48.14, 11.58, url, sizeof(url), 520, true));
    std::printf("{\"url\":\"%s\",\"max_body\":%zu}\n", url, flat::FORECAST_BODY_LIMIT);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--url")) {
    char url[flat::FORECAST_URL_CAPACITY], shortUrl[32], elevated[flat::FORECAST_URL_CAPACITY];
    assert(flat::forecastUrl(-33.123456, 151.234567, url, sizeof(url)));
    assert(strstr(url, "latitude=-33.123456&longitude=151.234567"));
    assert(flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 1340));
    assert(strstr(elevated, "longitude=11.000000&elevation=1340&hourly="));
    assert(flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 1340, true));
    assert(strstr(elevated, ",is_day,surface_pressure,wind_speed_1000hPa"));
    assert(!strstr(url, "is_day"));  // only site pages show hourly weather symbols
    assert(strstr(elevated, "wind_direction_950hPa,geopotential_height_950hPa"));
    assert(strstr(elevated, "wind_speed_250hPa"));
    assert(!flat::forecastUrl(47.5, 11, elevated, sizeof(elevated), 9001));
    assert(!flat::forecastUrl(91, 0, url, sizeof(url)));
    assert(!flat::forecastUrl(0, 0, shortUrl, sizeof(shortUrl)));
    assert(!strstr(url, "sensible_heat_flux") && !strstr(url, "visibility") &&
           !strstr(url, "geopotential_height"));
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--passed")) {
    const int64_t midnight = 1797120000;  // 2026-12-13 00:00 UTC
    const char* day = "2026-12-13";
    // An hour is over when the next one has started, in the forecast's time.
    assert(!flat::forecastHourPassed(day, 9, midnight + 9*3600 + 3599, 0));
    assert(flat::forecastHourPassed(day, 9, midnight + 10*3600, 0));
    assert(flat::forecastHourPassed(day, 8, midnight + 9*3600, 0));
    assert(!flat::forecastHourPassed(day, 10, midnight + 10*3600, 0));
    assert(flat::forecastHourPassed(day, 9, midnight + 9*3600, 3600));     // 10:00 at UTC+1
    assert(!flat::forecastHourPassed(day, 9, midnight + 10*3600, -3600));  // 09:00 at UTC-1
    // Date changes: 23:30 UTC is already the next day at UTC+1.
    assert(!flat::forecastHourPassed(day, 23, midnight + 23*3600 + 1800, 0));
    assert(flat::forecastHourPassed(day, 23, midnight + 23*3600 + 1800, 3600));
    assert(!flat::forecastHourPassed("2026-12-14", 0, midnight + 23*3600 + 1800, 3600));
    assert(flat::forecastHourPassed("2026-12-12", 23, midnight, 0));
    assert(!flat::forecastHourPassed(day, 0, midnight - 1, 0));
    assert(!flat::forecastHourPassed("2026-12-14", 9, midnight + 23*3600, 0));
    assert(flat::forecastHourPassed("2026-11-30", 20, midnight, 0));       // month boundary
    assert(!flat::forecastHourPassed("2027-01-01", 9, midnight + 86399, 0));
    // Unknown clock, date or offset: never past.
    assert(!flat::forecastHourPassed(day, 9, 0, 0));
    assert(!flat::forecastHourPassed(day, 9, 1700000000, 0));
    assert(!flat::forecastHourPassed("", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(nullptr, 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed("2026-12-1", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed("13.12.2026", 9, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(day, 9, midnight + 86400, INT32_MIN));
    assert(!flat::forecastHourPassed(day, 9, midnight + 86400, 50401));
    assert(!flat::forecastHourPassed(day, 24, midnight + 86400, 0));
    assert(!flat::forecastHourPassed(day, -1, midnight + 86400, 0));
    return 0;
  }
  assert(argc == 3);
  std::ifstream input(argv[1]);
  std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  flat::Forecast result;
  flat::SiteForecastTimeline timeline;
  char error[128] = {};
  const std::string mode = argv[2];
  const int64_t now = mode == "live" || mode == "site_live" ? time(nullptr) : 1700000000;
  const bool site = mode.compare(0, 5, "site_") == 0;
  const int elevation = mode == "site_unknown" ? INT16_MIN :
      mode == "site_live" ? 520 :
      mode == "site_profile_high" ? 2500 : mode == "site_profile_ground500" ? 500 :
      mode == "site_profile_ground550" ? 550 : 700;
  const bool ok = flat::parseForecast(&json[0], json.size(), now, result, error, sizeof(error),
                                      elevation, site, &timeline);
  if (!ok) std::fprintf(stderr, "%s\n", error);
  if (mode == "invalid" || mode == "site_invalid") {
    assert(!ok && error[0] && !result.available);
    return 0;
  }
  assert(ok && result.available && result.days[0].date[0]);
  if (mode == "daytime") {
    const auto& day = result.days[0];
    assert(day.expectedHours == 12 && day.d2Hours == 12);
    assert(day.low == -2 && day.high == 9 && day.rain == 14);
    assert(day.wind == 17 && day.gust == 27 && day.code == 2);
    for (const auto& shown : result.days) assert(shown.expectedHours == 12);
    assert(day.winds[0].direction == 135);
    return 0;
  }
  if (mode == "site_live") {
    assert(timeline.available);
    for (const auto& day : timeline.days) {
      int codes = 0, nights = 0;
      std::printf("%s site weather codes 09-20 h:", day.date);
      for (const auto& hour : day.hours) {
        std::printf(" %d%s", hour.weatherCode, hour.night ? "n" : "");
        codes += hour.weatherCode >= 0;
        nights += hour.night;
      }
      std::printf("\n");
      assert(codes > 0);
      assert(nights < flat::SITE_FORECAST_HOURS && !day.hours[3].night);  // noon is daylight
    }
    return 0;
  }
  if (site) {
    if (mode.compare(0, 12, "site_profile") == 0) {
      assert(timeline.available && !strcmp(timeline.days[0].date, result.days[0].date));
      assert(!timeline.days[0].hours[3].wind.valid);
      assert(timeline.days[0].hours[0].wind.valid);
      assert(timeline.days[0].hours[0].wind.speed == 10);  // actual 10 m wind, not height interpolation
      assert(timeline.days[0].hours[0].source == flat::ForecastSource::IconD2);
      assert(timeline.days[1].hours[3].source == flat::ForecastSource::IconEU);
      // Hourly launch-site wind: exactly the values of the daily limit
      // check at 09, 12 and 18 h; missing stays missing.
      const int slotHours[] = {0, 3, 9};
      for (int d = 0; d < 3; ++d) {
        for (int slot = 0; slot < 3; ++slot) {
          const auto& daily = result.days[d].winds[slot];
          const auto& hourly = timeline.days[d].hours[slotHours[slot]].launch;
          assert(hourly.valid == daily.valid);
          if (!daily.valid) continue;
          assert(hourly.speed == daily.speed && hourly.gust == daily.gust &&
                 hourly.direction == daily.direction);
        }
        for (const auto& hour : timeline.days[d].hours)
          if (hour.launch.valid) assert(hour.launch.gust >= 0 && hour.launch.speed >= 0);
      }
      assert(!timeline.days[0].hours[3].launch.valid);  // 12 h: no wind delivered
      assert(timeline.days[0].hours[0].launch.valid);
      const auto& day = timeline.days[0];
      // Weather symbol data per hour: D2 first, EU only where D2 has no valid code.
      assert(day.hours[0].weatherCode == 61 && !day.hours[0].night);
      assert(day.hours[1].weatherCode == 3);    // 10 h: D2 missing, ICON-EU code
      assert(day.hours[2].weatherCode == -1);   // 11 h: unknown code and no EU value
      assert(day.hours[3].weatherCode == 2);    // 12 h: code kept although the wind is missing
      assert(!day.hours[7].night && day.hours[8].night && day.hours[11].night);
      assert(timeline.days[1].hours[0].weatherCode == 2 && !timeline.days[1].hours[0].night);
      assert(timeline.days[1].hours[8].night);  // 17 h: D2 flag missing, ICON-EU reports night
      assert(timeline.days[2].hours[0].weatherCode == 2);  // beyond D2: ICON-EU
      assert(!day.hours[0].profile[0].valid);  // 500 m is below the launch site
      if (mode == "site_profile_high") {
        for (const auto& hour : day.hours)
          for (const auto& level : hour.profile) assert(!level.valid);
      } else {
        assert(day.hours[0].profile[1].valid && day.hours[0].profile[1].speed == 20);
        assert(day.hours[0].profile[2].valid && day.hours[0].profile[2].speed == 30);
        assert(day.hours[0].profile[3].valid == (mode != "site_profile_missing"));
        if (day.hours[0].profile[3].valid) {
          assert(day.hours[0].profile[3].speed == 40);  // 2000 m ASL, not site + 2000
          assert(day.hours[0].profileSource[3] == (mode == "site_profile_eu" ?
              flat::ForecastSource::IconEU : flat::ForecastSource::IconD2));
        }
      }
      return 0;
    }
    const auto& wind = result.days[0].winds[0];
    for (const auto& day : timeline.days)
      for (const auto& hour : day.hours) {
        assert(hour.weatherCode == 2 || mode == "site_models");
        assert(!hour.night);  // no day/night series delivered: never guessed
      }
    // Every hour: the limit check's values are the delivered 10 m values.
    for (const auto& day : timeline.days)
      for (const auto& hour : day.hours) {
        assert(hour.launch.valid == (hour.wind.valid && mode != "site_unknown"));
        if (!hour.launch.valid) continue;
        assert(hour.launch.speed == hour.wind.speed && hour.launch.gust == hour.wind.gust &&
               hour.launch.direction == hour.wind.direction);
      }
    const auto& first = timeline.days[0].hours[0];
    if (mode == "site_unknown") {
      // No stored launch height: no launch-site wind, the 10 m series stays.
      assert(!wind.valid && first.wind.valid && first.wind.speed == 14);
    } else if (mode == "site_ground") {
      // Not the 50 km/h of the pressure levels around the launch height.
      assert(wind.valid && wind.speed == 14 && wind.direction == 135 && wind.gust == 20);
      assert(first.source == flat::ForecastSource::IconD2);
      const auto& later = result.days[2].winds[0];  // beyond ICON-D2
      assert(later.valid && later.speed == 10 && later.direction == 270 && later.gust == 20);
      assert(timeline.days[2].hours[0].source == flat::ForecastSource::IconEU);
    } else if (mode == "site_raw_gust") {
      // A gust below the wind stays as delivered; the day's 40 km/h hour
      // replaces nothing.
      assert(wind.valid && wind.speed == 30 && wind.gust == 12);
      assert(first.launch.speed == 30 && first.launch.gust == 12);
      assert(timeline.days[0].hours[6].launch.speed == 40 &&
             timeline.days[0].hours[6].launch.gust == 20);
      assert(result.days[0].winds[1].speed == 14 && result.days[0].winds[1].gust == 20);
    } else if (mode == "site_models") {
      // 09 h: ICON-D2 without gust, so all three values are ICON-EU's.
      assert(wind.valid && wind.speed == 7 && wind.direction == 270 && wind.gust == 9);
      assert(first.source == flat::ForecastSource::IconEU && first.launch.gust == 9);
      // 12 h: neither model is complete, nothing is put together.
      assert(!result.days[0].winds[1].valid);
      assert(!timeline.days[0].hours[3].launch.valid && !timeline.days[0].hours[3].wind.valid);
      // 18 h: ICON-D2 wind is complete although its weather code is missing.
      const auto& evening = result.days[0].winds[2];
      assert(evening.valid && evening.speed == 14 && evening.direction == 270 &&
             evening.gust == 20);
      assert(timeline.days[0].hours[9].source == flat::ForecastSource::IconD2);
    } else {
      assert(false);
    }
    return 0;
  }
  if (mode == "live") {
    assert(result.days[0].d2Hours + result.days[1].d2Hours > 0);
    assert(result.days[2].euHours > 0);
    for (const auto& day : result.days) {
      assert(day.d2Hours+day.euHours > 0);
      std::printf("%s: %s (%d/%d hours)\n", day.date, flat::forecastModel(day),
                  day.d2Hours+day.euHours, day.expectedHours);
      assert(day.clouds[2].valid[0] && day.clouds[2].valid[1] && day.clouds[2].valid[2]);
      std::printf("  clouds %u/%u/%u %% (%s)\n", day.clouds[2].cover[0],
                  day.clouds[2].cover[1], day.clouds[2].cover[2],
                  flat::forecastSource(day.clouds[2].source));
    }
    return 0;
  }
  if (mode == "extras" || mode == "missing_cloud" || mode == "cloud_eu") {
    if (mode == "extras" || mode == "missing_cloud") {
      assert(result.days[0].clouds[0].cover[0] == 25);
      assert(result.days[0].clouds[0].cover[1] == 50);
      assert(result.days[0].clouds[0].valid[2] == (mode != "missing_cloud"));
      assert(result.days[2].clouds[0].source == flat::ForecastSource::IconEU);
    } else if (mode == "cloud_eu") {
      const auto& cloud = result.days[0].clouds[0];
      assert(cloud.source == flat::ForecastSource::IconEU);
      assert(cloud.valid[0] && cloud.valid[1] && !cloud.valid[2]);
      assert(cloud.cover[0] == 100 && cloud.cover[1] == 0);
    }
    return 0;
  }
  assert(!std::string(result.days[2].date).compare("2023-11-16"));
  assert(!timeline.available);  // station forecasts never masquerade as site timelines
  assert(result.days[2].d2Hours == 0 && result.days[2].euHours == 12);
  assert(result.days[2].rain == 24 && result.days[2].low == 22);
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
    assert(result.days[0].winds[0].valid && result.days[0].winds[0].direction == 135);
    assert(result.days[0].winds[2].valid && result.days[0].winds[2].direction == 270);
  }
  if (mode == "mixed" || mode == "wind") {
    assert(result.days[0].d2Hours == 11 && result.days[0].euHours == 1);
    assert(result.days[0].rain == 13);
    if (mode == "mixed") assert(result.days[0].code == 95);
    assert(std::string(flat::forecastModel(result.days[0])) == "ICON-D2 + ICON-EU");
  } else if (mode == "partial" || mode == "missing_period") {
    assert(result.days[0].d2Hours == 11 && result.days[0].euHours == 0);
    assert(result.days[0].expectedHours == 12 && result.days[0].rain == 11);
    assert(result.days[0].low == 5);
  } else {
    assert(result.days[0].d2Hours == 12 && !result.days[0].euHours);
    assert(result.days[1].d2Hours == 12 && result.days[0].rain == 12);
    assert(result.days[0].low == 5 && result.days[1].high == 6);
  }
  flat::rollForecast(result, now+86400);
  assert(std::string(result.days[0].date) == "2023-11-15");
  assert(std::string(result.days[2].date) == "2023-11-17");
  assert(result.days[2].code == -1 && !result.days[2].euHours);
  assert(result.stale);
  assert(!result.days[2].winds[0].valid);
  assert(result.days[2].weatherCodes[0] == -1);
  assert(!result.days[2].clouds[0].valid[0]);
  assert(!flat::showForecast(1, 0, 3));
  assert(!flat::showForecast(1, 1, 3));
  assert(flat::showForecast(0, 0, 0));
  assert(!flat::showForecast(0, 1, 0));
  assert(flat::showForecast(0, 1, 3));
  assert(!flat::showForecast(0, 1, 6));
}
