#include "display_model.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

using namespace flat;

int main() {
  assert(!targetFresh(false, 0, 0));
  assert(targetFresh(true, 0, 179999));
  assert(!targetFresh(true, 0, 180000));
  assert(!targetFresh(true, 0, 180001));
  assert(targetFresh(true, 180001, 180001));
  const uint32_t lastBeforeWrap = UINT32_MAX-90000;
  assert(targetFresh(true, lastBeforeWrap, lastBeforeWrap+179999u));
  assert(!targetFresh(true, lastBeforeWrap, lastBeforeWrap+180000u));
  {
    TrailHistory history;
    Target target;
    strcpy(target.id, "ABCDEF");
    target.lat = 48;
    target.lon = 11;
    history.update(target, 0, 0);
    assert(target.trailCount == 1);
    history.update(target, 0, 5000);
    assert(target.trailCount == 1 && target.trail[0].ageMs == 5000);
    target.lat = 48.01;
    history.update(target, 180000, 180000);
    assert(target.trailCount == 2 && target.trail[0].ageMs == 180000);
    history.update(target, 180000, 180001);
    assert(target.trailCount == 1 && target.trail[0].ageMs == 1);
    target.protocol = 1;
    history.update(target, 180002, 180002);
    assert(target.trailCount == 1);
    target.airborne = false;
    history.update(target, 180003, 180003);
    assert(target.trailCount == 0);
    target.airborne = true;
    history.update(target, 180004, 180004);
    assert(target.trailCount == 1);
    for (uint32_t t = 190004; t < 600000; t += 1000) {
      target.lat += 0.00001;
      history.update(target, t, t);
      assert(target.trailCount <= TRAIL_POINTS);
      assert(target.trail[0].ageMs <= TRAIL_TTL_MS);
    }
    TrailHistory wrap;
    const uint32_t beforeWrap = UINT32_MAX-90000;
    wrap.update(target, beforeWrap, beforeWrap);
    const uint32_t afterWrap = beforeWrap+180000u;
    wrap.update(target, afterWrap, afterWrap);
    assert(target.trailCount == 2 && target.trail[0].ageMs == 180000);
    wrap.update(target, afterWrap, afterWrap+1);
    assert(target.trailCount == 1);
    TrailHistory longGap;
    longGap.update(target, 0, 0);
    longGap.update(target, 180001, 180001);
    assert(target.trailCount == 1);
    Point start(-10000, 282), end(10000, 282);
    assert(clipRadarSegment(start, end));
    assert(start.x == 85 && end.x == 365 && start.y == 282 && end.y == 282);
    start = Point(0, 0); end = Point(799, 0);
    assert(!clipRadarSegment(start, end));
  }
  Target walker;
  walker.aircraft = 1;
  assert(!isPedestrian(walker));
  walker.airborne = false;
  assert(isPedestrian(walker));
  walker.protocol = 1;
  assert(isPedestrian(walker));
  walker.aircraft = 4;
  assert(!isPedestrian(walker));
  walker.protocol = 0;
  walker.aircraft = 0;
  walker.groundState = 1;
  assert(isPedestrian(walker));
  walker.groundState = 2;
  assert(!isPedestrian(walker));
  walker.airborne = true;
  assert(!isPedestrian(walker));
  Snapshot s;
  s.stationValid = true;
  s.lat = 47;
  s.lon = 12;
  s.targetCount = 20;
  for (int i = 0; i < s.targetCount; ++i) {
    Target& t = s.targets[i];
    snprintf(t.id, sizeof(t.id), "%06X", static_cast<unsigned int>(i+1) & 0xFFFFFFu);
    snprintf(t.name, sizeof(t.name), "Pilot %d", i+1);
    t.lat = s.lat + (i-10) * 0.002;
    t.lon = s.lon + (i%5-2) * 0.003;
    t.protocol = i%3;
  }
  for (int i = 0; i < FAVORITES; ++i) {
    snprintf(s.config.favorites[i].match, sizeof(s.config.favorites[i].match),
             "%06X", 20-i);
  }
  strcpy(s.config.favorites[0].label, "Anna");
  assert(strcmp(targetName(s, 19), "Anna") == 0);
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  assert(favoriteRank(s.config, s.targets[0]) == FAVORITES);
  std::set<int> seen;
  for (int page = 0; page < 4; ++page) {
    Layout l = makeLayout(s, page);
    assert(l.pinnedCount == 6 && l.pages == 4 && l.page == page);
    assert(l.visibleCount <= 10);
    for (int i = 0; i < 6; ++i) assert(l.visible[i] == 19-i);
    for (int i = 0; i < l.visibleCount; ++i) seen.insert(l.visible[i]);
  }
  assert(seen.size() == 20);
  assert(makeLayout(s, 4).page == 0);

  strcpy(s.config.favorites[0].match, "FLARM:000014");
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  s.targets[19].protocol = 0;
  assert(favoriteRank(s.config, s.targets[19]) == FAVORITES);
  strcpy(s.config.favorites[0].match, "pIlOt 20");
  assert(favoriteRank(s.config, s.targets[19]) == 0);
  strcpy(s.config.favorites[0].match, "does not exist");
  assert(favoriteRank(s.config, s.targets[19]) == FAVORITES);

  char text[40];
  asciiText(text, sizeof(text), "M\xc3\xbcller \xc3\x84nne");
  assert(strcmp(text, "Mueller Aenne") == 0);
  strcpy(s.targets[0].name, "Mueller");
  strcpy(s.config.favorites[0].match, "M\xc3\xbcller");
  assert(favoriteRank(s.config, s.targets[0]) == 0);
  asciiText(text, 4, "abcdef");
  assert(strcmp(text, "abc") == 0);
  assert(!validPosition(NAN, 1) && !validPosition(91, 0));
  assert(validPosition(0, 0));
  assert(std::fabs(distanceKm(0, 0, 1, 0) - 111.195f) < 0.1);
  assert(distanceKm(0, 179.99, 0, -179.99) < 3);

  s.targetCount = 1;
  s.targets[0].lat = s.lat + 0.01;
  s.targets[0].lon = s.lon;
  Layout near = makeLayout(s, 0);
  assert(near.points[0].y < 282 && near.points[0].x == 225);
  s.targets[0].lat = s.lat + 1;
  Layout far = makeLayout(s, 0, near.rangeKm);
  assert(far.rangeKm > near.rangeKm);
  s.targets[0].lat = s.lat + 0.01;
  assert(makeLayout(s, 0, far.rangeKm).rangeKm < far.rangeKm);
  assert(niceRange(2.1) == 5 && niceRange(5) == 5);

  s.targetCount = 20;
  Layout l = makeLayout(s, 0);
  int labels = 0;
  for (int i = 0; i < s.targetCount; ++i) {
    const RadarLabel& a = l.labels[i];
    if (!a.visible) continue;
    ++labels;
    assert(a.rect.x >= 10 && a.rect.y >= 144);
    assert(a.rect.x+a.rect.w <= 447 && a.rect.y+a.rect.h <= 440);
    for (int j = 0; j < s.targetCount; ++j) {
      if (j != i && l.labels[j].visible) assert(!overlaps(a.rect, l.labels[j].rect));
      Rect icon(l.points[j].x-13, l.points[j].y-15, 26, 31);
      assert(!overlaps(a.rect, icon));
    }
  }
  assert(labels > 0);
  for (int i = 0; i < 20; ++i) {
    s.targets[i].lat = s.lat;
    s.targets[i].lon = s.lon;
  }
  l = makeLayout(s, 0);
  for (int i = 0; i < 20; ++i) {
    for (int j = i+1; j < 20; ++j) {
      if (l.labels[i].visible && l.labels[j].visible) {
        assert(!overlaps(l.labels[i].rect, l.labels[j].rect));
      }
    }
  }
  s.stationValid = false;
  l = makeLayout(s, 0);
  assert(l.visibleCount > 0);
  for (int i = 0; i < 20; ++i) assert(!l.labels[i].visible);
  s.targetCount = 0;
  l = makeLayout(s, 0);
  assert(l.visibleCount == 0 && l.pages == 1);
}
