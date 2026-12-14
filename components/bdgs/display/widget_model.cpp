#include "widget_model.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace flat {

bool sameWidget(const WidgetConfig& a, const WidgetConfig& b) {
  return a.station == b.station && a.minutes == b.minutes && a.style == b.style &&
      a.unit == b.unit && !strcmp(a.timezone, b.timezone);
}

bool validTimezone(const char* zone) {
  const size_t length = strlen(zone);
  if (!length || length > 40 || zone[0] == '/' || zone[length-1] == '/' ||
      strstr(zone, "..") || strstr(zone, "//")) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(zone); *p; ++p)
    if (!isalnum(*p) && *p != '/' && *p != '_' && *p != '-' && *p != '+') return false;
  return true;
}

bool widgetStationId(const char* text, uint32_t& station) {
  station = 0;
  if (*text == 'w' || *text == 'W') ++text;
  if (!*text) return false;
  while (*text) {
    if (*text < '0' || *text > '9') return false;
    const unsigned digit = *text++-'0';
    if (station > (UINT32_MAX-digit)/10) return false;
    station = station*10+digit;
  }
  return station != 0;
}

bool widgetUrl(const WidgetConfig& config, char* output, size_t capacity) {
  if (!config.station || config.style > 3 || config.unit > 2 ||
      config.minutes < 30 || config.minutes > 360 || config.minutes % 30 ||
      !validTimezone(config.timezone)) return false;
  char zone[123];
  size_t used = 0;
  for (const char* p = config.timezone; *p; ++p) {
    if (*p == '+') { memcpy(zone+used, "%2B", 3); used += 3; }
    else zone[used++] = *p;
  }
  zone[used] = '\0';
  const char* units[] = {"kmh", "kt", "ms"};
  const int length = snprintf(output, capacity,
      "https://breezedude.de/widget/%lu.svg?style=%s&theme=light&t=%u&unit=%s&lang=de&tz=%s",
      static_cast<unsigned long>(config.station), (config.style & 1) ? "rose" : "timeline",
      unsigned(config.minutes), units[config.unit], zone);
  return length > 0 && static_cast<size_t>(length) < capacity;
}

uint8_t displayGroup(DisplayPageKind kind) {
  return kind == DisplayPageKind::ReceptionIntro ? GROUP_RECEPTION :
      kind == DisplayPageKind::StationsIntro ? GROUP_STATIONS :
      kind == DisplayPageKind::WeatherIntro ? GROUP_WEATHER :
      kind == DisplayPageKind::SitesIntro ? GROUP_SITES :
      kind == DisplayPageKind::DhvIntro ? GROUP_DHV : 0;
}

const char* displayGroupName(uint8_t group) {
  return group == GROUP_RECEPTION ? "Empfang" :
      group == GROUP_STATIONS ? "Wetterstationen" :
      group == GROUP_WEATHER ? "Wetterbericht" :
      group == GROUP_SITES ? "Fluggel\u00e4nde" :
      group == GROUP_DHV ? "DHV-XC" : "";
}

WidgetPage widgetPage(const WidgetSettings& config, int targetCount, uint32_t elapsedMs, int ognCount,
                      int dhvPages, int sitesPages, uint8_t closedGroups, bool manual) {
  WidgetPage page;
  if (targetCount) { page.kind = DisplayPageKind::Radar; return page; }
  int eligible[MAX_WIDGETS], count = 0;
  for (int i = 0; i < MAX_WIDGETS; ++i)
    if (config.slots[i].station) eligible[count++] = i;
  const int size = config.grid ? WIDGET_PAGE_SIZE : 1;
  int widgetPages = (count+size-1)/size;
  int forecastPages = !config.forecast ? 0 :
      config.forecastView == ForecastView::Alternating ? 2 : 1;
  int cloudPages = (config.hiddenPages & HIDE_CLOUDS) ? 0 : 1;
  // The images of the station and weather groups appear only while paging
  // manually; the automatic rotation keeps its previous pages.
  const int stationsIntro = manual && widgetPages ? 1 : 0;
  const int weatherIntro = manual && forecastPages+cloudPages ? 1 : 0;
  // A group can be closed only on its image page, so a switched-off image
  // leaves its group open.
  const bool sitesImage = sitesPages && !(config.hiddenPages & HIDE_SITES_INTRO);
  const bool dhvImage = dhvPages && !(config.hiddenPages & HIDE_DHV_INTRO);
  const bool sitesClosed = sitesImage && (closedGroups & GROUP_SITES);
  const bool dhvClosed = dhvImage && (closedGroups & GROUP_DHV);
  const int sitesIntro = sitesImage && (manual || !sitesClosed) ? 1 : 0;
  const int dhvIntro = dhvImage && (manual || !dhvClosed) ? 1 : 0;
  if (closedGroups & GROUP_STATIONS) widgetPages = 0;
  if (closedGroups & GROUP_WEATHER) forecastPages = cloudPages = 0;
  if (sitesClosed) sitesPages = 0;
  if (dhvClosed) dhvPages = 0;
  const int ognPages = ognCount ? 1 : 0;
  // The launch-sites page follows the weather pages (forecast, then cloud
  // layers); with the forecast disabled it simply moves up like every other
  // optional page.
  const int widgetFirst = stationsIntro;
  const int weatherFirst = widgetFirst + widgetPages;
  const int forecastFirst = weatherFirst + weatherIntro;
  const int sitesFirst = forecastFirst + forecastPages + cloudPages;
  const int ognFirst = sitesFirst + sitesIntro + sitesPages;
  const int dhvFirst = ognFirst + ognPages;
  const int clockFirst = dhvFirst + dhvIntro + dhvPages;
  page.pages = std::max(1, clockFirst + (config.clock ? 1 : 0));
  const uint32_t interval = std::max(10u, unsigned(config.intervalSeconds))*1000;
  page.index = (elapsedMs/interval) % page.pages;
  if (page.index < widgetFirst) {
    page.kind = DisplayPageKind::StationsIntro;
  } else if (page.index < weatherFirst) {
    page.kind = DisplayPageKind::Widgets;
    const int index = page.index-widgetFirst;
    for (int i = index*size; i < std::min(count, (index+1)*size); ++i)
      page.slots[page.count++] = eligible[i];
  } else if (page.index < forecastFirst) {
    page.kind = DisplayPageKind::WeatherIntro;
  } else if (page.index < sitesFirst) {
    const int index = page.index-forecastFirst;
    if (index < forecastPages) {
      page.kind = DisplayPageKind::Forecast;
      page.forecastView = config.forecastView == ForecastView::Alternating ?
          (index == 0 ? ForecastView::Daily : ForecastView::Periods) : config.forecastView;
    } else {
      page.kind = DisplayPageKind::Clouds;
    }
  } else if (page.index < ognFirst) {
    if (sitesIntro && page.index == sitesFirst) page.kind = DisplayPageKind::SitesIntro;
    else {
      page.kind = DisplayPageKind::Sites;
      page.sites = page.index-sitesFirst-sitesIntro;
    }
  } else if (page.index < dhvFirst) {
    page.kind = DisplayPageKind::Ogn;
  } else if (page.index < clockFirst) {
    if (dhvIntro && page.index == dhvFirst) page.kind = DisplayPageKind::DhvIntro;
    else {
      page.kind = DisplayPageKind::Dhv;
      page.dhv = page.index-dhvFirst-dhvIntro;
    }
  } else if (config.clock) {
    page.kind = DisplayPageKind::Clock;
  }
  return page;
}

}  // namespace flat
