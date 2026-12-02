#include "display_model.h"

#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace flat {
bool isPedestrian(const Target& target) {
  if (target.airborne) return false;
  return (target.protocol == 0 && target.groundState == 1) ||
      ((target.protocol == 0 || target.protocol == 1) && target.aircraft == 1);
}

bool targetFresh(bool received, uint32_t receivedMs, uint32_t now) {
  return received && now-receivedMs < TARGET_TTL_MS;
}

static constexpr double PI_FLAT = 3.14159265358979323846;
static constexpr double RAD = PI_FLAT / 180.0;
static constexpr int CENTER_X = 225, CENTER_Y = 282, RADIUS = 140;

bool validPosition(double lat, double lon) {
  return isfinite(lat) && isfinite(lon) && lat >= -90 && lat <= 90 &&
         lon >= -180 && lon <= 180;
}

void TrailHistory::update(Target& target, uint32_t receivedMs, uint32_t now) {
  target.trailCount = 0;
  int slot = -1;
  for (int i = 0; i < MAX_TARGETS; ++i) {
    if (records_[i].used && records_[i].protocol == target.protocol &&
        !strcmp(records_[i].id, target.id)) { slot = i; break; }
  }
  if (!target.airborne || !validPosition(target.lat, target.lon)) {
    if (slot >= 0) records_[slot] = Record();
    return;
  }
  if (slot < 0) {
    for (int i = 0; i < MAX_TARGETS; ++i) {
      if (!records_[i].used) { slot = i; break; }
    }
    if (slot < 0) {
      slot = 0;
      for (int i = 1; i < MAX_TARGETS; ++i)
        if (now - records_[i].lastSeen > now - records_[slot].lastSeen) slot = i;
    }
    records_[slot] = Record();
    records_[slot].used = true;
    records_[slot].protocol = target.protocol;
    snprintf(records_[slot].id, sizeof(records_[slot].id), "%s", target.id);
  }
  Record& record = records_[slot];
  record.lastSeen = receivedMs;
  int keep = 0;
  for (int i = 0; i < record.count; ++i) {
    if (now - record.points[i].ageMs <= TRAIL_TTL_MS)
      record.points[keep++] = record.points[i];
  }
  record.count = keep;
  // In the history ageMs holds the reception timestamp; snapshots hold its age.
  if (now - receivedMs <= TRAIL_TTL_MS &&
      (!record.count || receivedMs - record.points[record.count-1].ageMs >= 10000)) {
    if (record.count == TRAIL_POINTS) {
      for (int i = 1; i < record.count; ++i) record.points[i-1] = record.points[i];
      --record.count;
    }
    TrailPoint& point = record.points[record.count++];
    point.lat = target.lat;
    point.lon = target.lon;
    point.ageMs = receivedMs;
  }
  for (int i = 0; i < record.count; ++i) {
    target.trail[i] = record.points[i];
    target.trail[i].ageMs = now - record.points[i].ageMs;
  }
  target.trailCount = record.count;
}

bool overlaps(const Rect& a, const Rect& b) {
  return a.x < b.x + b.w && a.x + a.w > b.x &&
         a.y < b.y + b.h && a.y + a.h > b.y;
}

void asciiText(char* out, size_t capacity, const char* text) {
  if (!capacity) return;
  size_t n = 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  while (*p && n + 1 < capacity) {
    if (*p < 128) {
      out[n++] = *p >= 32 && *p <= 126 ? static_cast<char>(*p) : ' ';
      ++p;
    } else if (*p == 0xC3 && p[1]) {
      const unsigned char next = p[1];
      const char* replacement = nullptr;
      switch (next) {
        case 0xA4: replacement = "ae"; break;
        case 0xB6: replacement = "oe"; break;
        case 0xBC: replacement = "ue"; break;
        case 0x84: replacement = "Ae"; break;
        case 0x96: replacement = "Oe"; break;
        case 0x9C: replacement = "Ue"; break;
        case 0x9F: replacement = "ss"; break;
        default: break;
      }
      if (replacement && n + 2 < capacity) {
        out[n++] = replacement[0];
        out[n++] = replacement[1];
      } else {
        out[n++] = '?';
      }
      p += 2;
    } else {
      out[n++] = '?';
      ++p;
      while ((*p & 0xC0) == 0x80) ++p;
    }
  }
  out[n] = '\0';
}

static bool equalFold(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower(static_cast<unsigned char>(*a++)) !=
        tolower(static_cast<unsigned char>(*b++))) return false;
  }
  return *a == *b;
}

static bool matchesFavorite(const Favorite& favorite, const Target& target) {
  if (!favorite.match[0]) return false;
  const char* value = favorite.match;
  bool explicitId = false;
  if (strncmp(value, "FANET:", 6) == 0) {
    if (target.protocol != 0) return false;
    value += 6;
    explicitId = true;
  } else if (strncmp(value, "FLARM:", 6) == 0) {
    if (target.protocol != 1) return false;
    value += 6;
    explicitId = true;
  } else if (strncmp(value, "ADSL:", 5) == 0) {
    if (target.protocol != 2) return false;
    value += 5;
    explicitId = true;
  }
  if (equalFold(value, target.id)) return true;
  if (explicitId) return false;
  char clean[49];
  asciiText(clean, sizeof(clean), value);
  return target.name[0] && equalFold(clean, target.name);
}

int favoriteRank(const DisplayConfig& config, const Target& target) {
  for (int i = 0; i < FAVORITES; ++i) {
    if (matchesFavorite(config.favorites[i], target)) return i;
  }
  return FAVORITES;
}

const char* targetName(const Snapshot& snapshot, int index) {
  const Target& target = snapshot.targets[index];
  const int rank = favoriteRank(snapshot.config, target);
  if (rank < FAVORITES && snapshot.config.favorites[rank].label[0]) {
    return snapshot.config.favorites[rank].label;
  }
  return target.name[0] ? target.name : target.id;
}

float distanceKm(double lat1, double lon1, double lat2, double lon2) {
  const double a = pow(sin((lat2 - lat1) * RAD / 2), 2) +
      cos(lat1 * RAD) * cos(lat2 * RAD) * pow(sin((lon2 - lon1) * RAD / 2), 2);
  return static_cast<float>(12742.0 * asin(sqrt(std::min(1.0, std::max(0.0, a)))));
}

float niceRange(float km) {
  const float steps[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 25000};
  for (float step : steps) {
    if (km <= step) return step;
  }
  return steps[sizeof(steps) / sizeof(steps[0]) - 1];
}

Point projectPosition(const Snapshot& snapshot, double lat, double lon, float range) {
  const double dlon = (lon - snapshot.lon) * RAD;
  const double lat1 = snapshot.lat * RAD, lat2 = lat * RAD;
  const double bearing = atan2(sin(dlon) * cos(lat2),
      cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dlon));
  const double pixels = distanceKm(snapshot.lat, snapshot.lon, lat, lon) *
      RADIUS / range;
  Point point;
  point.x = CENTER_X + static_cast<int>(lround(pixels * sin(bearing)));
  point.y = CENTER_Y - static_cast<int>(lround(pixels * cos(bearing)));
  return point;
}

bool clipRadarSegment(Point& start, Point& end) {
  const double x = start.x - CENTER_X, y = start.y - CENTER_Y;
  const double dx = double(end.x) - start.x, dy = double(end.y) - start.y;
  const double a = dx*dx + dy*dy;
  const double c = x*x+y*y-RADIUS*RADIUS;
  if (!a) return c <= 0;
  const double b = 2*(x*dx+y*dy);
  const double discriminant = b*b-4*a*c;
  if (discriminant < 0) return false;
  const double root = sqrt(discriminant);
  const double low = std::max(0.0, (-b-root)/(2*a));
  const double high = std::min(1.0, (-b+root)/(2*a));
  if (low > high) return false;
  end = Point(int(lround(start.x+high*dx)), int(lround(start.y+high*dy)));
  start = Point(int(lround(start.x+low*dx)), int(lround(start.y+low*dy)));
  return true;
}

Layout makeLayout(const Snapshot& snapshot, uint32_t pageTick, float previousRange) {
  Layout layout;
  const int count = snapshot.targetCount;
  float farthest = 0;
  for (int i = 0; i < count; ++i) {
    layout.order[i] = i;
    layout.favoriteRank[i] = favoriteRank(snapshot.config, snapshot.targets[i]);
    if (snapshot.stationValid) {
      farthest = std::max(farthest, distanceKm(snapshot.lat, snapshot.lon,
          snapshot.targets[i].lat, snapshot.targets[i].lon));
    }
  }
  std::sort(layout.order, layout.order + count, [&](int a, int b) {
    if (layout.favoriteRank[a] != layout.favoriteRank[b]) {
      return layout.favoriteRank[a] < layout.favoriteRank[b];
    }
    const int idOrder = strcmp(snapshot.targets[a].id, snapshot.targets[b].id);
    return idOrder ? idOrder < 0 : snapshot.targets[a].protocol < snapshot.targets[b].protocol;
  });
  layout.rangeKm = niceRange(farthest * 1.15f);
  // Shrink only after substantial movement, but always expand immediately.
  if (previousRange > layout.rangeKm && farthest * 1.15f > previousRange * 0.35f) {
    layout.rangeKm = previousRange;
  }
  // Only one received target per favorite is pinned; duplicate names still page.
  bool usedFavorite[FAVORITES] = {};
  int arranged[MAX_TARGETS], rest[MAX_TARGETS], restCount = 0;
  for (int i = 0; i < count; ++i) {
    const int index = layout.order[i], rank = layout.favoriteRank[index];
    if (rank < FAVORITES && !usedFavorite[rank]) {
      usedFavorite[rank] = true;
      arranged[layout.pinnedCount++] = index;
    } else {
      rest[restCount++] = index;
    }
  }
  for (int i = 0; i < restCount; ++i) arranged[layout.pinnedCount + i] = rest[i];
  std::copy(arranged, arranged + count, layout.order);
  const int capacity = count <= 4 ? 4 : count <= 7 ? 7 : 10;
  const int available = capacity - layout.pinnedCount;
  layout.pages = std::max(1, (restCount + available - 1) / available);
  layout.page = static_cast<int>(pageTick % layout.pages);
  for (int i = 0; i < layout.pinnedCount; ++i) {
    layout.visible[layout.visibleCount++] = arranged[i];
  }
  for (int i = layout.page * available;
       i < std::min(restCount, (layout.page + 1) * available); ++i) {
    layout.visible[layout.visibleCount++] = rest[i];
  }
  layout.rowHeight = 364 / std::max(1, std::min(count, capacity));

  if (!snapshot.stationValid) return layout;
  for (int i = 0; i < count; ++i) {
    layout.points[i] = projectPosition(snapshot, snapshot.targets[i].lat,
                                      snapshot.targets[i].lon, layout.rangeKm);
  }
  Rect occupied[MAX_TARGETS * 2 + 1];
  int occupiedCount = 0;
  occupied[occupiedCount++] = {CENTER_X-28, CENTER_Y-13, 56, 38};
  for (int i = 0; i < count; ++i) {
    occupied[occupiedCount++] = {layout.points[i].x-13, layout.points[i].y-15, 26, 31};
  }
  // Favor the targets on the current list page, then label the remaining ones.
  int labelOrder[MAX_TARGETS], labelCount = 0;
  bool included[MAX_TARGETS] = {};
  for (int i = 0; i < layout.visibleCount; ++i) {
    const int index = layout.visible[i];
    labelOrder[labelCount++] = index;
    included[index] = true;
  }
  for (int i = 0; i < count; ++i) {
    if (!included[layout.order[i]]) labelOrder[labelCount++] = layout.order[i];
  }
  for (int n = 0; n < count; ++n) {
    const int i = labelOrder[n];
    RadarLabel& label = layout.labels[i];
    label.scale = count <= 7 ? 2 : 1;
    asciiText(label.text, sizeof(label.text), targetName(snapshot, i));
    const int maxChars = label.scale == 2 ? 12 : 15;
    if (static_cast<int>(strlen(label.text)) > maxChars) {
      memcpy(label.text + maxChars - 3, "...", 4);
    }
    const int width = static_cast<int>(strlen(label.text)) * 6 * label.scale + 8;
    const int height = label.scale * 8 + 8;
    const Point p = layout.points[i];
    const Rect candidates[] = {
      {p.x+16, p.y-height/2, width, height}, {p.x-width-16, p.y-height/2, width, height},
      {p.x-width/2, p.y-height-18, width, height}, {p.x-width/2, p.y+22, width, height},
      {p.x+16, p.y-height-18, width, height}, {p.x-width-16, p.y+22, width, height},
      {p.x+25, p.y+12, width, height}, {p.x-width-25, p.y-height-14, width, height}
    };
    for (const Rect& candidate : candidates) {
      if (candidate.x < 10 || candidate.y < 144 ||
          candidate.x + candidate.w > 447 || candidate.y + candidate.h > 440) continue;
      bool collision = false;
      for (int k = 0; k < occupiedCount; ++k) {
        if (overlaps(candidate, occupied[k])) {
          collision = true;
          break;
        }
      }
      if (!collision) {
        label.rect = candidate;
        label.visible = true;
        occupied[occupiedCount++] = candidate;
        break;
      }
    }
  }
  return layout;
}

}  // namespace flat
