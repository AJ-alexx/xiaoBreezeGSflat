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

WidgetPage widgetPage(const WidgetSettings& config, int targetCount, uint32_t elapsedMs,
                      int ognCount, bool manual) {
  WidgetPage page;
  const uint32_t interval = std::max(10u, unsigned(config.intervalSeconds))*1000;
  if (!manual && (targetCount || ognCount)) {
    const int radar = targetCount ? 1 : 0;
    page.pages = radar+ognCount;
    page.index = (elapsedMs/interval) % page.pages;
    if (radar && !page.index) page.kind = DisplayPageKind::Radar;
    else {
      page.kind = DisplayPageKind::Ogn;
      page.slots[0] = page.index-radar;
      page.count = 1;
    }
    return page;
  }
  int eligible[MAX_WIDGETS], count = 0;
  for (int i = 0; i < MAX_WIDGETS; ++i)
    if (config.slots[i].station) eligible[count++] = i;
  const int size = config.grid ? WIDGET_PAGE_SIZE : 1;
  const int widgetPages = (count+size-1)/size;
  const int forecastPages = !config.forecast ? 0 :
      config.forecastView == ForecastView::Alternating ? 2 : 1;
  const int weatherPages = forecastPages + (config.forecast ? 1 : 0);
  const int ognPages = ognCount;
  page.pages = std::max(1, widgetPages + weatherPages + ognPages + (config.clock ? 1 : 0));
  page.index = (elapsedMs/interval) % page.pages;
  if (page.index < widgetPages) {
    page.kind = DisplayPageKind::Widgets;
    for (int i = page.index*size; i < std::min(count, (page.index+1)*size); ++i)
      page.slots[page.count++] = eligible[i];
  } else if (page.index == widgetPages+weatherPages+ognPages && config.clock) {
    page.kind = DisplayPageKind::Clock;
  } else if (page.index >= widgetPages+weatherPages && ognCount) {
    page.kind = DisplayPageKind::Ogn;
    page.slots[0] = page.index-widgetPages-weatherPages;
    page.count = 1;
  } else if (config.forecast) {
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
