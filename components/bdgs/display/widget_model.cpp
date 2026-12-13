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

WidgetPage widgetPage(const WidgetSettings& config, int targetCount, uint32_t elapsedMs, int ognCount,
                      int dhvPages, int sitesPages) {
  WidgetPage page;
  if (targetCount) { page.kind = DisplayPageKind::Radar; return page; }
  int eligible[MAX_WIDGETS], count = 0;
  for (int i = 0; i < MAX_WIDGETS; ++i)
    if (config.slots[i].station) eligible[count++] = i;
  const int size = config.grid ? WIDGET_PAGE_SIZE : 1;
  const int widgetPages = (count+size-1)/size;
  const int forecastPages = !config.forecast ? 0 :
      config.forecastView == ForecastView::Alternating ? 2 : 1;
  const int weatherPages = forecastPages + ((config.hiddenPages & HIDE_CLOUDS) ? 0 : 1);
  const int ognPages = ognCount ? 1 : 0;
  const int sitesIntro = sitesPages && !(config.hiddenPages & HIDE_SITES_INTRO) ? 1 : 0;
  const int dhvIntro = dhvPages && !(config.hiddenPages & HIDE_DHV_INTRO) ? 1 : 0;
  // The launch-sites page follows the weather pages (forecast, then cloud
  // layers); with the forecast disabled it simply moves up like every other
  // optional page.
  const int sitesFirst = widgetPages + weatherPages;
  const int ognFirst = sitesFirst + sitesIntro + sitesPages;
  const int dhvFirst = ognFirst + ognPages;
  page.pages = std::max(1, dhvFirst + dhvIntro + dhvPages + (config.clock ? 1 : 0));
  const uint32_t interval = std::max(10u, unsigned(config.intervalSeconds))*1000;
  page.index = (elapsedMs/interval) % page.pages;
  if (page.index < widgetPages) {
    page.kind = DisplayPageKind::Widgets;
    for (int i = page.index*size; i < std::min(count, (page.index+1)*size); ++i)
      page.slots[page.count++] = eligible[i];
  } else if (page.index == dhvFirst+dhvIntro+dhvPages && config.clock) {
    page.kind = DisplayPageKind::Clock;
  } else if (page.index >= dhvFirst && dhvPages) {
    if (dhvIntro && page.index == dhvFirst) page.kind = DisplayPageKind::DhvIntro;
    else {
      page.kind = DisplayPageKind::Dhv;
      page.dhv = page.index-dhvFirst-dhvIntro;
    }
  } else if (page.index >= ognFirst && ognCount) {
    page.kind = DisplayPageKind::Ogn;
  } else if (page.index >= sitesFirst && sitesPages) {
    if (sitesIntro && page.index == sitesFirst) page.kind = DisplayPageKind::SitesIntro;
    else {
      page.kind = DisplayPageKind::Sites;
      page.sites = page.index-sitesFirst-sitesIntro;
    }
  } else if (weatherPages) {
    const int index = page.index-widgetPages;
    if (index < forecastPages) {
      page.kind = DisplayPageKind::Forecast;
      page.forecastView = config.forecastView == ForecastView::Alternating ?
          (index == 0 ? ForecastView::Daily : ForecastView::Periods) : config.forecastView;
    } else {
      page.kind = DisplayPageKind::Clouds;
    }
  }
  return page;
}

}  // namespace flat
