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

static std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> exampleMap() {
  std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> map = {};
  for (int y = 0; y < flat::MAP_HEIGHT; ++y)
    for (int x = 0; x < flat::MAP_WIDTH; ++x)
      if (x%85 == 0 || y%69 == 0 || (x+y)%173 == 0)
        map[y*flat::MAP_STRIDE+x/8] |= 0x80 >> (x & 7);
  return map;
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
  snapshot.now = snapshot.forecast.fetchedAt;
  const char* names[] = {"bedienung-wetterbericht-tag", "bedienung-wetterbericht",
                        "bedienung-wolken"};
  for (int i = 0; i < 3; ++i) {
    snapshot.config.widgets.forecastView = i ? flat::ForecastView::Periods : flat::ForecastView::Daily;
    snapshot.elapsedMs = i < 2 ? 0 : (i-1)*30000;
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/"+names[i]+".pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  snapshot.config.widgets.forecast = false;
  snapshot.config.widgets.clock = false;
  snapshot.manualPage = 1;
  snapshot.stationValid = true;
  snapshot.lat = 47.5;
  snapshot.lon = 11.2;
  auto& status = snapshot.status;
  strcpy(status.wifiSsid, "Beispiel-WLAN");
  strcpy(status.wifiIp, "192.168.1.42");
  strcpy(status.apSsid, "BD-Groundstation");
  strcpy(status.apIp, "192.168.4.1");
  strcpy(status.firmware, "BEISPIEL");
  strcpy(status.ntfy, "ntfy verbunden");
  status.wifiConnected = status.apActive = status.keepAp = true;
  status.wifiRssi = -58;
  status.elevation = 850;
  status.radioAvailable = true;
  status.receiveProtocols = snapshot.config.protocols;
  {
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/bedienung-station.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  snapshot.manualPage = -1;
  snapshot.config.ogn[0].enabled = true;
  strcpy(snapshot.config.ogn[0].callsign, "FLRABC123");
  strcpy(snapshot.config.favorites[0].match, "FLARM:ABC123");
  strcpy(snapshot.config.favorites[0].label, "Anna (Beispiel)");
  snapshot.ogn[0].available = snapshot.ogn[0].hasAltitude = true;
  snapshot.ogn[0].timestamp = snapshot.now-30;
  snapshot.ogn[0].altitude = 1524;
  snapshot.ogn[0].lat = 47.51;
  snapshot.ogn[0].lon = 11.23;
  const auto map = exampleMap();
  snapshot.map.pixels = map.data();
  snapshot.map.view = flat::favoriteMap(snapshot.ogn[0].lat, snapshot.ogn[0].lon);
  flat::collectOgnFavorites(snapshot);
  {
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/bedienung-ogn.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  snapshot.ognCount = 0;
  snapshot.targetCount = 2;
  snapshot.elapsedMs = 0;
  snapshot.targets[0].lat = 47.52;
  snapshot.targets[0].lon = 11.25;
  snapshot.targets[0].aircraft = 1;
  strcpy(snapshot.targets[0].id, "ABC123");
  strcpy(snapshot.targets[0].name, "Anna (Beispiel)");
  snapshot.targets[1].lat = 47.49;
  snapshot.targets[1].lon = 11.19;
  snapshot.targets[1].airborne = false;
  snapshot.targets[1].groundState = 1;
  strcpy(snapshot.targets[1].id, "000002");
  strcpy(snapshot.targets[1].name, "Zu Fuss (Beispiel)");
  snapshot.map = flat::MapImage();
  {
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/bedienung-radar.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

int main(int argc, char** argv) {
  checkPageBackground();
  {
    flat::Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.stationValid = true;
    frame.lat = 47.5;
    frame.lon = 11.2;
    frame.targetCount = 1;
    frame.targets[0].lat = 47.51;
    frame.targets[0].lon = 11.21;
    const auto radar = image(frame);
    std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> map;
    map.fill(0xff);
    frame.map.pixels = map.data();
    frame.map.view = flat::radarMap(frame.lat, frame.lon, 1);
    strcpy(frame.map.error, "Karte wird geladen");
    assert(image(frame) == radar);
  }
  {
    flat::Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.now = 1800000000;
    frame.config.ogn[0].enabled = true;
    strcpy(frame.config.ogn[0].callsign, "FLRABC123");
    frame.ogn[0].available = true;
    frame.ogn[0].timestamp = frame.now;
    frame.ogn[0].lat = 47.5;
    frame.ogn[0].lon = 11.2;
    flat::collectOgnFavorites(frame);
    std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> map;
    map.fill(0xff);
    frame.map.pixels = map.data();
    frame.map.view = flat::favoriteMap(47.5, 11.2);
    const auto pixel = [](const Pixels& pixels, int x, int y) {
      return (pixels[y*100+x/8] & (0x80 >> (x & 7))) != 0;
    };
    const auto rendered = image(frame);
    assert(pixel(rendered, 114, 194) != pixel(rendered, 115, 194));
    const auto point = flat::mapPixel(frame.map.view, 47.5, 11.2);
    const int x = 14+int(lround(point.x)), y = 94+int(lround(point.y));
    assert(pixel(rendered, x, y) != pixel(rendered, x, y+6));
    assert(pixel(rendered, x, y+10) == pixel(rendered, x, y));
    assert(pixel(rendered, x, y+16) != pixel(rendered, x, y));
    checkBackground(frame);
    frame.manualPage = 1;
    frame.now += 181;
    const auto stale = image(frame);
    frame.ogn[0].lat = -23;
    frame.ogn[0].lon = -45;
    frame.ogn[0].altitude = 9999;
    assert(image(frame) == stale);
  }
  {
    flat::Snapshot clock;
    clock.config.widgets.forecast = false;
    clock.config.widgets.clock = true;
    std::tm utc = {};
    utc.tm_year = 126;
    utc.tm_mon = 11;
    utc.tm_mday = 6;
    utc.tm_hour = 16;
    utc.tm_min = 25;
    clock.now = timegm(&utc);
    const Pixels shown = image(clock);
    strcpy(clock.station, "MUST NOT BE SHOWN");
    strcpy(clock.config.title, "MUST NOT BE SHOWN");
    strcpy(clock.updated, "23:59:59");
    assert(image(clock) == shown);
    clock.now += 20;
    assert(image(clock) == shown);
    clock.now += 40;
    assert(image(clock) != shown);
    checkBackground(clock);
    clock.now = 0;
    assert(image(clock) != shown);
    if (argc > 1) {
      clock.now = timegm(&utc);
      std::ofstream output(std::string(argv[1])+"/bedienung-uhr.pbm", std::ios::binary);
      const Pixels pixels = image(clock);
      output << "P4\n800 480\n";
      for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }
  {
    flat::Snapshot snapshot;
    snapshot.config.widgets.forecast = false;
    snapshot.manualPage = 1;
    assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Status);
    strcpy(snapshot.station, "Teststation");
    strcpy(snapshot.status.wifiSsid, "Test-WLAN");
    strcpy(snapshot.status.wifiIp, "192.168.1.50");
    snapshot.status.wifiConnected = true;
    snapshot.status.wifiRssi = -65;
    snapshot.status.receiveProtocols = 7;
    snapshot.status.radioAvailable = true;
    snapshot.status.signal[0].received = true;
    snapshot.status.signal[0].rssi = -95;
    snapshot.status.signal[0].snr = 6;
    snapshot.status.signal[0].ageMs = 10000;
    const Pixels connected = image(snapshot);
    snapshot.config.background = flat::DisplayBackground::Black;
    const Pixels dark = image(snapshot);
    for (size_t i = 0; i < connected.size(); ++i) {
      const size_t x = i%100*8, y = i/100;
      // The settings summary itself names the selected background.
      if (x >= 416 && y >= 413 && y < 421) continue;
      assert(connected[i] == static_cast<uint8_t>(~dark[i]));
    }
    snapshot.config.background = flat::DisplayBackground::White;
    snapshot.status.wifiConnected = false;
    assert(image(snapshot) != connected);
    snapshot.status.wifiConnected = true;
    snapshot.status.wifiRssi = -85;
    assert(image(snapshot) != connected);
    snapshot.status.wifiRssi = -65;
    snapshot.status.receiveProtocols = 1;
    assert(image(snapshot) != connected);
    snapshot.status.receiveProtocols = 7;
    snapshot.status.signal[0].ageMs = flat::TARGET_TTL_MS;
    assert(image(snapshot) != connected);
    snapshot.status.signal[0].ageMs = 10000;
    snapshot.status.aircraftCount = 3;
    assert(image(snapshot) != connected);
    snapshot.status.aircraftCount = 0;
    snapshot.status.weatherStations = 1;
    assert(image(snapshot) != connected);
    snapshot.manualPage = -1;
    const Pixels automatic = image(snapshot);
    snapshot.status.weatherStations = 10;
    assert(image(snapshot) == automatic);
  }
  {
    flat::Snapshot ogn;
    ogn.config.widgets.forecast = false;
    ogn.now = 1728043230;
    const Pixels empty = image(ogn);
    ogn.config.ogn[0].enabled = true;
    strcpy(ogn.config.ogn[0].callsign, "FLRABC123");
    strcpy(ogn.config.favorites[0].match, "FLARM:ABC123");
    strcpy(ogn.config.favorites[0].label, "SYNTHETIC");
    flat::collectOgnFavorites(ogn);
    assert(image(ogn) == empty);
    ogn.ogn[0].available = ogn.ogn[0].hasAltitude = true;
    ogn.ogn[0].timestamp = ogn.now-30;
    ogn.ogn[0].altitude = 1524;
    flat::collectOgnFavorites(ogn);
    const Pixels online = image(ogn);
    assert(ogn.ognCount == 1 && online != empty);
    checkBackground(ogn);
    ogn.ogn[0].altitude = 0;
    assert(image(ogn) != online);
    ogn.ogn[0].hasAltitude = false;
    assert(image(ogn) != online);
    ogn.targetCount = 1;
    const auto compact = flat::makeLayout(ogn, 0);
    assert(compact.rowHeight == 198);
    checkBackground(ogn);
    ogn.targetCount = 0;
    ogn.now += 150;
    flat::collectOgnFavorites(ogn);
    assert(ogn.ognCount == 0 && image(ogn) == empty);
  }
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
  assert(config.version == 7 && config.enabled &&
         config.background == flat::DisplayBackground::White);
  assert(config.widgets.forecastView == flat::ForecastView::Periods);
  assert(!strcmp(config.title, legacy.title));
  assert(!memcmp(config.favorites, legacy.favorites, sizeof(config.favorites)));
  assert(config.protocols == 5 && config.targetTypes == 3 && config.favoritesOnly);
  assert(!config.radarWeather);
  assert(!memcmp(config.widgets.slots, legacy.widgets.slots, sizeof(config.widgets.slots)));
  assert(config.widgets.intervalSeconds == 60 && config.widgets.radarSlot == 12);
  assert(config.widgets.grid && !config.widgets.forecast);
  LegacyDisplayConfigV5 old = {};
  old.enabled = config.enabled;
  memcpy(old.favorites, config.favorites, sizeof(old.favorites));
  memcpy(old.title, config.title, sizeof(old.title));
  old.protocols = config.protocols;
  old.targetTypes = config.targetTypes;
  old.favoritesOnly = config.favoritesOnly;
  old.radarWeather = config.radarWeather;
  old.widgets = config.widgets;
  old.widgets.clock = true; // Simulate nonzero padding in pre-clock settings.
  for (auto mode : {flat::DisplayBackground::White, flat::DisplayBackground::Black,
                    flat::DisplayBackground::Alternating}) {
    old.version = mode == flat::DisplayBackground::Alternating ? 5 : 4;
    old.background = mode;
    const auto migrated = loadConfig(&old, sizeof(old));
    assert(migrated.version == 7 && migrated.background == mode);
    assert(!migrated.widgets.clock);
    assert(migrated.widgets.slots[11].station == 47800);
    assert(!strcmp(migrated.favorites[0].label, "Pilot"));
    assert(!migrated.ogn[0].enabled && !migrated.ogn[0].callsign[0]);
  }
  config.ogn[0].enabled = true;
  strcpy(config.ogn[0].callsign, "FNTABC123");
  config.background = flat::DisplayBackground::Alternating;
  config.widgets.forecastView = flat::ForecastView::Alternating;
  config.widgets.clock = true;
  const auto restored = loadConfig(&config, sizeof(config));
  assert(restored.background == flat::DisplayBackground::Alternating &&
         restored.widgets.forecastView == flat::ForecastView::Alternating);
  assert(restored.widgets.slots[11].station == 47800);
  assert(restored.version == 7 && restored.widgets.clock && restored.ogn[0].enabled &&
         !strcmp(restored.ogn[0].callsign, "FNTABC123"));
  config.version = 6;
  const auto migratedV6 = loadConfig(&config, sizeof(config));
  assert(migratedV6.version == 7 && !migratedV6.widgets.clock);
  assert(migratedV6.ogn[0].enabled && migratedV6.widgets.slots[11].station == 47800);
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
  std::tm clock = {};
  clock.tm_year = 126;
  clock.tm_mon = 11;
  clock.tm_mday = 5;
  snapshot.now = timegm(&clock);
  for (auto& day : snapshot.forecast.days) {
    strcpy(day.date, "2026-12-05");
    day.d2Hours = day.expectedHours = 24;
    day.low = 12;
    day.high = 25;
    day.wind = 12;
    day.gust = 25;
    day.code = 3;
    for (int i = 0; i < 3; ++i) {
      day.weatherCodes[i] = i == 1 ? 2 : 3;
      day.winds[i].valid = true;
      day.winds[i].speed = 10;
      day.winds[i].gust = 20;
      day.winds[i].direction = 90;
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
  {
    flat::Snapshot manual = snapshot;
    manual.manualPage = 0;
    const Pixels emptyRadar = image(manual);
    assert(emptyRadar != image(snapshot));
    manual.targetCount = 1;
    strcpy(manual.targets[0].id, "ABC123");
    manual.targets[0].lat = manual.lat;
    manual.targets[0].lon = manual.lon;
    const Pixels occupiedRadar = image(manual);
    assert(occupiedRadar != emptyRadar);
    flat::Snapshot automatic = manual;
    automatic.manualPage = -1;
    assert(image(automatic) == occupiedRadar);
    manual.manualPage = 1;
    const Pixels forecastWithReception = image(manual);
    assert(forecastWithReception != occupiedRadar);
    manual.targetCount = 0;
    assert(image(manual) == forecastWithReception);
    manual.elapsedMs = 120000;
    assert(image(manual) == forecastWithReception);
    manual.forecast.days[0].winds[1].speed += 25;
    assert(image(manual) != forecastWithReception);
    manual.notice.visible = true;
    strcpy(manual.notice.text, "Nachricht");
    automatic = manual;
    automatic.manualPage = -1;
    assert(image(manual) == image(automatic));
  }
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
  {
    snapshot.elapsedMs = 30000;
    const Pixels original = image(snapshot);
    flat::Snapshot changed = snapshot;
    {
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
    snapshot.forecast.days[1].clouds[0].cover[2] = 0;
    snapshot.now += 12*3600-1;
    const Pixels beforeNoon = image(snapshot);
    const auto morningKey = flat::displayPageKey(snapshot, flat::Layout());
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
    ++snapshot.now;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 1);
    assert(image(snapshot) != beforeNoon);
    assert(flat::displayPageKey(snapshot, flat::Layout()) != morningKey);
    snapshot.elapsedMs += 60000;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 1);
    snapshot.forecast.utcOffset = -3600;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
    snapshot.forecast.utcOffset = 0;
    snapshot.now += 12*3600;
    flat::rollForecast(snapshot.forecast, snapshot.now);
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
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
