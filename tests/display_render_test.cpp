#include "display_render.h"

#include <array>
#include <cassert>
#include <cstring>
#include <fstream>
#include <string>
#include <ctime>
#include "panel_text.h"

#include "panel_render.inc"

using Pixels = std::array<uint8_t, 48000>;

static Pixels image(const flat::Snapshot& snapshot, flat::DisplayBackgroundState* state = nullptr) {
  Pixels pixels;
  present(pixels.data(), snapshot, state);
  return pixels;
}

static void checkBackground(flat::Snapshot snapshot) {
  snapshot.config.background = flat::DisplayBackground::White;
  const Pixels light = image(snapshot);
  snapshot.config.background = flat::DisplayBackground::Black;
  const Pixels dark = image(snapshot);
  for (size_t i = 0; i < light.size(); ++i)
    assert(light[i] == static_cast<uint8_t>(~dark[i]));
  assert(image(snapshot) == dark);
}

static void checkPageBackground() {
  flat::Snapshot snapshot;
  snapshot.config.background = flat::DisplayBackground::Alternating;
  flat::DisplayBackgroundState state;
  const uint32_t times[] = {0, 10000, 20000, 30000, 40000, 60000, 90000, 120000,
                           179999, 180000, 190000, 359999, 360000};
  const bool dark[] = {false, false, false, false, false, false, false, false,
                       false, true, true, true, false};
  for (size_t i = 0; i < sizeof(times)/sizeof(times[0]); ++i) {
    snapshot.elapsedMs = times[i];
    flat::Snapshot white = snapshot;
    white.config.background = flat::DisplayBackground::White;
    const Pixels light = image(white);
    const Pixels actual = image(snapshot, &state);
    for (size_t pixel = 0; pixel < actual.size(); ++pixel)
      assert(actual[pixel] == (dark[i] ? static_cast<uint8_t>(~light[pixel]) : light[pixel]));
  }
  snapshot.notice.visible = true;
  snapshot.notice.revision = 1;
  snapshot.elapsedMs = 370000;
  const auto notification = flat::displayPageKey(snapshot, flat::Layout());
  assert(!state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  state.presented(snapshot.config.background, notification, false, false, snapshot.elapsedMs);
  snapshot.elapsedMs += 10000;
  assert(!state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  snapshot.elapsedMs = 540000;
  assert(state.choose(snapshot.config.background, notification, snapshot.elapsedMs));
  assert(!state.dark && state.pendingPageChange);
  state.presented(snapshot.config.background, notification, true, true, snapshot.elapsedMs);
  snapshot.notice.revision = 2;
  assert(state.choose(snapshot.config.background, flat::displayPageKey(snapshot, flat::Layout()),
                      snapshot.elapsedMs));
  assert(!state.choose(flat::DisplayBackground::White, notification, snapshot.elapsedMs));
  assert(state.choose(flat::DisplayBackground::Black, notification, snapshot.elapsedMs));
  state.presented(flat::DisplayBackground::Black, notification, true, true, snapshot.elapsedMs);
  assert(!state.choose(flat::DisplayBackground::Alternating, notification, snapshot.elapsedMs));
  state.presented(flat::DisplayBackground::White, notification, false, true, 0);
  assert(!state.staticRefreshDue(180000));
  assert(!state.staticRefreshDue(86399999));
  assert(state.staticRefreshDue(86400000));
  state.presented(flat::DisplayBackground::White, notification, false, true, UINT32_MAX-1000);
  assert(!state.fullRefreshDue(178998));
  assert(state.fullRefreshDue(178999));
  flat::Snapshot radar;
  radar.targetCount = 1;
  flat::Layout layout;
  const auto first = flat::displayPageKey(radar, layout);
  radar.sequence = 1;
  assert(first == flat::displayPageKey(radar, layout));
  layout.page = 1;
  assert(first != flat::displayPageKey(radar, layout));
}

static void writeExamples(flat::Snapshot snapshot, const std::string& directory) {
  strcpy(snapshot.station, "BEISPIEL");
  strcpy(snapshot.updated, "BEISPIEL");
  std::tm stamp = {};
  stamp.tm_year = 126;
  stamp.tm_mon = 11;
  stamp.tm_mday = 5;
  stamp.tm_hour = 6;
  snapshot.forecast.fetchedAt = timegm(&stamp);
  const char* names[] = {"bedienung-wetterbericht-tag", "bedienung-wetterbericht",
                        "bedienung-thermik", "bedienung-sichtbedingungen", "bedienung-wolken"};
  for (int i = 0; i < 5; ++i) {
    snapshot.config.widgets.forecastView = i ? flat::ForecastView::Periods : flat::ForecastView::Daily;
    snapshot.elapsedMs = i < 2 ? 0 : (i-1)*30000;
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/"+names[i]+".pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

int main(int argc, char** argv) {
  checkPageBackground();
  char encoded[32];
  flat::panelText(encoded, sizeof(encoded), "\xc3\x84\xc3\x96\xc3\x9c\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc2\xb0",
                  flat::PanelEncoding::Latin1);
  assert(!memcmp(encoded, "\xc4\xd6\xdc\xe4\xf6\xfc\xdf\xb0", 9));
  flat::panelText(encoded, sizeof(encoded), "\xc3", flat::PanelEncoding::Fixed);
  assert(!strcmp(encoded, "?"));
  LegacyDisplayConfigV3 legacy = {};
  legacy.version = 3;
  legacy.enabled = true;
  strcpy(legacy.title, "Alpenblick");
  strcpy(legacy.favorites[0].match, "FANET:ABC123");
  strcpy(legacy.favorites[0].label, "Pilot");
  legacy.protocols = 5;
  legacy.targetTypes = 3;
  legacy.favoritesOnly = true;
  legacy.widgets.slots[11].station = 47800;
  legacy.widgets.slots[11].style = 3;
  legacy.widgets.intervalSeconds = 60;
  legacy.widgets.radarSlot = 12;
  legacy.widgets.grid = true;
  legacy.widgets.forecast = false;
  auto config = loadConfig(&legacy, sizeof(legacy));
  assert(config.version == 5 && config.enabled &&
         config.background == flat::DisplayBackground::White);
  assert(config.widgets.forecastView == flat::ForecastView::Periods);
  assert(!strcmp(config.title, legacy.title));
  assert(!memcmp(config.favorites, legacy.favorites, sizeof(config.favorites)));
  assert(config.protocols == 5 && config.targetTypes == 3 && config.favoritesOnly);
  assert(!config.radarWeather);
  assert(!memcmp(config.widgets.slots, legacy.widgets.slots, sizeof(config.widgets.slots)));
  assert(config.widgets.intervalSeconds == 60 && config.widgets.radarSlot == 12);
  assert(config.widgets.grid && !config.widgets.forecast);
  for (auto mode : {flat::DisplayBackground::White, flat::DisplayBackground::Black}) {
    config.version = 4;
    config.background = mode;
    const auto migrated = loadConfig(&config, sizeof(config));
    assert(migrated.version == 5 && migrated.background == mode);
    assert(migrated.widgets.slots[11].station == 47800);
    assert(!strcmp(migrated.favorites[0].label, "Pilot"));
  }
  config.version = 5;
  config.background = flat::DisplayBackground::Alternating;
  config.widgets.forecastView = flat::ForecastView::Alternating;
  const auto restored = loadConfig(&config, sizeof(config));
  assert(restored.background == flat::DisplayBackground::Alternating &&
         restored.widgets.forecastView == flat::ForecastView::Alternating);
  assert(restored.widgets.slots[11].station == 47800);
  LegacyDisplayConfigV2 v2 = {};
  v2.version = 2;
  strcpy(v2.title, "Alt");
  assert(!strcmp(loadConfig(&v2, sizeof(v2)).title, "Alt"));
  LegacyDisplayConfig v1 = {};
  v1.version = 1;
  strcpy(v1.favorites[0].label, "Alt");
  assert(!strcmp(loadConfig(&v1, sizeof(v1)).favorites[0].label, "Alt"));
  flat::Snapshot snapshot;
  snapshot.forecast.available = true;
  snapshot.forecast.error[0] = '\0';
  for (auto& day : snapshot.forecast.days) {
    strcpy(day.date, "2026-12-05");
    day.d2Hours = day.expectedHours = 24;
    day.low = 12;
    day.high = 25;
    day.wind = 12;
    day.gust = 25;
    day.code = 3;
    day.thermalHours = day.daylightHours = 10;
    day.thermalHeight = 1800;
    day.thermalVelocity = 1.6f;
    day.thermalHour = 14;
    day.thermalSource = flat::ForecastSource::IconD2;
    day.thermalTemperature = 25;
    day.thermalDewPoint = 14;
    day.hasThermalDewPoint = true;
    day.thermalWind = {12, 25, 110, true};
    day.upperWind = {20, 0, 270, true};
    for (int i = 0; i < 3; ++i) {
      day.weatherCodes[i] = i == 1 ? 2 : 3;
      day.winds[i].valid = true;
      day.winds[i].speed = 10;
      day.winds[i].gust = 20;
      day.winds[i].direction = 90;
      day.sight[i].valid = day.sight[i].hasVisibility = day.sight[i].hasDewPoint = true;
      day.sight[i].visibility = i == 0 ? 12000 : i == 1 ? 7000 : 1500;
      day.sight[i].source = i == 0 ? flat::ForecastSource::IconEU : flat::ForecastSource::GFS;
      day.sight[i].temperature = 25;
      day.sight[i].dewPoint = 14;
    }
    const uint8_t cloudValues[3][6] = {{75, 100, 50, 25, 0, 0},
                                     {0, 0, 50, 75, 50, 0},
                                     {0, 25, 25, 50, 100, 75}};
    for (int i = 0; i < 6; ++i) {
      day.clouds[i].source = flat::ForecastSource::IconD2;
      for (int layer = 0; layer < 3; ++layer) {
        day.clouds[i].valid[layer] = true;
        day.clouds[i].cover[layer] = cloudValues[layer][i];
      }
    }
  }
  if (argc == 2) writeExamples(snapshot, argv[1]);
  for (auto view : {flat::ForecastView::Daily, flat::ForecastView::Periods}) {
    snapshot.config.widgets.forecastView = view;
    const Pixels original = image(snapshot);
    flat::Snapshot changed = snapshot;
    changed.forecast.days[0].code = 95;
    assert((image(changed) != original) == (view == flat::ForecastView::Daily));
    changed = snapshot;
    changed.forecast.days[0].weatherCodes[1] = 45;
    assert((image(changed) != original) == (view == flat::ForecastView::Periods));
    changed = snapshot;
    changed.forecast.days[0].winds[1].direction = 270;
    changed.forecast.days[0].winds[1].speed = 35;
    assert(image(changed) != original);
    changed.forecast.days[0].winds[1].valid = false;
    assert(image(changed) != image(snapshot));
    checkBackground(snapshot);
  }
  snapshot.config.widgets.forecastView = flat::ForecastView::Periods;
  for (int i = 1; i <= 3; ++i) {
    snapshot.elapsedMs = i*30000;
    const Pixels original = image(snapshot);
    flat::Snapshot changed = snapshot;
    if (i == 1) {
      changed.forecast.days[0].thermalHeight = 0;
      const Pixels zero = image(changed);
      assert(zero != original);
      changed.forecast.days[0].thermalHours = 0;
      assert(image(changed) != zero);
    } else if (i == 2) {
      changed.forecast.days[0].sight[1].visibility = 0;
      const Pixels zero = image(changed);
      assert(zero != original);
      changed.forecast.days[0].sight[1].hasVisibility = false;
      assert(image(changed) != zero);
    } else {
      changed.forecast.days[0].clouds[0].cover[2] = 100;
      assert(image(changed) != original);
      changed.forecast.days[0].clouds[0].cover[2] = 0;
      changed.forecast.days[0].clouds[0].valid[2] = false;
      assert(image(changed) != original);
      changed.forecast.days[0].clouds[0].valid[2] = true;
      for (int percent : {0, 25, 50, 75, 100}) {
        changed.forecast.days[0].clouds[0].cover[2] = percent;
        const Pixels shaded = image(changed);
        int blackPixels = 0;
        for (int y = 205; y < 221; ++y)
          for (int x = 176; x < 192; ++x)
            blackPixels += !(shaded[y*100+x/8] & (0x80 >> (x%8)));
        assert(blackPixels == percent*256/100);
      }
    }
    checkBackground(snapshot);
  }
  snapshot.elapsedMs = 0;
  snapshot.forecast.available = false;
  checkBackground(snapshot);
  snapshot.notice.visible = true;
  strcpy(snapshot.notice.text, "Nachricht");
  checkBackground(snapshot);
  strcpy(snapshot.notice.text, "\xc3\x84\xc3\x96\xc3\x9c\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc2\xb0");
  const Pixels accented = image(snapshot);
  strcpy(snapshot.notice.text, "????????");
  assert(image(snapshot) != accented);
  const char* glyphs[] = {"\xc3\x84", "\xc3\x96", "\xc3\x9c", "\xc3\xa4",
                          "\xc3\xb6", "\xc3\xbc", "\xc3\x9f", "\xc2\xb0"};
  const uint8_t cp437[] = {142, 153, 154, 132, 148, 129, 225, 248};
  snapshot.notice.text[0] = '\0';
  const Pixels emptyNotice = image(snapshot);
  for (int i = 0; i < 8; ++i) {
    Pixels expected = emptyNotice;
    PanelCanvas canvas(expected.data());
    canvas.cp437(true);
    canvas.drawChar(382, 226, cp437[i], 0x0000, 0xFFFF, 6);
    strcpy(snapshot.notice.text, glyphs[i]);
    assert(image(snapshot) == expected);
  }
  snapshot.notice.visible = false;
  snapshot.config.widgets.slots[0].station = 47800;
  std::array<uint8_t, flat::WIDGET_WIDTH*flat::WIDGET_HEIGHT> widget;
  widget.fill(254);
  widget[100] = 1;
  snapshot.widgets[0].pixels = widget.data();
  checkBackground(snapshot);
  snapshot.targetCount = 1;
  strcpy(snapshot.targets[0].id, "ABC123");
  checkBackground(snapshot);
}
