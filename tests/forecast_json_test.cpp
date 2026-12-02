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
  if (mode == "mixed") {
    assert(result.days[0].d2Hours == 23 && result.days[0].euHours == 1);
    assert(result.days[0].code == 95 && result.days[0].rain == 25);
    assert(std::string(flat::forecastModel(result.days[0])) == "ICON-D2 + ICON-EU");
  } else if (mode == "partial") {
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
  assert(!flat::showForecast(1, 0, 3));
  assert(!flat::showForecast(1, 1, 3));
  assert(flat::showForecast(0, 0, 0));
  assert(!flat::showForecast(0, 1, 0));
  assert(flat::showForecast(0, 1, 3));
  assert(!flat::showForecast(0, 1, 6));
}
