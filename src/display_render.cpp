#include "display_render.h"

#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {

static constexpr uint16_t BLACK = 0x0000, WHITE = 0xFFFF;

static void smallText(Adafruit_GFX& g, int x, int y, const char* text,
                      int scale = 1, uint16_t color = BLACK) {
  g.setFont(nullptr);
  g.setTextSize(scale);
  g.setTextColor(color);
  g.setCursor(x, y);
  g.print(text);
}

static void titleText(Adafruit_GFX& g, int x, int baseline, const char* text,
                      int size = 12, uint16_t color = BLACK) {
  g.setFont(size == 24 ? &FreeSansBold24pt7b :
            size == 18 ? &FreeSansBold18pt7b : &FreeSansBold12pt7b);
  g.setTextSize(1);
  g.setTextColor(color);
  g.setCursor(x, baseline);
  g.print(text);
}

static void fitText(Adafruit_GFX& g, int x, int y, const char* raw, int width, int scale = 1) {
  char text[65];
  asciiText(text, sizeof(text), raw);
  const int limit = std::min(static_cast<int>(sizeof(text)-1), width / (6 * scale));
  if (limit < 1) return;
  if (static_cast<int>(strlen(text)) > limit) {
    text[limit] = '\0';
    if (limit >= 3) memcpy(text + limit - 3, "...", 3);
  }
  smallText(g, x, y, text, scale);
}

static void ageText(char* out, size_t size, uint32_t ageMs) {
  if (ageMs < 60000) snprintf(out, size, "vor %lus", static_cast<unsigned long>(ageMs / 1000));
  else snprintf(out, size, "vor %lumin", static_cast<unsigned long>(ageMs / 60000));
}

static void drawAircraft(Adafruit_GFX& g, int x, int y, uint8_t aircraft, float heading) {
  if (aircraft == 1) {
    g.fillCircle(x, y-3, 12, BLACK);
    g.fillRect(x-13, y-2, 27, 16, WHITE);
    g.fillCircle(x, y, 8, WHITE);
    g.drawLine(x-11, y-2, x, y+10, BLACK);
    g.drawLine(x+11, y-2, x, y+10, BLACK);
    g.fillCircle(x, y+8, 2, BLACK);
    g.drawLine(x, y+10, x, y+14, BLACK);
  } else if (aircraft == 2) {
    g.drawTriangle(x, y-12, x-12, y+2, x+12, y+2, BLACK);
    g.drawLine(x, y-10, x, y+13, BLACK);
    g.drawLine(x-5, y+6, x+5, y+6, BLACK);
  } else {
    const double a = (isfinite(heading) ? heading : 0) * 3.14159265358979323846 / 180;
    auto wingPoint = [&](int px, int py) -> Point {
      return Point(x + static_cast<int>(lround(px*cos(a)-py*sin(a))),
                   y + static_cast<int>(lround(px*sin(a)+py*cos(a))));
    };
    const Point nose = wingPoint(0, -13), tail = wingPoint(0, 12);
    const Point left = wingPoint(-12, 2), right = wingPoint(12, 2);
    const Point tl = wingPoint(-5, 10), tr = wingPoint(5, 10);
    g.drawLine(nose.x, nose.y, tail.x, tail.y, BLACK);
    g.drawLine(nose.x+1, nose.y, tail.x+1, tail.y, BLACK);
    g.drawLine(left.x, left.y, right.x, right.y, BLACK);
    g.drawLine(tl.x, tl.y, tr.x, tr.y, BLACK);
    if (aircraft == 6) {
      g.drawCircle(x, y, 9, BLACK);
    } else if (aircraft == 3) {
      g.fillCircle(x, y-4, 9, WHITE);
      g.drawCircle(x, y-4, 9, BLACK);
      g.drawRect(x-3, y+7, 7, 5, BLACK);
    }
  }
}

static void weatherSummary(char* out, size_t size, const Weather& weather) {
  char wind[45] = "Wind --", temp[24] = "T --";
  if (weather.hasWind) {
    snprintf(wind, sizeof(wind), "Wind %.0f / Boe %.0f km/h", weather.wind, weather.gust);
  }
  if (weather.hasTemp) snprintf(temp, sizeof(temp), "%.1f C", weather.temp);
  snprintf(out, size, "%s  |  %s", wind, temp);
}

static void weatherStrip(Adafruit_GFX& g, const Snapshot& snapshot) {
  smallText(g, 14, 63, "WETTERSTATIONEN", 1);
  if (!snapshot.weatherCount) {
    smallText(g, 14, 84, "Noch keine Wetterdaten empfangen");
    g.drawFastHLine(14, 124, 430, BLACK);
    return;
  }
  const int pages = (snapshot.weatherCount + 1) / 2;
  const int start = static_cast<int>(snapshot.sequence % pages) * 2;
  char line[96], prefix[38];
  for (int i = start; i < std::min(start + 2, snapshot.weatherCount); ++i) {
    const Weather& w = snapshot.weather[i];
    snprintf(prefix, sizeof(prefix), "%.18s", w.name[0] ? w.name : w.id);
    weatherSummary(line, sizeof(line), w);
    fitText(g, 14, 80 + (i-start)*21, prefix, 132);
    fitText(g, 149, 80 + (i-start)*21, line, 294);
  }
  g.drawFastHLine(14, 124, 430, BLACK);
}

static void radar(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  if (!snapshot.stationValid) {
    titleText(g, 35, 241, "Stationsposition fehlt");
    smallText(g, 35, 266, "Bitte im WLAN Stationsdaten speichern.");
    smallText(g, 35, 285, "Die Pilotenliste funktioniert trotzdem.");
    return;
  }
  constexpr int cx = 225, cy = 282, radius = 140;
  for (int ring = 1; ring <= 3; ++ring) g.drawCircle(cx, cy, radius*ring/3, BLACK);
  for (int offset = -radius; offset <= radius; offset += 10) {
    g.drawPixel(cx+offset, cy, BLACK);
    g.drawPixel(cx, cy+offset, BLACK);
  }
  smallText(g, cx-3, cy-radius-15, "N");
  smallText(g, cx-3, cy+radius+7, "S");
  smallText(g, cx-radius-18, cy-3, "W");
  smallText(g, cx+radius+12, cy-3, "O");
  char scale[40];
  snprintf(scale, sizeof(scale), "AUTOZOOM  RADIUS %.0f km", layout.rangeKm);
  smallText(g, 14, 134, scale);
  g.fillTriangle(cx, cy-7, cx-6, cy+5, cx+6, cy+5, BLACK);
  smallText(g, cx-21, cy+12, "Station");

  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Point p = layout.points[i];
    if (snapshot.targets[i].airborne) {
      drawAircraft(g, p.x, p.y, snapshot.targets[i].aircraft, snapshot.targets[i].heading);
    } else {
      g.drawRect(p.x-5, p.y-5, 11, 11, BLACK);
    }
  }
  int hiddenLabels = 0;
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const RadarLabel& label = layout.labels[i];
    if (!label.visible) {
      ++hiddenLabels;
      continue;
    }
    const Rect& r = label.rect;
    const Point& p = layout.points[i];
    g.drawLine(p.x, p.y, std::max(r.x, std::min(p.x, r.x+r.w-1)),
               std::max(r.y, std::min(p.y, r.y+r.h-1)), BLACK);
  }
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const RadarLabel& label = layout.labels[i];
    if (!label.visible) continue;
    const Rect& r = label.rect;
    g.fillRect(r.x, r.y, r.w, r.h, WHITE);
    smallText(g, r.x+4, r.y+4, label.text, label.scale);
  }
  if (hiddenLabels) {
    char hint[65];
    snprintf(hint, sizeof(hint), "%d Namen bei engem Abstand nur rechts", hiddenLabels);
    smallText(g, 14, 450, hint);
  }
}

static void pilotList(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  g.drawFastVLine(463, 62, 398, BLACK);
  char line[96];
  snprintf(line, sizeof(line), "PILOTEN %d", snapshot.targetCount);
  titleText(g, 479, 82, line);
  snprintf(line, sizeof(line), "%d/%d", layout.page+1, layout.pages);
  smallText(g, 758, 73, line);
  for (int row = 0; row < layout.visibleCount; ++row) {
    const int index = layout.visible[row];
    const Target& t = snapshot.targets[index];
    const int y = 96 + row * layout.rowHeight;
    const int rank = layout.favoriteRank[index];
    const int scale = layout.rowHeight >= 80 ? 3 : 2;
    const int indent = rank < FAVORITES ? 30 : 0;
    g.drawFastHLine(479, y-3, 304, BLACK);
    if (rank < FAVORITES) {
      g.fillRoundRect(479, y+1, 23, 18, 3, BLACK);
      char badge[] = {static_cast<char>('1' + rank), '\0'};
      smallText(g, 487, y+6, badge, 1, WHITE);
    }
    fitText(g, 479+indent, y+3, targetName(snapshot, index), 304-indent, scale);
    char altitude[20] = "--", range[24] = "--";
    if (t.airborne) snprintf(altitude, sizeof(altitude), "%.0fm", t.altitude);
    if (snapshot.stationValid) {
      snprintf(range, sizeof(range), "%.1fkm",
               distanceKm(snapshot.lat, snapshot.lon, t.lat, t.lon));
    }
    if (layout.rowHeight < 48) {
      if (t.airborne) snprintf(line, sizeof(line), "%s %+.1fm/s %s", altitude, t.climb, range);
      else snprintf(line, sizeof(line), "Boden  %s", range);
      smallText(g, 479, y+23, line);
      char age[20];
      ageText(age, sizeof(age), t.ageMs);
      smallText(g, 722, y+23, age);
    } else {
      if (t.airborne) snprintf(line, sizeof(line), "%s %+.1fm/s %s", altitude, t.climb, range);
      else snprintf(line, sizeof(line), "Boden  %s", range);
      smallText(g, 479, y+scale*8+9, line);
      if (layout.rowHeight >= 80) {
        const char* protocol = t.protocol == 1 ? "FLARM" : t.protocol == 2 ? "ADS-L" : "FANET";
        char age[20];
        ageText(age, sizeof(age), t.ageMs);
        snprintf(line, sizeof(line), "%s %s  %s", protocol, t.id, age);
        smallText(g, 479, y+scale*8+27, line);
        if (t.airborne) {
          snprintf(line, sizeof(line), "%.0f km/h  Kurs %.0f Grad", t.speed, t.heading);
          smallText(g, 479, y+scale*8+43, line);
        }
      }
    }
  }
}

static void singleWeather(Adafruit_GFX& g, const Weather& w) {
  g.drawRoundRect(12, 68, 776, 382, 8, BLACK);
  fitText(g, 30, 86, w.name[0] ? w.name : w.id, 730, 3);
  char line[80], age[20];
  ageText(age, sizeof(age), w.ageMs);
  snprintf(line, sizeof(line), "FANET %s  |  %s", w.id, age);
  smallText(g, 30, 119, line);
  smallText(g, 35, 162, "WIND", 2);
  if (w.hasWind) snprintf(line, sizeof(line), "%.1f km/h", w.wind);
  else snprintf(line, sizeof(line), "-- km/h");
  titleText(g, 30, 223, line, 24);
  if (w.hasWind) snprintf(line, sizeof(line), "Boeen  %.1f km/h", w.gust);
  else snprintf(line, sizeof(line), "Boeen  --");
  smallText(g, 35, 253, line, 2);
  if (w.hasWind) snprintf(line, sizeof(line), "Wind aus %.0f Grad", w.direction);
  else snprintf(line, sizeof(line), "Windrichtung --");
  smallText(g, 35, 285, line, 2);
  constexpr int cx = 625, cy = 227, r = 68;
  g.drawCircle(cx, cy, r, BLACK);
  g.drawCircle(cx, cy, r-2, BLACK);
  smallText(g, cx-6, cy-r-24, "N", 2);
  smallText(g, cx-6, cy+r+9, "S", 2);
  smallText(g, cx-r-26, cy-7, "W", 2);
  smallText(g, cx+r+13, cy-7, "O", 2);
  if (w.hasWind) {
    const double a = w.direction * 3.14159265358979323846 / 180;
    const int sx = static_cast<int>(lround(48*sin(a)));
    const int sy = static_cast<int>(lround(-48*cos(a)));
    g.drawLine(cx+sx, cy+sy, cx-sx, cy-sy, BLACK);
    g.drawLine(cx+sx+1, cy+sy, cx-sx+1, cy-sy, BLACK);
    g.fillTriangle(cx-sx, cy-sy,
        cx-static_cast<int>(sx*0.55)-static_cast<int>(sy*0.2),
        cy-static_cast<int>(sy*0.55)+static_cast<int>(sx*0.2),
        cx-static_cast<int>(sx*0.55)+static_cast<int>(sy*0.2),
        cy-static_cast<int>(sy*0.55)-static_cast<int>(sx*0.2), BLACK);
  }
  g.drawFastHLine(30, 334, 740, BLACK);
  const char* labels[] = {"TEMPERATUR", "FEUCHTE", "LUFTDRUCK"};
  for (int i = 0; i < 3; ++i) {
    const int x = 35 + i*248;
    smallText(g, x, 350, labels[i], 2);
    if (i == 0) {
      if (w.hasTemp) snprintf(line, sizeof(line), "%.1f C", w.temp);
      else snprintf(line, sizeof(line), "-- C");
    } else if (i == 1) {
      if (w.hasHumidity) snprintf(line, sizeof(line), "%.0f %%", w.humidity);
      else snprintf(line, sizeof(line), "-- %%");
    } else {
      if (w.hasPressure) snprintf(line, sizeof(line), "%.1f", w.pressure);
      else snprintf(line, sizeof(line), "--");
    }
    titleText(g, x-3, 405, line, 18);
    if (i == 2) smallText(g, x, 420, "hPa");
  }
}

static void weatherDashboard(Adafruit_GFX& g, const Snapshot& snapshot) {
  if (!snapshot.weatherCount) {
    titleText(g, 70, 224, "Bereit fuer den naechsten Flug", 18);
    smallText(g, 166, 257, "Warte auf Piloten oder Wetterstationen...", 2);
    smallText(g, 170, 303, "FANET / FLARM / ADS-L gemaess WLAN-Einstellungen");
    return;
  }
  if (snapshot.weatherCount == 1) {
    singleWeather(g, snapshot.weather[0]);
    return;
  }
  const int perPage = std::min(6, snapshot.weatherCount);
  const int pages = (snapshot.weatherCount + perPage - 1) / perPage;
  const int page = static_cast<int>(snapshot.sequence % pages);
  const int start = page * perPage;
  const int shown = std::min(perPage, snapshot.weatherCount-start);
  const int columns = shown == 1 ? 1 : 2;
  const int rows = (shown + columns - 1) / columns;
  const int width = 776 / columns, height = 383 / rows;
  for (int n = 0; n < shown; ++n) {
    const Weather& w = snapshot.weather[start+n];
    const int x = 12 + n%columns * width, y = 68 + n/columns * height;
    g.drawRoundRect(x, y, width-8, height-8, 8, BLACK);
    fitText(g, x+16, y+14, w.name[0] ? w.name : w.id, width-40, shown <= 2 ? 3 : 2);
    char line[100], age[20];
    ageText(age, sizeof(age), w.ageMs);
    snprintf(line, sizeof(line), "FANET %s  |  %s", w.id, age);
    smallText(g, x+16, y+(shown <= 2 ? 44 : 36), line);
    const int top = y + (shown == 1 ? 100 : shown == 2 ? 85 : 58);
    const int big = shown == 1 ? 24 : shown == 2 ? 18 : 12;
    if (w.hasWind) snprintf(line, sizeof(line), "Wind %.1f km/h", w.wind);
    else snprintf(line, sizeof(line), "Wind --");
    if (shown >= 3) fitText(g, x+16, top-12, line, width-40, 2);
    else titleText(g, x+16, top, line, big);
    const int step = shown == 1 ? 52 : shown == 2 ? 42 : rows == 2 ? 26 : 20;
    if (w.hasWind) snprintf(line, sizeof(line), "Boeen %.1f km/h   aus %.0f Grad", w.gust, w.direction);
    else snprintf(line, sizeof(line), "Boeen / Richtung --");
    fitText(g, x+16, top+step-8, line, width-40, shown == 1 ? 2 : 1);
    if (w.hasTemp) snprintf(line, sizeof(line), "Temperatur %.1f C", w.temp);
    else snprintf(line, sizeof(line), "Temperatur --");
    fitText(g, x+16, top+2*step-8, line, width-40, shown <= 2 ? 2 : 1);
    char hum[24] = "Feuchte --", pressure[24] = "Luftdruck --";
    if (w.hasHumidity) snprintf(hum, sizeof(hum), "Feuchte %.0f%%", w.humidity);
    if (w.hasPressure) snprintf(pressure, sizeof(pressure), "%.1f hPa", w.pressure);
    snprintf(line, sizeof(line), "%s  |  %s", hum, pressure);
    fitText(g, x+16, top+3*step-8, line, width-40, shown == 1 ? 2 : 1);
  }
  char pageLabel[48];
  snprintf(pageLabel, sizeof(pageLabel), "Wetter %d/%d", page+1, pages);
  smallText(g, 680, 450, pageLabel);
}

void renderDisplay(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  g.setTextWrap(false);
  g.fillScreen(WHITE);
  g.fillRect(0, 0, 800, 54, BLACK);
  titleText(g, 16, 34, snapshot.targetCount ? "BREEZE / FLUGRADAR" : "BREEZE / WETTER", 12, WHITE);
  char line[80];
  snprintf(line, sizeof(line), "%.15s  |  %d Wetter", snapshot.station, snapshot.weatherCount);
  smallText(g, 526, 13, line, 1, WHITE);
  smallText(g, 526, 33, "NORD OBEN  /  LIVE ALLE 10 s", 1, WHITE);
  if (snapshot.targetCount) {
    weatherStrip(g, snapshot);
    radar(g, snapshot, layout);
    pilotList(g, snapshot, layout);
  } else {
    weatherDashboard(g, snapshot);
  }
  g.drawFastHLine(0, 464, 800, BLACK);
  smallText(g, 14, 470, "Hoehe MSL | Ziele <2min, Wetter <15min | Kein Kollisionswarner");
}

}  // namespace flat
