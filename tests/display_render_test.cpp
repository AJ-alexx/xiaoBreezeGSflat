#include "display_render.h"

#include <array>
#include <cassert>
#include <cstring>

#include "panel_render.inc"

using Pixels = std::array<uint8_t, 48000>;

static Pixels image(const flat::Snapshot& snapshot) {
  Pixels pixels;
  present(pixels.data(), snapshot);
  return pixels;
}

static void checkBackground(flat::Snapshot snapshot) {
  snapshot.config.darkBackground = false;
  const Pixels light = image(snapshot);
  snapshot.config.darkBackground = true;
  const Pixels dark = image(snapshot);
  for (size_t i = 0; i < light.size(); ++i)
    assert(light[i] == static_cast<uint8_t>(~dark[i]));
  assert(image(snapshot) == dark);
}

int main() {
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
  assert(config.version == 4 && config.enabled && !config.darkBackground);
  assert(config.widgets.forecastView == flat::ForecastView::Periods);
  assert(!strcmp(config.title, legacy.title));
  assert(!memcmp(config.favorites, legacy.favorites, sizeof(config.favorites)));
  assert(config.protocols == 5 && config.targetTypes == 3 && config.favoritesOnly);
  assert(!config.radarWeather);
  assert(!memcmp(config.widgets.slots, legacy.widgets.slots, sizeof(config.widgets.slots)));
  assert(config.widgets.intervalSeconds == 60 && config.widgets.radarSlot == 12);
  assert(config.widgets.grid && !config.widgets.forecast);
  config.darkBackground = true;
  config.widgets.forecastView = flat::ForecastView::Alternating;
  const auto restored = loadConfig(&config, sizeof(config));
  assert(restored.darkBackground && restored.widgets.forecastView == flat::ForecastView::Alternating);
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
    day.low = 2;
    day.high = 10;
    day.code = 0;
    for (int i = 0; i < 3; ++i) {
      day.weatherCodes[i] = 0;
      day.winds[i].valid = true;
      day.winds[i].speed = 10;
      day.winds[i].gust = 20;
      day.winds[i].direction = 90;
    }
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
  snapshot.forecast.available = false;
  checkBackground(snapshot);
  snapshot.notice.visible = true;
  strcpy(snapshot.notice.text, "Nachricht");
  checkBackground(snapshot);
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
