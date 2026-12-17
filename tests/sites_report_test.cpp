// Host test for the ntfy answers "Fluggelände heute" / "Fluggelände morgen".
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ntfy_model.h"
#include "sites_report.h"

namespace flat {
const SiteRecord kSiteDb[] = {
    {1, 47050000, 11000000, 0x0300, SITE_SLOPE, "Alpha"},              // S + SSW, ~5.6 km
    {2, 47100000, 11000000, 0x0001, SITE_SLOPE, "Br\xC3\xA4" "uhang"},  // N, ~11 km
    {3, 47150000, 11000000, 0x0001, SITE_SLOPE, "Charlie"},            // no forecast
    {4, 47200000, 11000000, 0x0000, SITE_SLOPE, "Delta"},              // no launch sectors
    {5, 47250000, 11000000, 0x0001, SITE_TOWING, "Echo"},              // towing site
    {6, 47260000, 11000000, 0x0001, SITE_SLOPE, "Foxtrot"},            // forecast of another day
};
const int kSiteDbCount = int(sizeof(kSiteDb) / sizeof(kSiteDb[0]));
const char kSiteDbSource[] = "test";
}  // namespace flat

using namespace flat;

namespace {
const double LAT = 47.0, LON = 11.0;
// 2023-11-15 08:00 local time at UTC+1.
const int64_t MORNING = 1700031600;

ForecastWind wind(float direction, float speed, float gust) {
  ForecastWind w;
  w.valid = true;
  w.direction = direction;
  w.speed = speed;
  w.gust = gust;
  return w;
}

SiteForecast forecastFor(int index, int64_t fetchedAt) {
  SiteForecast entry;
  entry.id = kSiteDb[index].id;
  entry.latE6 = kSiteDb[index].latE6;
  entry.lonE6 = kSiteDb[index].lonE6;
  entry.forecast.available = true;
  entry.forecast.utcOffset = 3600;
  entry.forecast.fetchedAt = fetchedAt;
  entry.timeline.available = true;
  strcpy(entry.timeline.days[0].date, "2023-11-15");
  strcpy(entry.timeline.days[1].date, "2023-11-16");
  strcpy(entry.timeline.days[2].date, "2023-11-17");
  return entry;
}

void set(SiteForecast& entry, int day, int hour, float direction, float speed, float gust,
         int code, bool night = false) {
  SiteForecastHour& target = entry.timeline.days[day].hours[hour-9];
  target.launch = wind(direction, speed, gust);
  target.weatherCode = int8_t(code);
  target.night = night;
}

std::string joined(const std::vector<std::string>& blocks) {
  std::string all;
  for (const std::string& block : blocks) all += block + "\n\n";
  return all;
}
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

SitesSelection selection() {
  SitesSelection s;
  s.limitsConfigured = true;
  s.minWind = 10;
  s.maxWind = 30;
  s.maxGust = 40;
  for (int i = 0; i < 6; ++i) s.checked[i] = kSiteDb[i].id;
  s.checkedCount = 6;
  return s;
}

void testReport() {
  SitesSelection chosen = selection();
  SiteForecast local[3] = {forecastFor(0, MORNING-600), forecastFor(1, MORNING-4*3600),
                           forecastFor(5, MORNING-600)};
  strcpy(local[2].timeline.days[0].date, "2023-11-10");
  strcpy(local[2].timeline.days[1].date, "2023-11-11");
  strcpy(local[2].timeline.days[2].date, "2023-11-12");
  // Alpha today: 09 h passes (SSW 202.5), 10 h rain, 11 h wrong direction,
  // 12 h too windy, 13 h gust missing, 14 h passes without a weather code.
  set(local[0], 0, 9, 202.5f, 15, 23, 2);
  set(local[0], 0, 10, 180, 15, 23, 61);
  set(local[0], 0, 11, 90, 15, 23, 0);
  set(local[0], 0, 12, 180, 35, 38, 0);
  set(local[0], 0, 13, 180, 15, NAN, 0);
  set(local[0], 0, 14, 180, 12.4f, 18.6f, -1);
  // Bräuhang today: four passing hours, so it is listed first although farther away.
  for (int hour = 15; hour <= 18; ++hour) set(local[1], 0, hour, 0, 20, 25, 0, hour >= 17);
  // Tomorrow only Alpha at 19 h.
  set(local[0], 1, 19, 180, 11, 12, 3);

  std::vector<std::string> blocks;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  std::string text = joined(blocks);
  assert(has(blocks[0], "Fluggel\xC3\xA4nde heute, 15.11.2023"));
  assert(has(blocks[0], "2 von 6 ausgew\xC3\xA4hlten"));
  assert(has(blocks[0], "Wind 10\xE2\x80\x93" "30 km/h") && has(blocks[0], "bis 40 km/h"));
  assert(!has(blocks[0], "Regen oder Schnee"));
  assert(has(blocks[0], "UTC+1") && has(blocks[0], "keine Flugfreigabe"));
  assert(has(blocks[0], "09 bis 20 Uhr") && !has(blocks[0], "sind vorbei"));
  assert(has(blocks[0], "1 Ortsprognose ist \xC3\xA4lter als 3 Stunden"));
  // Order: most passing hours first.
  assert(has(blocks[1], "Br\xC3\xA4uhang (11 km, Start N)") && has(blocks[1], "4 passende Stunden"));
  assert(has(blocks[1], "Ortsprognose von 04:00 Uhr") && has(blocks[1], "\xC3\xA4lter als 3 h"));
  assert(has(blocks[1], "15\xE2\x80\x93" "16 Uhr \xE2\x98\x80\xEF\xB8\x8F Sonnig \xC2\xB7 N Wind 20 \xC2\xB7 B\xC3\xB6" "en 25 km/h"));
  assert(has(blocks[1], "17\xE2\x80\x93" "18 Uhr \xF0\x9F\x8C\x99 Klar"));
  assert(has(blocks[2], "Alpha (6 km, Start S-SSW)") && has(blocks[2], "3 passende Stunden"));
  assert(has(blocks[2], "Ortsprognose von 07:50 Uhr") && !has(blocks[2], "\xC3\xA4lter"));
  // The user's format example.
  assert(has(blocks[2], "09\xE2\x80\x93" "10 Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h"));
  // Rain hour passes without the option; the wrong direction and too much wind never do.
  assert(has(blocks[2], "10\xE2\x80\x93" "11 Uhr \xF0\x9F\x8C\xA7\xEF\xB8\x8F Regen"));
  assert(!has(blocks[2], "11\xE2\x80\x93" "12 Uhr") && !has(blocks[2], "12\xE2\x80\x93" "13 Uhr"));
  assert(has(blocks[2], "Ohne B\xC3\xB6" "enwert (nicht bewertet): 13 Uhr"));
  // No weather code: listed by wind, marked unknown, never called dry.
  assert(has(blocks[2], "14\xE2\x80\x93" "15 Uhr \xE2\x9D\x93 Wetter unbekannt \xC2\xB7 S Wind 12 \xC2\xB7 B\xC3\xB6" "en 19 km/h"));
  assert(has(blocks[2], "kein Wetterwert geliefert.") && !has(blocks[2], "nur nach Wind"));
  assert(has(blocks[2], "Ohne Winddaten (nicht bewertet): 15, 16, 17, 18, 19 Uhr"));
  // Everything that was not judged is named.
  assert(has(text, "Ohne eigene Ortsprognose, nicht bewertet (2):\nCharlie, Echo"));
  assert(has(text, "Ortsprognose enth\xC3\xA4lt diesen Tag nicht, nicht bewertet (1):\nFoxtrot"));
  assert(has(text, "Ohne Startrichtungen in der Datenbank, nicht bewertet (1):\nDelta"));
  assert(blocks.size() == 4);

  // "Regen berücksichtigen": the rain hour drops out, the unknown hour stays
  // and says that only the wind was judged.
  chosen.considerRain = true;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  assert(has(blocks[0], "kein gemeldeter Regen oder Schnee"));
  assert(has(blocks[2], "Alpha") && has(blocks[2], "1 passende Stunde \xC2\xB7") == false);
  assert(has(blocks[2], "2 passende Stunden") && !has(blocks[2], "10\xE2\x80\x93" "11 Uhr"));
  assert(has(blocks[2], "diese Stunde ist nur nach Wind bewertet"));
  chosen.considerRain = false;

  // Later the same day: hours that have ended are left out and said so.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 6*3600 + 1800, 0, blocks);  // 14:30
  text = joined(blocks);
  assert(has(blocks[0], "Stunden vor 14 Uhr sind vorbei"));
  assert(has(text, "14\xE2\x80\x93" "15 Uhr") && !has(text, "09\xE2\x80\x93" "10 Uhr"));
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 11*3600, 0, blocks);  // 19:00
  text = joined(blocks);
  assert(has(blocks[0], "0 von 6"));
  assert(has(text, "Kein bewertetes Gel\xC3\xA4nde hat in den verbleibenden Stunden"));
  assert(has(text, "Nur in bereits vergangenen Stunden passend (2):\nAlpha, Br\xC3\xA4uhang"));

  // Tomorrow, by the site's own calendar day.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 1, blocks);
  text = joined(blocks);
  assert(has(blocks[0], "Fluggel\xC3\xA4nde morgen, 16.11.2023") && has(blocks[0], "1 von 6"));
  assert(has(blocks[1], "19\xE2\x80\x93" "20 Uhr \xE2\x98\x81\xEF\xB8\x8F Bedeckt \xC2\xB7 S Wind 11 \xC2\xB7 B\xC3\xB6" "en 12 km/h"));
  assert(!has(text, "sind vorbei") && !has(text, "Br\xC3\xA4uhang ("));
  // Just before local midnight "tomorrow" is still the next local day.
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 15*3600 + 3540, 1, blocks);  // 23:59
  assert(has(blocks[0], "16.11.2023"));
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING + 16*3600, 0, blocks);  // 00:00 next day
  assert(has(blocks[0], "heute, 16.11.2023"));

  // A hidden kind is counted, not judged.
  chosen.hiddenKinds = SITE_HIDE_TOWING;
  sitesReport(chosen, true, LAT, LON, local, 3, MORNING, 0, blocks);
  text = joined(blocks);
  assert(has(text, "1 Gel\xC3\xA4nde einer ausgeblendeten Gel\xC3\xA4ndeart nicht bewertet"));
  assert(has(text, "nicht bewertet (1):\nCharlie"));
  chosen.hiddenKinds = 0;

  // The station forecast is no input at all: without site forecasts nothing is judged.
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  text = joined(blocks);
  assert(has(blocks[0], "0 von 6") && has(text, "Ohne eigene Ortsprognose, nicht bewertet (5)"));
  assert(!has(text, "Uhr \xE2"));
}

void testRefusals() {
  std::vector<std::string> blocks;
  SitesSelection chosen = selection();
  sitesReport(chosen, true, LAT, LON, nullptr, 0, 1000, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "noch keine Uhrzeit"));
  sitesReport(chosen, false, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "Stationskoordinaten fehlen"));
  chosen.limitsConfigured = false;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 1, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "morgen: Es sind noch keine Windgrenzen"));
  chosen = selection();
  chosen.enabled = false;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "ausgeschaltet"));
  chosen = selection();
  chosen.checkedCount = 0;
  sitesReport(chosen, true, LAT, LON, nullptr, 0, MORNING, 0, blocks);
  assert(blocks.size() == 1 && has(blocks[0], "kein Gel\xC3\xA4nde ausgew\xC3\xA4hlt"));
}

bool validUtf8(const std::string& text) {
  for (size_t i = 0; i < text.size();) {
    const unsigned char c = text[i];
    const int size = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 :
        (c & 0xF8) == 0xF0 ? 4 : 0;
    if (!size || i+size > text.size()) return false;
    for (int k = 1; k < size; ++k)
      if ((static_cast<unsigned char>(text[i+k]) & 0xC0) != 0x80) return false;
    i += size;
  }
  return true;
}

// A long answer is split between sites, numbered and loses nothing.
void testParts() {
  SitesSelection chosen = selection();
  chosen.checkedCount = 2;
  SiteForecast local[2] = {forecastFor(0, MORNING), forecastFor(1, MORNING)};
  for (int hour = 9; hour <= 19; ++hour) {
    set(local[0], 0, hour, 180, 15, 20, 80);
    set(local[1], 0, hour, 0, 15, 20, 71);
  }
  std::vector<std::string> blocks;
  sitesReport(chosen, true, LAT, LON, local, 2, MORNING, 0, blocks);
  assert(blocks.size() == 3);
  std::vector<std::string> parts = ntfyParts(blocks);
  assert(parts.size() == 1 && parts[0].size() <= NTFY_MESSAGE_BYTES && validUtf8(parts[0]));
  assert(!has(parts[0], "Teil 1/"));
  parts = ntfyParts(blocks, 1200);
  assert(parts.size() == 3);
  std::string all;
  for (size_t i = 0; i < parts.size(); ++i) {
    char head[16];
    snprintf(head, sizeof(head), "Teil %u/3\n", unsigned(i+1));
    assert(parts[i].compare(0, strlen(head), head) == 0);
    assert(parts[i].size() <= 1200 && validUtf8(parts[i]));
    all += parts[i];
  }
  // Every hour line of both sites arrived, each site in one piece.
  size_t lines = 0;
  for (size_t at = all.find(" km/h"); at != std::string::npos; at = all.find(" km/h", at+1)) ++lines;
  assert(lines == 22 + 2);
  assert(has(parts[1], "Alpha") && has(parts[1], "19\xE2\x80\x93" "20 Uhr"));
  assert(has(parts[2], "Br\xC3\xA4uhang") && has(parts[2], "19\xE2\x80\x93" "20 Uhr"));

  // One block longer than a message continues at a line break, never inside a character.
  std::string longBlock;
  for (int i = 0; i < 60; ++i) longBlock += "Gel\xC3\xA4nde \xE2\x9B\x85 Zeile\n";
  parts = ntfyParts({longBlock}, 400);
  assert(parts.size() > 1);
  size_t count = 0;
  for (const std::string& part : parts) {
    assert(part.size() <= 400 && validUtf8(part));
    for (size_t at = part.find("Zeile"); at != std::string::npos; at = part.find("Zeile", at+1)) ++count;
  }
  assert(count == 60);

  // There is no upper number of parts: everything arrives.
  std::vector<std::string> many(400, std::string(200, 'x'));
  parts = ntfyParts(many, 400);
  assert(parts.size() == 400 && parts[399].compare(0, 13, "Teil 400/400\n") == 0);
  for (const std::string& part : parts) assert(part.size() <= 400 && part.size() >= 200);
  assert(ntfyParts({}).empty());
}
}  // namespace

int main() {
  testReport();
  testRefusals();
  testParts();
  printf("sites report ok\n");
}
