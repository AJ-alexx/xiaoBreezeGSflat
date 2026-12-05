#include "forecast_json.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <ctime>

int main(int argc, char** argv) {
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
  assert(!flat::showForecast(1, 0, 3));
  assert(!flat::showForecast(1, 1, 3));
  assert(flat::showForecast(0, 0, 0));
  assert(!flat::showForecast(0, 1, 0));
  assert(flat::showForecast(0, 1, 3));
  assert(!flat::showForecast(0, 1, 6));
}
