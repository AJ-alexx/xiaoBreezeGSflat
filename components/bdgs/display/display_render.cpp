#include "display_render.h"

#include <Fonts/FlatSansBold12pt.h>
#include <Fonts/FlatSansBold18pt.h>
#include <Fonts/FlatSansBold24pt.h>
#include "panel_text.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {

static constexpr uint16_t BLACK = 0x0000, WHITE = 0xFFFF;
static const uint8_t BAYER[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static void encodedSmallText(Adafruit_GFX& g, int x, int y, const char* text,
                      int scale = 1, uint16_t color = BLACK) {
  g.setFont(nullptr);
  g.cp437(true);
  g.setTextSize(scale);
  g.setTextColor(color);
  g.setCursor(x, y);
  g.print(text);
}

static void smallText(Adafruit_GFX& g, int x, int y, const char* text,
                      int scale = 1, uint16_t color = BLACK) {
  char encoded[256];
  panelText(encoded, sizeof(encoded), text, PanelEncoding::Fixed);
  encodedSmallText(g, x, y, encoded, scale, color);
}

static void titleText(Adafruit_GFX& g, int x, int baseline, const char* text,
                      int size = 12, uint16_t color = BLACK) {
  char encoded[256];
  panelText(encoded, sizeof(encoded), text, PanelEncoding::Latin1);
  g.setFont(size == 24 ? &FlatSansBold24pt :
            size == 18 ? &FlatSansBold18pt : &FlatSansBold12pt);
  g.setTextSize(1);
  g.setTextColor(color);
  g.setCursor(x, baseline);
  g.print(encoded);
}

static void fitText(Adafruit_GFX& g, int x, int y, const char* raw, int width, int scale = 1) {
  char text[129];
  panelText(text, sizeof(text), raw, PanelEncoding::Fixed);
  const int limit = std::min(static_cast<int>(sizeof(text)-1), width / (6 * scale));
  if (limit < 1) return;
  if (static_cast<int>(strlen(text)) > limit) {
    text[limit] = '\0';
    if (limit >= 3) memcpy(text + limit - 3, "...", 3);
  }
  encodedSmallText(g, x, y, text, scale);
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

static void drawPedestrian(Adafruit_GFX& g, int x, int y) {
  g.fillCircle(x+2, y-11, 3, BLACK);
  g.drawLine(x+1, y-6, x-2, y+2, BLACK);
  g.drawLine(x+2, y-6, x-1, y+2, BLACK);
  g.drawLine(x, y-3, x-7, y, BLACK);
  g.drawLine(x-7, y, x-10, y-4, BLACK);
  g.drawLine(x+1, y-3, x+7, y+1, BLACK);
  g.drawLine(x+7, y+1, x+10, y-1, BLACK);
  g.drawLine(x-2, y+2, x-7, y+12, BLACK);
  g.drawLine(x-2, y+2, x+5, y+7, BLACK);
  g.drawLine(x+5, y+7, x+8, y+13, BLACK);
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

static void drawTrails(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Target& target = snapshot.targets[i];
    if (!target.airborne) continue;
    for (int j = 1; j < target.trailCount; ++j) {
      const TrailPoint& a = target.trail[j-1];
      const TrailPoint& b = target.trail[j];
      if (a.ageMs > TRAIL_TTL_MS || b.ageMs > a.ageMs) continue;
      Point start = projectPosition(snapshot, a.lat, a.lon, layout.rangeKm);
      Point end = projectPosition(snapshot, b.lat, b.lon, layout.rangeKm);
      if (!clipRadarSegment(start, end)) continue;
      const int dx = abs(end.x-start.x), sx = start.x < end.x ? 1 : -1;
      const int dy = -abs(end.y-start.y), sy = start.y < end.y ? 1 : -1;
      int error = dx+dy, step = 0;
      for (;;) {
        const int xx = start.x-225, yy = start.y-282;
        if (xx*xx+yy*yy <= 140*140 && step % 4 < (a.ageMs > 90000 ? 1 : 3))
          g.drawPixel(start.x, start.y, BLACK);
        if (start.x == end.x && start.y == end.y) break;
        const int twice = 2*error;
        if (twice >= dy) { error += dy; start.x += sx; }
        if (twice <= dx) { error += dx; start.y += sy; }
        ++step;
      }
    }
  }
}

static void radar(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  if (!snapshot.stationValid) {
    titleText(g, 35, 241, "Stationsposition fehlt");
    smallText(g, 35, 266, "Bitte im WLAN Stationsdaten speichern.");
    smallText(g, 35, 285, "Die Pilotenliste funktioniert trotzdem.");
    return;
  }
  constexpr int cx = 225, cy = 282, radius = 140;
  for (int ring = 1; ring <= 4; ++ring) g.drawCircle(cx, cy, radius*ring/4, BLACK);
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
  drawTrails(g, snapshot, layout);
  for (const RangeLabel& label : layout.ranges) {
    g.fillRect(label.rect.x, label.rect.y, label.rect.w, label.rect.h, WHITE);
    smallText(g, label.rect.x+4, label.rect.y+4, label.text, label.scale);
  }
  g.fillTriangle(cx, cy-7, cx-6, cy+5, cx+6, cy+5, BLACK);
  smallText(g, cx-21, cy+12, "Station");

  for (int i = 0; i < snapshot.targetCount; ++i) {
    const Point p = layout.points[i];
    if (isPedestrian(snapshot.targets[i])) {
      drawPedestrian(g, p.x, p.y);
    } else if (snapshot.targets[i].airborne || snapshot.targets[i].aircraft != 0) {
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
      else snprintf(line, sizeof(line), "%s  %s", isPedestrian(t) ? "Zu Fuss" : "Boden", range);
      smallText(g, 479, y+23, line);
      char age[20];
      ageText(age, sizeof(age), t.ageMs);
      smallText(g, 722, y+23, age);
    } else {
      if (t.airborne) snprintf(line, sizeof(line), "%s %+.1fm/s %s", altitude, t.climb, range);
      else snprintf(line, sizeof(line), "%s  %s", isPedestrian(t) ? "Zu Fuss" : "Boden", range);
      smallText(g, 479, y+scale*8+9, line);
      if (layout.rowHeight >= 80) {
        const char* sources[] = {"?", "FANET", "FLARM", "FANET+FLARM",
                                "ADS-L", "FANET+ADS-L", "FLARM+ADS-L", "FANET+FLARM+ADS-L"};
        const unsigned mask = t.sourceMask ? t.sourceMask : (1u << t.protocol);
        const char* protocol = sources[mask & 7];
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
  const char* labels[] = {"TEMPERATUR", "LUFTDRUCK"};
  for (int i = 0; i < 2; ++i) {
    const int x = 35 + i*390;
    smallText(g, x, 350, labels[i], 2);
    if (i == 0) {
      if (w.hasTemp) snprintf(line, sizeof(line), "%.1f C", w.temp);
      else snprintf(line, sizeof(line), "-- C");
    } else {
      if (w.hasPressure) snprintf(line, sizeof(line), "%.1f", w.pressure);
      else snprintf(line, sizeof(line), "--");
    }
    titleText(g, x-3, 414, line, 24);
    if (i == 1) smallText(g, x, 436, "hPa");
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
    const int step = shown == 1 ? 52 : shown == 2 ? 42 : rows == 2 ? 26 : 18;
    if (w.hasWind) snprintf(line, sizeof(line), "Boeen %.1f km/h   aus %.0f Grad", w.gust, w.direction);
    else snprintf(line, sizeof(line), "Boeen / Richtung --");
    fitText(g, x+16, top+step-8, line, width-40, shown == 1 ? 2 : 1);
    if (w.hasTemp) snprintf(line, sizeof(line), "Temperatur %.1f C", w.temp);
    else snprintf(line, sizeof(line), "Temperatur --");
    fitText(g, x+16, top+2*step-8, line, width-40, shown <= 2 ? 2 : 1);
    if (w.hasPressure) snprintf(line, sizeof(line), "Luftdruck %.1f hPa", w.pressure);
    else snprintf(line, sizeof(line), "Luftdruck --");
    fitText(g, x+16, top+3*step-8, line, width-40, shown == 1 ? 2 : 1);
  }
  char pageLabel[48];
  snprintf(pageLabel, sizeof(pageLabel), "Wetter %d/%d", page+1, pages);
  smallText(g, 680, 450, pageLabel);
}

static void forecastIcon(Adafruit_GFX& g, int x, int y, int code, int divisor = 1) {
  const auto p = [divisor](int value) { return static_cast<int>(lround(double(value)/divisor)); };
  const auto line = [&](int x1, int y1, int x2, int y2) {
    g.drawLine(x+p(x1), y+p(y1), x+p(x2), y+p(y2), BLACK);
  };
  const auto circle = [&](int dx, int dy, int radius) {
    g.drawCircle(x+p(dx), y+p(dy), p(radius), BLACK);
  };
  const auto fillCircle = [&](int dx, int dy, int radius, uint16_t color) {
    g.fillCircle(x+p(dx), y+p(dy), p(radius), color);
  };
  const auto fillRoundRect = [&](int dx, int dy, int w, int h, int radius, uint16_t color) {
    g.fillRoundRect(x+p(dx), y+p(dy), p(w), p(h), p(radius), color);
  };
  if (code < 0) {
    if (divisor == 1) titleText(g, x-12, y+15, "?", 24);
    else smallText(g, x-5, y-6, "?", 2);
    return;
  }
  if (code <= 2) {
    circle(-18, -15, 23);
    circle(-18, -15, 22);
    for (int i = 0; i < 8; ++i) {
      const double angle = i * 3.14159265358979323846 / 4;
      line(-18+int(30*cos(angle)), -15+int(30*sin(angle)),
           -18+int(39*cos(angle)), -15+int(39*sin(angle)));
    }
    if (code == 0) return;
  }
  fillCircle(-23, 3, 21, BLACK);
  fillCircle(2, -13, 30, BLACK);
  fillCircle(31, 5, 23, BLACK);
  fillRoundRect(-40, 0, 91, 29, 13, BLACK);
  fillCircle(-23, 3, 18, WHITE);
  fillCircle(2, -13, 27, WHITE);
  fillCircle(31, 5, 20, WHITE);
  fillRoundRect(-37, 0, 85, 26, 10, WHITE);
  if (code == 45 || code == 48) {
    for (int row = 0; row < 3; ++row)
      g.drawFastHLine(x+p(-45), y+p(36+row*8), p(92), BLACK);
  } else if (code >= 51 && code < 95) {
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    for (int i = -1; i <= 1; ++i) {
      const int xx = i*28;
      if (snow) {
        line(xx-5, 39, xx+5, 49);
        line(xx+5, 39, xx-5, 49);
        g.drawFastVLine(x+p(xx), y+p(37), p(15), BLACK);
      } else {
        line(xx+4, 36, xx-3, 51);
        line(xx+5, 36, xx-2, 51);
      }
    }
  } else if (code >= 95) {
    g.fillTriangle(x+p(4), y+p(30), x+p(-13), y+p(52), x+p(5), y+p(48), BLACK);
    g.fillTriangle(x+p(5), y+p(46), x+p(-5), y+p(70), x+p(18), y+p(43), BLACK);
  }
}

static void forecastStamp(Adafruit_GFX& g, const Forecast& forecast) {
  char line[128];
  if (forecast.error[0]) snprintf(line, sizeof(line), "Abruf fehlgeschlagen: %.90s", forecast.error);
  else if (forecast.stale) snprintf(line, sizeof(line), "ACHTUNG: gespeicherte Vorhersage ist aelter als 3 Stunden");
  else {
    time_t local = static_cast<time_t>(forecast.fetchedAt + forecast.utcOffset);
    struct tm stamp;
    gmtime_r(&local, &stamp);
    strftime(line, sizeof(line), "3 Tage am Stationsstandort | Abruf %d.%m. %H:%M Ortszeit", &stamp);
  }
  fitText(g, 16, 68, line, 770);
}

static void forecastDashboard(Adafruit_GFX& g, const Snapshot& snapshot, ForecastView view) {
  const Forecast& forecast = snapshot.forecast;
  if (!forecast.available) {
    titleText(g, 26, 115, "Wettervorhersage", 24);
    forecastIcon(g, 108, 225, -1);
    fitText(g, 200, 190, forecast.fetching ? "Modelldaten werden geladen ..." :
        forecast.error, 565, 2);
    fitText(g, 200, 236, "Stationsposition, WLAN und Internet erforderlich", 565);
    fitText(g, 200, 262, "Wetter / Thermik: ICON; Sichtweite auch GFS", 565);
    return;
  }
  char line[128];
  forecastStamp(g, forecast);
  for (int i = 0; i < 3; ++i) {
    const ForecastDay& day = forecast.days[i];
    const int x = 14+i*263;
    g.drawRoundRect(x, 92, 248, 338, 10, BLACK);
    snprintf(line, sizeof(line), "%.2s.%.2s.", day.date+8, day.date+5);
    titleText(g, x+16, 124, line, 18);
    fitText(g, x+16, 139, forecastModel(day), 218);
    const int hours = day.d2Hours+day.euHours;
    if (hours) {
      snprintf(line, sizeof(line), "%.0f / %.0f \xc2\xb0" "C", day.low, day.high);
      titleText(g, x+16, 174, line, 18);
      snprintf(line, sizeof(line), "Regen %.1f mm", day.rain);
      smallText(g, x+16, 183, line);
      snprintf(line, sizeof(line), "Wind 10m: Max %.0f / B\xc3\xb6" "e %.0f km/h", day.wind, day.gust);
      fitText(g, x+16, 195, line, 218);
      static const char* const labels[] = {"08:00 morgens", "12:00 mittags", "18:00 abends"};
      const bool daily = view == ForecastView::Daily;
      if (daily) {
        forecastIcon(g, x+124, 243, day.code, 2);
        fitText(g, x+16, 281, weatherText(day.code), 218, 2);
      }
      for (int slot = 0; slot < 3; ++slot) {
        const ForecastWind& wind = day.winds[slot];
        const int y = daily ? 306+slot*34 : 208+slot*68;
        g.drawFastHLine(x+16, y-3, 216, BLACK);
        if (daily) {
          snprintf(line, sizeof(line), "%02d:00", FORECAST_PERIOD_HOURS[slot]);
          smallText(g, x+16, y, line);
        } else {
          smallText(g, x+16, y, labels[slot]);
          forecastIcon(g, x+42, y+30, day.weatherCodes[slot], 3);
          fitText(g, x+77, y+18, weatherText(day.weatherCodes[slot]), 158, 2);
        }
        if (wind.valid && wind.speed > 0) {
          // Meteorological direction is where wind comes from; the arrow shows flow.
          const double angle = (wind.direction+180) * 3.14159265358979323846 / 180;
          const int dx = static_cast<int>(lround(8*sin(angle)));
          const int dy = static_cast<int>(lround(-8*cos(angle)));
          const int cx = x+27, cy = y+(daily ? 20 : 56);
          g.drawLine(cx-dx, cy-dy, cx+dx, cy+dy, BLACK);
          g.drawLine(cx+dx, cy+dy, cx+dx/3-dy/2, cy+dy/3+dx/2, BLACK);
          g.drawLine(cx+dx, cy+dy, cx+dx/3+dy/2, cy+dy/3-dx/2, BLACK);
        }
        if (wind.valid) {
          if (wind.speed > 0)
            snprintf(line, sizeof(line), "aus %s %d Grad", forecastWindDirection(wind.direction),
                     static_cast<int>(lroundf(wind.direction)) % 360);
          else snprintf(line, sizeof(line), "windstill");
          fitText(g, x+77, y+(daily ? 16 : 38), line, 158);
          snprintf(line, sizeof(line), daily ? "%.0f/%.0f km/h" : "%.0f/%.0f", wind.speed, wind.gust);
          smallText(g, x+(daily ? 77 : 48), y+(daily ? 0 : 48), line, daily ? 1 : 2);
          if (!daily) smallText(g, x+150, y+55, "km/h");
        } else {
          smallText(g, x+77, y+(daily ? 16 : 48), "Winddaten fehlen");
        }
      }
      snprintf(line, sizeof(line), "%d/%d Stunden%s", hours, day.expectedHours,
               hours < day.expectedHours ? " - unvollstaendig" : "");
      fitText(g, x+16, 414, line, 218);
    } else fitText(g, x+16, 336, "Noch keine Modelldaten", 218);
  }
  smallText(g, 16, 445, "10m-Wind/B\xc3\xb6" "en km/h | 08/12/18 Uhr Ortszeit | Pfeil: Str\xc3\xb6mungsrichtung");
}

static void forecastCard(Adafruit_GFX& g, int x, int y, const char* label,
                         const char* value, const char* detail, const char* more = "") {
  g.drawRoundRect(x, y, 242, 130, 9, BLACK);
  titleText(g, x+14, y+29, label);
  titleText(g, x+14, y+73, value, 18);
  fitText(g, x+14, y+84, detail, 214, 2);
  fitText(g, x+14, y+112, more, 214);
}

static void thermalDashboard(Adafruit_GFX& g, const ForecastDay& day) {
  char value[48], detail[48], more[64];
  if (day.thermalHours) snprintf(value, sizeof(value), "%.0f m", day.thermalHeight);
  else snprintf(value, sizeof(value), "-- m");
  snprintf(more, sizeof(more), "%s | %u/%u Tagstunden", forecastSource(day.thermalSource),
           unsigned(day.thermalHours), unsigned(day.daylightHours));
  forecastCard(g, 16, 116, "Thermikh\xc3\xb6he (max)", value, "\xc3\xbc" "ber Grund", more);
  if (day.thermalHours) snprintf(value, sizeof(value), "%.1f m/s", day.thermalVelocity);
  else snprintf(value, sizeof(value), "-- m/s");
  forecastCard(g, 278, 116, "Thermikskala w*", value, "keine Steigrate", "Konvektive Geschwindigkeit");
  if (day.thermalHour >= 0) snprintf(value, sizeof(value), "%02d Uhr", day.thermalHour);
  else snprintf(value, sizeof(value), "--");
  forecastCard(g, 540, 116, "Modellstunde", value, day.thermalHours ? "bei Tagesmaximum" : "Daten fehlen",
               day.inversion ? "Inversion im Modellprofil" : "Trockenes Luftpaket");
  g.drawRoundRect(16, 260, 766, 40, 7, BLACK);
  fitText(g, 30, 273, "Tages-Sch\xc3\xa4tzung - keine garantierte nutzbare Flugh\xc3\xb6he", 738, 2);
  ForecastWind wind = day.thermalHours ? day.thermalWind : day.winds[1];
  if (wind.valid) {
    snprintf(value, sizeof(value), "%.0f / %.0f", wind.speed, wind.gust);
    if (wind.speed > 0) {
      snprintf(detail, sizeof(detail), "km/h aus %s", forecastWindDirection(wind.direction));
      snprintf(more, sizeof(more), "%.0f\xc2\xb0 | Wind / B\xc3\xb6" "en", wind.direction);
    } else {
      snprintf(detail, sizeof(detail), "km/h | windstill");
      snprintf(more, sizeof(more), "Wind / B\xc3\xb6" "en");
    }
  } else {
    snprintf(value, sizeof(value), "-- / --");
    snprintf(detail, sizeof(detail), "Winddaten fehlen");
    more[0] = '\0';
  }
  forecastCard(g, 16, 310, "10m-Wind / B\xc3\xb6" "en", value, detail, more);
  if (day.upperWind.valid) {
    snprintf(value, sizeof(value), "%.0f km/h", day.upperWind.speed);
    if (day.upperWind.speed > 0) {
      snprintf(detail, sizeof(detail), "aus %s", forecastWindDirection(day.upperWind.direction));
      snprintf(more, sizeof(more), "%.0f\xc2\xb0 | Druckniveau 850 hPa", day.upperWind.direction);
    } else {
      snprintf(detail, sizeof(detail), "windstill");
      snprintf(more, sizeof(more), "Druckniveau 850 hPa");
    }
  } else {
    snprintf(value, sizeof(value), "-- km/h");
    snprintf(detail, sizeof(detail), "Winddaten fehlen");
    more[0] = '\0';
  }
  forecastCard(g, 278, 310, "Wind in 850 hPa", value, detail, more);
  const bool hasTemperature = day.thermalHours || day.sight[1].valid;
  const float temperature = day.thermalHours ? day.thermalTemperature : day.sight[1].temperature;
  const bool hasDewPoint = day.thermalHours ? day.hasThermalDewPoint : day.sight[1].hasDewPoint;
  const float dewPoint = day.thermalHours ? day.thermalDewPoint : day.sight[1].dewPoint;
  if (hasTemperature) snprintf(value, sizeof(value), "%.0f \xc2\xb0" "C", temperature);
  else snprintf(value, sizeof(value), "-- \xc2\xb0" "C");
  if (hasDewPoint) snprintf(detail, sizeof(detail), "Tau %.0f \xc2\xb0" "C", dewPoint);
  else snprintf(detail, sizeof(detail), "Taupunkt fehlt");
  forecastCard(g, 540, 310, "Temperatur", value, detail,
               day.thermalHours ? "Bei der Modellstunde" : "Um 12 Uhr Ortszeit");
}

static void visibilityDashboard(Adafruit_GFX& g, const ForecastDay& day) {
  char value[48];
  for (int i = 0; i < 3; ++i) {
    const int x = 16+i*262;
    const ForecastSight& sight = day.sight[i];
    g.drawRoundRect(x, 116, 242, 150, 9, BLACK);
    snprintf(value, sizeof(value), "%02d Uhr Ortszeit", FORECAST_PERIOD_HOURS[i]);
    titleText(g, x+14, 146, value);
    if (!sight.hasVisibility) snprintf(value, sizeof(value), "--");
    else if (sight.visibility < 1000) snprintf(value, sizeof(value), "%.0f m", sight.visibility);
    else snprintf(value, sizeof(value), sight.visibility < 10000 ? "%.1f km" : "%.0f km",
                  sight.visibility/1000);
    titleText(g, x+14, 193, value, 24);
    titleText(g, x+14, 226, sight.hasVisibility ? visibilityText(sight.visibility) : "Daten fehlen");
    fitText(g, x+14, 246, forecastSource(sight.source), 214);
  }
  const bool available = day.d2Hours+day.euHours > 0;
  const char* labels[] = {"Wind / B\xc3\xb6" "en (max)", "Wetterhinweis", "Temperatur", "Sichtweite"};
  for (int i = 0; i < 4; ++i) {
    const int x = i%2 ? 410 : 16, y = i/2 ? 373 : 282;
    g.drawRoundRect(x, y, 372, 80, 9, BLACK);
    titleText(g, x+14, y+28, labels[i]);
    if (i == 0) {
      if (available) snprintf(value, sizeof(value), "%.0f / %.0f km/h", day.wind, day.gust);
      else snprintf(value, sizeof(value), "-- / -- km/h");
    } else if (i == 1) snprintf(value, sizeof(value), "%s", weatherText(day.code));
    else if (i == 2) {
      if (available) snprintf(value, sizeof(value), "%.0f / %.0f \xc2\xb0" "C", day.low, day.high);
      else snprintf(value, sizeof(value), "-- / -- \xc2\xb0" "C");
    } else snprintf(value, sizeof(value), "Modellwert, kein GAFOR");
    titleText(g, x+14, y+63, value, i == 3 ? 12 : 18);
  }
}

static void cloudShade(Adafruit_GFX& g, int x, int y, int width, int height,
                       bool valid, uint8_t cover) {
  for (int row = 0; row < height; ++row)
    for (int column = 0; column < width; ++column)
      if (valid ? BAYER[row%4][column%4]*100 < int(cover)*16 : (row+column)%12 == 0)
        g.drawPixel(x+column, y+row, BLACK);
}

static void cloudDashboard(Adafruit_GFX& g, const ForecastDay& day) {
  char line[128];
  g.drawRoundRect(16, 116, 766, 44, 7, BLACK);
  if (day.thermalHours)
    snprintf(line, sizeof(line), "Tages-Thermikh\xc3\xb6he: %.0f m \xc3\xbc" "ber Grund (Sch\xc3\xa4tzung)",
             day.thermalHeight);
  else snprintf(line, sizeof(line), "Tages-Thermikh\xc3\xb6he: Daten fehlen");
  titleText(g, 30, 146, line);
  const char* layers[] = {"hoch", "mittel", "tief"};
  for (int column = 0; column < 6; ++column) {
    const int x = 174+column*100;
    snprintf(line, sizeof(line), "%02d Uhr", FORECAST_CLOUD_HOURS[column]);
    smallText(g, x+13, 177, line, 2);
    const ForecastCloud& clouds = day.clouds[column];
    for (int row = 0; row < 3; ++row) {
      const int y = 203+row*60, layer = 2-row;
      cloudShade(g, x, y, 99, 55, clouds.valid[layer], clouds.cover[layer]);
      g.drawRect(x, y, 100, 56, BLACK);
      g.fillRoundRect(x+19, y+15, 61, 26, 4, WHITE);
      g.drawRoundRect(x+19, y+15, 61, 26, 4, BLACK);
      if (clouds.valid[layer]) snprintf(line, sizeof(line), "%u%%", unsigned(clouds.cover[layer]));
      else snprintf(line, sizeof(line), "?");
      smallText(g, x+25, y+20, line, 2);
    }
    if (clouds.valid[0] || clouds.valid[1] || clouds.valid[2])
      smallText(g, x+28, 389, clouds.source == ForecastSource::IconD2 ? "D2" : "EU");
  }
  for (int row = 0; row < 3; ++row) titleText(g, 18, 236+row*60, layers[row]);
  titleText(g, 16, 422, "Bedeckung");
  for (int i = 0; i < 5; ++i) {
    const int x = 174+i*120;
    cloudShade(g, x, 405, 37, 20, true, i*25);
    g.drawRect(x, 405, 38, 21, BLACK);
    snprintf(line, sizeof(line), "%d%%", i*25);
    smallText(g, x+44, 408, line, 2);
  }
  smallText(g, 16, 443, "Raster = Bedeckung, nicht Wolkendicke | Keine genaue Wolkenuntergrenze");
}

static void extraForecastDashboard(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page) {
  if (!snapshot.forecast.available) {
    forecastDashboard(g, snapshot, ForecastView::Periods);
    return;
  }
  forecastStamp(g, snapshot.forecast);
  const uint32_t cycle = std::max(10u, unsigned(snapshot.config.widgets.intervalSeconds))*
      1000*unsigned(page.pages);
  const int index = (snapshot.elapsedMs/cycle)%3;
  const ForecastDay& day = snapshot.forecast.days[index];
  char label[96];
  snprintf(label, sizeof(label), "%.2s.%.2s.%.4s | Tag %d/3 | Ortszeit",
           day.date+8, day.date+5, day.date, index+1);
  titleText(g, 16, 103, label);
  if (page.kind == DisplayPageKind::Thermal) thermalDashboard(g, day);
  else if (page.kind == DisplayPageKind::Visibility) visibilityDashboard(g, day);
  else cloudDashboard(g, day);
}

static void noticePage(Adafruit_GFX& g, const Notice& notice) {
  titleText(g, 24, 42, "Nachricht", 18);
  g.drawFastHLine(16, 60, 768, BLACK);
  char converted[NTFY_TEXT_BYTES+1];
  panelText(converted, sizeof(converted), notice.text, PanelEncoding::Fixed);
  std::vector<std::string> lines;
  int scale = 6;
  for (; scale > 1; --scale) {
    lines = noticeLines(converted, 720/(6*scale));
    if (lines.size()*static_cast<unsigned>(8*scale+4) <= 344) break;
  }
  if (scale == 1) lines = noticeLines(converted, 120);
  const int height = 8*scale+(scale == 1 ? 2 : 4);
  int y = 80+(344-static_cast<int>(lines.size())*height)/2;
  for (const auto& line : lines) {
    encodedSmallText(g, (800-static_cast<int>(line.size())*6*scale)/2, y, line.c_str(), scale);
    y += height;
  }
  g.drawFastHLine(16, 451, 768, BLACK);
  smallText(g, 24, 465, notice.alternate ?
      "ntfy | 15 Sekunden im Wechsel | Stopp beendet die Nachricht" :
      "ntfy | Daueranzeige | Stopp beendet die Nachricht");
}

static void widgetTile(Adafruit_GFX& g, const Snapshot& snapshot, int slot,
                       int x, int y, int width, int height) {
  const WidgetImage& image = snapshot.widgets[slot];
  if (!image.pixels) {
    g.drawRoundRect(x, y, width, height-12, 8, BLACK);
    char title[48];
    snprintf(title, sizeof(title), "Widget %d / Station %lu", slot+1,
             static_cast<unsigned long>(snapshot.config.widgets.slots[slot].station));
    fitText(g, x+12, y+18, title, width-24, 2);
    fitText(g, x+12, y+50, image.error[0] ? image.error : "Widget wird geladen",
            width-24);
    return;
  }
  const int h = std::min(height-12, width*WIDGET_HEIGHT/WIDGET_WIDTH);
  const int w = h*WIDGET_WIDTH/WIDGET_HEIGHT;
  const int left = x+(width-w)/2;
  for (int yy = 0; yy < h; ++yy) {
    for (int xx = 0; xx < w; ++xx) {
      unsigned gray = 0;
      bool lettering = false;
      for (int dy = 0; dy < 2; ++dy)
        for (int dx = 0; dx < 2; ++dx) {
          const int sx = std::min(WIDGET_WIDTH-1, (4*xx+1+2*dx)*WIDGET_WIDTH/(4*w));
          const int sy = std::min(WIDGET_HEIGHT-1, (4*yy+1+2*dy)*WIDGET_HEIGHT/(4*h));
          const uint8_t pixel = image.pixels[sy*WIDGET_WIDTH+sx];
          lettering = lettering || (pixel & 1);
          gray += pixel & 254;
        }
      if (lettering || gray/4 < BAYER[yy%4][xx%4]*16+8)
        g.drawPixel(left+xx, y+yy, BLACK);
    }
    g.drawRoundRect(left, y, w, h, 8, BLACK);
  }
  char status[120], age[20];
  ageText(age, sizeof(age), image.ageMs);
  snprintf(status, sizeof(status), "%sAbruf %s%s%.70s",
           image.ageMs > WIDGET_STALE_MS ? "VERALTET | " : "", age,
           image.error[0] ? " | " : "", image.error);
  fitText(g, x+4, y+h+3, status, width-8);
}

static void widgetDashboard(Adafruit_GFX& g, const Snapshot& snapshot, const WidgetPage& page) {
  const int columns = page.count == 1 ? 1 : 2;
  const int rows = (page.count+columns-1)/columns;
  const int width = (772-(columns-1)*12)/columns;
  const int height = (386-(rows-1)*12)/rows;
  for (int i = 0; i < page.count; ++i)
    widgetTile(g, snapshot, page.slots[i], 14+(i%columns)*(width+12),
               70+(i/columns)*(height+12), width, height);
}

void renderDisplay(Adafruit_GFX& g, const Snapshot& snapshot, const Layout& layout) {
  const WidgetPage page = widgetPage(snapshot.config.widgets, snapshot.targetCount, snapshot.elapsedMs);
  const bool forecast = page.kind == DisplayPageKind::Forecast;
  const bool extra = page.kind == DisplayPageKind::Thermal ||
      page.kind == DisplayPageKind::Visibility || page.kind == DisplayPageKind::Clouds;
  g.setTextWrap(false);
  g.fillScreen(WHITE);
  if (snapshot.notice.visible) {
    noticePage(g, snapshot.notice);
    return;
  }
  g.fillRect(0, 0, 800, 54, BLACK);
  const char* rawHeading = forecast ? "Wetterbericht" :
      page.kind == DisplayPageKind::Thermal ? "Thermiksch\xc3\xa4tzung" :
      page.kind == DisplayPageKind::Visibility ? "Sichtbedingungen" :
      page.kind == DisplayPageKind::Clouds ? "Wolkenverteilung" :
      snapshot.config.title[0] ? snapshot.config.title : snapshot.station;
  char heading[65];
  panelText(heading, sizeof(heading), rawHeading, PanelEncoding::Latin1);
  g.setFont(&FlatSansBold12pt);
  g.setTextSize(1);
  int16_t left, top;
  uint16_t width, height;
  g.getTextBounds(heading, 0, 0, &left, &top, &width, &height);
  if (width <= 480) titleText(g, 16, 34, rawHeading, 12, WHITE);
  else smallText(g, 16, 18, rawHeading, 2, WHITE);
  char line[80];
  char station[16];
  panelText(station, sizeof(station), snapshot.station, PanelEncoding::Fixed);
  if (snapshot.targetCount)
    snprintf(line, sizeof(line), "%s  |  %d Ziele", station, snapshot.targetCount);
  else snprintf(line, sizeof(line), "%s  |  Seite %d/%d", station,
                page.index+1, page.pages);
  encodedSmallText(g, 526, 13, line, 1, WHITE);
  snprintf(line, sizeof(line), "Stand %s  |  %s", snapshot.updated, forecast || extra ? "Ortszeit" : "NORD OBEN");
  smallText(g, 526, 33, line, 1, WHITE);
  if (snapshot.targetCount) {
    radar(g, snapshot, layout);
    pilotList(g, snapshot, layout);
    const unsigned slot = snapshot.config.widgets.radarSlot;
    if (snapshot.config.radarWeather && slot && slot <= MAX_WIDGETS &&
        snapshot.config.widgets.slots[slot-1].station)
      widgetTile(g, snapshot, slot-1, 479, 300, 304, 163);
  } else if (forecast) {
    forecastDashboard(g, snapshot, page.forecastView);
  } else if (extra) {
    extraForecastDashboard(g, snapshot, page);
  } else if (page.kind == DisplayPageKind::Widgets) {
    widgetDashboard(g, snapshot, page);
  } else {
    titleText(g, 35, 241, "Keine Widgetseiten aktiviert");
    smallText(g, 35, 270, "WLAN: Display / Wetterstation widgets konfigurieren.");
  }
  g.drawFastHLine(0, 464, 800, BLACK);
  smallText(g, 14, 470, forecast || extra ?
      "DWD / NOAA / Open-Meteo (CC BY 4.0) | Modelldaten, keine Flugwetterberatung" :
      "Hoehe MSL | Ziele/Flugspur 3min | Widgets: breezedude.de | Kein Kollisionswarner");
}

}  // namespace flat
