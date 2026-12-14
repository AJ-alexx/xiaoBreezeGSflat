#include "display_model.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <cstdlib>
#include <ctime>

using namespace flat;

static PageButtonAction tap(PageButton& button, uint32_t at) {
  assert(button.poll(true, at) == PageButtonAction::None);
  assert(button.poll(true, at+30) == PageButtonAction::None);
  assert(button.poll(false, at+80) == PageButtonAction::None);
  return button.poll(false, at+110);
}

static void configureOgn(Snapshot& frame) {
  frame.now = 1800000000;
  strcpy(frame.config.favorites[0].match, "FLARM:ABC123");
  strcpy(frame.config.favorites[0].label, "Alex");
  frame.config.ogn[0].enabled = true;
  strcpy(frame.config.ogn[0].callsign, "FLRABC123");
}

static void receiveOgn(Snapshot& frame) {
  frame.ogn[0].available = true;
  frame.ogn[0].timestamp = frame.now;
  frame.ogn[0].lat = 48;
  frame.ogn[0].lon = 8;
  collectOgnFavorites(frame);
}

static void checkReceptionNavigation() {
  Snapshot frame;
  frame.now = 1800000000;
  frame.config.widgets.clock = true;
  for (int i = 0; i < 3; ++i) {
    frame.config.ogn[i].enabled = true;
    snprintf(frame.config.ogn[i].callsign, sizeof(frame.config.ogn[i].callsign), "FLRAAAAA%d", i);
    frame.ogn[i].available = true;
    frame.ogn[i].timestamp = frame.now;
  }
  frame.targetCount = 9;
  for (int i = 0; i < frame.targetCount; ++i)
    snprintf(frame.targets[i].id, sizeof(frame.targets[i].id), "%06X", unsigned(i+1)&0xffffffU);
  collectOgnFavorites(frame);
  PageNavigation navigation;
  std::set<int> visited;
  for (int step = 0; step < 12; ++step) {
    frame.elapsedMs = step*30000;
    frame.sequence = 999; // Fresh snapshots must not restart or skip reception subpages.
    navigation.apply(frame);
    const auto page = displayPage(frame);
    if (step%6 < 3) {
      assert(page.kind == DisplayPageKind::Radar);
      const auto layout = makeLayout(frame, frame.sequence);
      assert(layout.pages == radarPageCount(frame) && layout.page == step%6);
      visited.insert(layout.page);
    } else {
      assert(page.kind == DisplayPageKind::Ogn && ognMapFavorite(frame) == step%6-3);
      visited.insert(3+ognMapFavorite(frame));
    }
    navigation.presented(frame);
  }
  assert(visited.size() == 6);
  frame.elapsedMs = 90000;
  navigation.apply(frame);
  navigation.presented(frame);
  const uint64_t first = displayPageKey(frame, Layout());
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 1 && frame.manualPage >= 0);
  assert(first != displayPageKey(frame, Layout()));
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 2);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(ognMapFavorite(frame) == 1);
  frame.elapsedMs += 600000;
  frame.sequence = 888;
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 1);
  std::swap(frame.ognOrder[0], frame.ognOrder[1]);
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 1); // Identity, not an array offset.
  frame.ogn[1].available = false; // Also the result of a hidden/privacy message.
  collectOgnFavorites(frame);
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 0);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  assert(makeLayout(frame, frame.sequence).page == 2);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(makeLayout(frame, frame.sequence).page == 1);
  navigation.apply(frame, PageButtonAction::Next);
  assert(makeLayout(frame, frame.sequence).page == 2);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::AllPages);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.apply(frame, PageButtonAction::Previous); // A queued click after triple-click.
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn && ognMapFavorite(frame) == 2);
  frame.targetCount = 0;
  navigation.apply(frame);
  assert(ognMapFavorite(frame) == 2);
  navigation.apply(frame, PageButtonAction::Next);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Next);
  assert(ognMapFavorite(frame) == 0);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(ognMapFavorite(frame) == 2);
  frame.now += OGN_TTL_SECONDS;
  collectOgnFavorites(frame);
  navigation.apply(frame);
  assert(frame.manualPage < 0 && displayPage(frame).kind != DisplayPageKind::Ogn);

  {
    Snapshot inset = frame;
    inset.targetCount = 1;
    inset.now = 1800000000;
    inset.ogn[1].available = true;
    inset.config.widgets.radarSlot = 1;
    inset.config.widgets.slots[0].station = 47800;
    collectOgnFavorites(inset);
    PageNavigation insetNavigation;
    std::set<unsigned> auxiliary;
    for (int cycle = 0; cycle < 4; ++cycle) {
      inset.elapsedMs = cycle*120000;
      insetNavigation.apply(inset);
      assert(displayPage(inset).kind == DisplayPageKind::Radar);
      auxiliary.insert(radarAuxPage(inset));
      insetNavigation.presented(inset);
    }
    assert(auxiliary.size() == 2); // OGN inset and weather both remain reachable.
    const unsigned fixed = radarAuxPage(inset);
    insetNavigation.apply(inset, PageButtonAction::Next);
    insetNavigation.apply(inset, PageButtonAction::Previous);
    assert(displayPage(inset).kind == DisplayPageKind::Radar && radarAuxPage(inset) == fixed);
  }

  for (int count = 0; count <= MAX_TARGETS; ++count) {
    frame.targetCount = count;
    for (int i = 0; i < FAVORITES; ++i) {
      snprintf(frame.config.favorites[i].match, sizeof(frame.config.favorites[i].match),
               "FANET:%06X", i+1);
      for (int auxiliary : {0, 1}) {
        frame.config.widgets.radarSlot = auxiliary;
        frame.config.widgets.slots[0].station = 47800;
        assert(radarPageCount(frame) == makeLayout(frame, 0).pages);
      }
    }
  }
}

static void checkDhvPages() {
  Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.config.widgets.slots[0].station = 47800;
  assert(displayPage(frame).kind == DisplayPageKind::Widgets && displayPage(frame).pages == 1);
  frame.dhv.pages[0] = 2;  // two pages for the first club,
  frame.dhv.pages[1] = 1;  // one for the second
  // Without reception every club page takes its turn in the automatic rotation.
  std::set<uint64_t> keys;
  for (int step = 0; step < 10; ++step) {
    frame.elapsedMs = step*30000;
    const auto page = displayPage(frame);
    assert(page.pages == 5 && page.index == step%5);
    if (step%5 == 0) assert(page.kind == DisplayPageKind::Widgets);
    else if (step%5 == 1) assert(page.kind == DisplayPageKind::DhvIntro);
    else {
      int club = -1, sub = -1;
      assert(page.kind == DisplayPageKind::Dhv && page.dhv == step%5-2);
      assert(dhvLocate(frame.dhv, page.dhv, club, sub));
      assert(club == (step%5 == 4 ? 1 : 0) && sub == (step%5 == 3 ? 1 : 0));
    }
    keys.insert(displayPageKey(frame, Layout()));
  }
  assert(keys.size() == 5);
  frame.config.widgets.clock = true;
  frame.elapsedMs = 5*30000;
  assert(displayPage(frame).kind == DisplayPageKind::Clock && displayPage(frame).pages == 6);
  frame.config.widgets.clock = false;
  frame.config.widgets.slots[0].station = 0;
  frame.elapsedMs = 0;
  assert(displayPage(frame).kind == DisplayPageKind::DhvIntro && displayPage(frame).pages == 4);

  // Reception keeps its own rotation: radar and OGN only, never club flights.
  frame.config.widgets.slots[0].station = 47800;
  configureOgn(frame);
  receiveOgn(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  PageNavigation navigation;
  for (int step = 0; step < 12; ++step) {
    frame.elapsedMs = step*30000;
    navigation.apply(frame);
    const auto kind = displayPage(frame).kind;
    assert(kind == DisplayPageKind::Radar || kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
  }
  for (int step = 0; step < 8; ++step) {
    navigation.apply(frame, PageButtonAction::Next);
    const auto kind = displayPage(frame).kind;
    assert(kind == DisplayPageKind::Radar || kind == DisplayPageKind::Ogn ||
           kind == DisplayPageKind::ReceptionIntro);
    navigation.presented(frame);
  }
  // After releasing all pages each club page is reachable exactly once per round,
  // forwards and backwards, and a fresh snapshot does not move the selection.
  navigation.apply(frame, PageButtonAction::AllPages);
  navigation.presented(frame);
  const int pages = displayPage(frame).pages;
  assert(pages == 10);  // reception and station images plus the existing eight pages
  for (const auto action : {PageButtonAction::Next, PageButtonAction::Previous}) {
    int clubPages[3] = {}, others = 0;
    for (int step = 0; step < pages; ++step) {
      navigation.apply(frame, action);
      const auto page = displayPage(frame);
      if (page.kind == DisplayPageKind::Dhv) {
        ++clubPages[page.dhv];
        const int selected = page.dhv;
        frame.elapsedMs += 600000;
        navigation.apply(frame);
        assert(displayPage(frame).kind == DisplayPageKind::Dhv && displayPage(frame).dhv == selected);
      } else ++others;
      navigation.presented(frame);
    }
    assert(clubPages[0] == 1 && clubPages[1] == 1 && clubPages[2] == 1 && others == pages-3);
  }
  // A club page that disappears leaves a valid page selected.
  while (displayPage(frame).kind != DisplayPageKind::Dhv || displayPage(frame).dhv != 2) {
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
  }
  frame.dhv.pages[0] = 1;
  frame.dhv.pages[1] = 0;
  navigation.apply(frame);
  const auto remaining = displayPage(frame);
  assert(remaining.pages == pages-2 && remaining.index < remaining.pages);
  int club = 0, sub = 0;
  assert(remaining.kind != DisplayPageKind::Dhv || dhvLocate(frame.dhv, remaining.dhv, club, sub));
  // Automatic mode returns to the reception rotation.
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(displayPage(frame).kind == DisplayPageKind::Radar ||
         displayPage(frame).kind == DisplayPageKind::Ogn);
}

static void checkOrderedPages() {
  Snapshot frame;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.slots[1].station = 47801;
  frame.config.widgets.forecastView = ForecastView::Alternating;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.dhv.pages[0] = 1;
  frame.dhv.pages[DHV_GENERAL] = 1;
  const DisplayPageKind manual[] = {
      DisplayPageKind::Radar, DisplayPageKind::Ogn, DisplayPageKind::ReceptionIntro,
      DisplayPageKind::StationsIntro, DisplayPageKind::Widgets, DisplayPageKind::Widgets,
      DisplayPageKind::WeatherIntro,
      DisplayPageKind::Forecast, DisplayPageKind::Forecast, DisplayPageKind::Clouds,
      DisplayPageKind::SitesIntro, DisplayPageKind::Sites, DisplayPageKind::Sites,
      DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, DisplayPageKind::Dhv,
      DisplayPageKind::Clock, DisplayPageKind::Status};
  const int manualPages = int(sizeof(manual)/sizeof(manual[0]));
  for (int i = 0; i < manualPages; ++i) {
    frame.manualPage = i;
    const auto page = displayPage(frame);
    assert(page.kind == manual[i] && page.pages == manualPages);
    if (i == 4 || i == 5) assert(page.slots[0] == i-4);
    if (i == 14 || i == 15) assert(page.dhv == i-14);
  }
  // The automatic rotation is unchanged: no reception pages and none of the
  // manual-only station and weather images.
  frame.manualPage = -1;
  int step = 0;
  for (int i = 3; i < manualPages-1; ++i) {
    if (manual[i] == DisplayPageKind::StationsIntro ||
        manual[i] == DisplayPageKind::WeatherIntro) continue;
    frame.elapsedMs = uint32_t(step++)*30000;
    assert(displayPage(frame).kind == manual[i] && displayPage(frame).pages == 12);
  }
  assert(step == 12);
}

static int countPages(Snapshot& frame, DisplayPageKind kind, bool manual) {
  const int saved = frame.manualPage;
  const uint32_t elapsed = frame.elapsedMs;
  frame.manualPage = manual ? 0 : -1;
  frame.elapsedMs = 0;
  const int pages = displayPage(frame).pages;
  int found = 0;
  for (int i = 0; i < pages; ++i) {
    if (manual) frame.manualPage = i;
    else frame.elapsedMs = uint32_t(i)*30000;
    found += displayPage(frame).kind == kind;
  }
  frame.manualPage = saved;
  frame.elapsedMs = elapsed;
  return found;
}

static void checkGroups() {
  Snapshot frame;
  configureOgn(frame);
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.sites.enabled = true;
  frame.dhv.pages[0] = 1;
  struct Group { uint8_t bit; DisplayPageKind image, content; const char* name; };
  const Group groups[] = {
      {GROUP_RECEPTION, DisplayPageKind::ReceptionIntro, DisplayPageKind::Radar, "Empfang"},
      {GROUP_STATIONS, DisplayPageKind::StationsIntro, DisplayPageKind::Widgets, "Wetterstationen"},
      {GROUP_WEATHER, DisplayPageKind::WeatherIntro, DisplayPageKind::Forecast, "Wetterbericht"},
      {GROUP_SITES, DisplayPageKind::SitesIntro, DisplayPageKind::Sites, "Fluggel\u00e4nde"},
      {GROUP_DHV, DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, "DHV-XC"}};
  for (const Group& group : groups) {
    assert(displayGroup(group.image) == group.bit && !displayGroup(group.content));
    assert(!strcmp(displayGroupName(group.bit), group.name));
  }
  assert(!displayGroup(DisplayPageKind::Clock) && !displayGroup(DisplayPageKind::Status));

  // Model: a closed group keeps its image for manual paging and loses its
  // pages everywhere; the other groups, clock and overview are untouched.
  const int manualPages = (frame.manualPage = 0, displayPage(frame).pages);
  frame.manualPage = -1;
  const int automaticPages = displayPage(frame).pages;
  for (const Group& group : groups) {
    frame.closedGroups = group.bit;
    assert(countPages(frame, group.image, true) == 1);
    assert(countPages(frame, group.content, true) == 0);
    assert(countPages(frame, group.content, false) == 0);
    assert(countPages(frame, group.image, false) == 0);
    for (const Group& other : groups) {
      if (other.bit == group.bit) continue;
      assert(countPages(frame, other.image, true) == 1);
      assert(countPages(frame, other.content, true) >= 1);
    }
    assert(countPages(frame, DisplayPageKind::Clock, true) == 1);
    assert(countPages(frame, DisplayPageKind::Status, true) == 1);
    assert(countPages(frame, DisplayPageKind::Clock, false) == 1);
    frame.manualPage = 0;
    assert(displayPage(frame).pages < manualPages);
    frame.manualPage = -1;
    if (group.bit != GROUP_RECEPTION) assert(displayPage(frame).pages < automaticPages);
  }
  frame.closedGroups = GROUP_WEATHER;
  assert(countPages(frame, DisplayPageKind::Clouds, true) == 0);
  assert(countPages(frame, DisplayPageKind::Clouds, false) == 0);
  frame.closedGroups = GROUP_RECEPTION;
  assert(countPages(frame, DisplayPageKind::Ogn, true) == 0);
  // Everything closed: the five images, clock and overview remain manually;
  // the automatic rotation keeps the clock.
  frame.closedGroups = GROUP_ALL;
  frame.manualPage = 0;
  assert(displayPage(frame).pages == 7 && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  frame.manualPage = -1;
  assert(displayPage(frame).pages == 1 && displayPage(frame).kind == DisplayPageKind::Clock);
  // A group without pages has no image, and a switched-off image cannot
  // leave its group closed and unreachable.
  frame.closedGroups = 0;
  frame.config.widgets.slots[0].station = 0;
  assert(countPages(frame, DisplayPageKind::StationsIntro, true) == 0);
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = HIDE_CLOUDS;
  assert(countPages(frame, DisplayPageKind::WeatherIntro, true) == 0);
  frame.closedGroups = GROUP_SITES | GROUP_DHV;
  frame.config.widgets.hiddenPages = HIDE_CLOUDS | HIDE_SITES_INTRO | HIDE_DHV_INTRO;
  assert(countPages(frame, DisplayPageKind::SitesIntro, true) == 0);
  assert(countPages(frame, DisplayPageKind::Sites, false) >= 1);
  assert(countPages(frame, DisplayPageKind::Dhv, false) == 1);
  frame.config.widgets.hiddenPages = 0;
  frame.config.widgets.forecast = true;
  frame.config.widgets.slots[0].station = 47800;
  frame.closedGroups = 0;

  // Button: only a long press on the shown group image toggles the group.
  PageNavigation navigation;
  const auto show = [&](DisplayPageKind kind) {
    for (int i = 0; i < 40 && displayPage(frame).kind != kind; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == kind);
  };
  navigation.apply(frame);
  navigation.presented(frame);
  assert(displayPage(frame).kind == DisplayPageKind::Widgets && !navigation.closedGroups());
  // On an ordinary page the long press still releases all pages.
  assert(!navigation.apply(frame, PageButtonAction::AllPages));
  navigation.presented(frame);
  assert(!navigation.closedGroups() && displayPage(frame).kind == DisplayPageKind::Widgets);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  for (const Group& group : groups) {
    show(group.image);
    // Short, double and triple clicks never toggle.
    assert(!navigation.closedGroups());
    assert(navigation.apply(frame, PageButtonAction::AllPages));  // consumed: no splash
    assert(navigation.closedGroups() == group.bit && frame.closedGroups == group.bit);
    assert(displayPage(frame).kind == group.image);  // stays on the image
    navigation.presented(frame);
    // Paging on skips the closed group in both directions.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind != group.content && displayPage(frame).kind != group.image);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == group.image);
    navigation.presented(frame);
    // The image is offered again after a full round.
    const int pages = displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      assert(displayPage(frame).kind != group.content);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == group.image);
    // A fresh snapshot keeps the state; a covered image does not toggle.
    frame.closedGroups = 0;
    navigation.apply(frame);
    assert(frame.closedGroups == group.bit);
    navigation.apply(frame, PageButtonAction::AllPages, false);
    assert(navigation.closedGroups() == group.bit);
    navigation.presented(frame);
    show(group.image);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!navigation.closedGroups() && displayPage(frame).kind == group.image);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.presented(frame);
    assert(group.bit == GROUP_RECEPTION || displayPage(frame).kind == group.content);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.presented(frame);
  }
  // A press that arrives after the panel moved on does not toggle.
  show(DisplayPageKind::SitesIntro);
  navigation.apply(frame, PageButtonAction::Next);  // not presented yet
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.closedGroups());
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);

  // ntfy keeps priority: the long press confirms the message only.
  show(DisplayPageKind::DhvIntro);
  frame.notice.visible = true;
  frame.notice.revision = 7;
  assert(navigation.apply(frame, PageButtonAction::AllPages));
  assert(!navigation.closedGroups() && !frame.notice.visible);
  assert(displayPage(frame).kind == DisplayPageKind::DhvIntro);
  navigation.presented(frame);
  frame.notice.visible = true;
  navigation.apply(frame);
  assert(!frame.notice.visible);  // stays confirmed
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);

  // Closed reception group: reception neither interrupts nor is reachable;
  // opening it again brings radar and OGN back.
  show(DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::AllPages);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Automatic);
  navigation.presented(frame);
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  receiveOgn(frame);
  for (int step = 0; step < 12; ++step) {
    frame.elapsedMs = step*30000;
    frame.widgetElapsedMs = frame.elapsedMs;
    frame.widgetClock = true;
    navigation.apply(frame);
    const auto kind = displayPage(frame).kind;
    assert(kind != DisplayPageKind::Radar && kind != DisplayPageKind::Ogn &&
           kind != DisplayPageKind::ReceptionIntro && kind != DisplayPageKind::Empty);
    assert(!frame.receptionClock);
    navigation.presented(frame);
  }
  assert(receptionImageActive(frame));  // the image still shows the reception
  show(DisplayPageKind::ReceptionIntro);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Status);
  navigation.apply(frame, PageButtonAction::Next);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::AllPages);
  assert(!navigation.closedGroups() && displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
  navigation.presented(frame);
  navigation.apply(frame, PageButtonAction::Previous);
  assert(displayPage(frame).kind == DisplayPageKind::Ogn);
  navigation.apply(frame, PageButtonAction::Automatic);
  assert(displayPage(frame).kind == DisplayPageKind::Radar ||
         displayPage(frame).kind == DisplayPageKind::Ogn);
  // The stored state is restored after a restart.
  PageNavigation restarted;
  restarted.setClosedGroups(GROUP_DHV | 0x80);
  assert(restarted.closedGroups() == GROUP_DHV);
  restarted.apply(frame);
  assert(frame.closedGroups == GROUP_DHV);
}

// The reception image shows the antenna alone without reception and the
// antenna with the pilot for radar or OGN reception. It follows the reception
// live; the group's open or closed state never changes by itself.
static void checkReceptionImage() {
  const auto setReception = [](Snapshot& frame, bool radar, bool ogn) {
    frame.targetCount = radar ? 1 : 0;
    strcpy(frame.targets[0].id, "ABCDEF");
    if (ogn) receiveOgn(frame);
    else {
      frame.ogn[0].available = false;
      collectOgnFavorites(frame);
    }
    assert((frame.ognCount != 0) == ogn);
  };
  // Radar only, both, OGN only, none, OGN again, radar takes over, none.
  const bool sequence[][2] = {{false, false}, {true, false}, {true, true}, {false, true},
                              {false, false}, {false, true}, {true, false}, {false, false}};
  for (const bool closed : {false, true}) {
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    for (int i = 0; i < 20 && displayPage(frame).kind != DisplayPageKind::ReceptionIntro; ++i) {
      navigation.apply(frame, PageButtonAction::Next);
      navigation.presented(frame);
    }
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    if (closed) {
      navigation.apply(frame, PageButtonAction::AllPages);
      navigation.presented(frame);
    }
    const uint8_t state = closed ? GROUP_RECEPTION : 0;
    assert(navigation.closedGroups() == state);
    // Fixed on the image: only its variant follows the reception.
    for (const auto& step : sequence) {
      setReception(frame, step[0], step[1]);
      frame.elapsedMs += 30000;
      navigation.apply(frame);
      assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
      assert(receptionImageActive(frame) == (step[0] || step[1]));
      assert(navigation.closedGroups() == state && frame.closedGroups == state);
      navigation.presented(frame);
    }
    // Opening or closing during reception keeps the variant.
    setReception(frame, true, false);
    navigation.apply(frame);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(navigation.closedGroups() == (state ^ GROUP_RECEPTION));
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && receptionImageActive(frame));
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(navigation.closedGroups() == state && receptionImageActive(frame));
    navigation.presented(frame);
    setReception(frame, false, false);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro && !receptionImageActive(frame));
  }
  // A closed group is never opened by reception, in the automatic rotation
  // or after a restart, for either source, both, or a new reception.
  for (const bool restart : {false, true}) {
    Snapshot frame;
    frame.now = 1800000000;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.setClosedGroups(GROUP_RECEPTION);
    if (!restart) {
      navigation.apply(frame);
      navigation.presented(frame);
    }
    for (int round = 0; round < 2; ++round) {
      for (const auto& step : sequence) {
        setReception(frame, step[0], step[1]);
        frame.elapsedMs += 30000;
        frame.widgetElapsedMs = frame.elapsedMs;
        frame.widgetClock = true;
        navigation.apply(frame);
        const auto kind = displayPage(frame).kind;
        assert(kind == DisplayPageKind::Widgets || kind == DisplayPageKind::Forecast ||
               kind == DisplayPageKind::Clouds);
        assert(frame.manualPage < 0 && !frame.receptionClock);
        assert(navigation.closedGroups() == GROUP_RECEPTION);
        assert(receptionImageActive(frame) == (step[0] || step[1]));
        navigation.presented(frame);
      }
    }
  }
}

static void checkSitesPages() {
  // The launch-sites page follows the weather pages (forecast, then clouds).
  Snapshot frame;
  frame.config.widgets.slots[0].station = 47800;
  frame.sites.enabled = true;
  frame.dhv.pages[0] = 1;
  frame.config.widgets.clock = true;
  const DisplayPageKind order[] = {DisplayPageKind::Widgets, DisplayPageKind::Forecast,
                                   DisplayPageKind::Clouds, DisplayPageKind::SitesIntro,
                                   DisplayPageKind::Sites, DisplayPageKind::Sites,
                                   DisplayPageKind::DhvIntro, DisplayPageKind::Dhv, DisplayPageKind::Clock};
  for (int step = 0; step < 18; ++step) {
    frame.elapsedMs = step*30000;
    const auto page = displayPage(frame);
    assert(page.pages == 9 && page.kind == order[step%9]);
    if (step % 9 == 5) assert(page.sites == sitesPageCount(frame.sites));
  }
  // Disabled feature: no sites page anywhere in the rotation.
  frame.sites.enabled = false;
  for (int step = 0; step < 5; ++step) {
    frame.elapsedMs = step*30000;
    assert(displayPage(frame).pages == 6 && displayPage(frame).kind != DisplayPageKind::Sites &&
           displayPage(frame).kind != DisplayPageKind::SitesIntro);
  }
  // Without the forecast there are no weather pages; sites moves up like
  // every optional page, directly after the widgets.
  frame.sites.enabled = true;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.elapsedMs = 30000;
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
}

static void checkIndependentPages() {
  Snapshot frame;
  frame.sites.enabled = true;
  frame.sites.stationValid = true;
  frame.config.widgets.intervalSeconds = 10;
  for (int forecast = 0; forecast < 2; ++forecast) {
    for (int clouds = 0; clouds < 2; ++clouds) {
      for (int rose = 0; rose < 2; ++rose) {
        frame.config.widgets.forecast = forecast;
        frame.config.widgets.hiddenPages =
            (clouds ? 0 : HIDE_CLOUDS) | (rose ? 0 : HIDE_SITES_ROSE);
        int forecasts = 0, cloudPages = 0, roses = 0, sitePages = 0;
        frame.manualPage = 0;
        const int pages = displayPage(frame).pages;
        for (int i = 0; i < pages; ++i) {
          frame.manualPage = i;
          auto page = displayPage(frame);
          if (page.kind == DisplayPageKind::Forecast) ++forecasts;
          if (page.kind == DisplayPageKind::Clouds) ++cloudPages;
          if (page.kind == DisplayPageKind::Sites) {
            if (page.sites < sitesPageCount(frame.sites)) ++sitePages;
            else ++roses;
          }
        }
        assert(forecasts == forecast && cloudPages == clouds && roses == rose);
        assert(sitePages == sitesPageCount(frame.sites));
        frame.manualPage = -1;
        int autoForecast = 0, autoCloud = 0, autoRose = 0;
        for (int i = 0; i < 1 + forecast + clouds + rose + sitePages; ++i) {
          frame.elapsedMs = i * 10000;
          const auto page = displayPage(frame);
          autoForecast += page.kind == DisplayPageKind::Forecast;
          autoCloud += page.kind == DisplayPageKind::Clouds;
          autoRose += page.kind == DisplayPageKind::Sites && page.sites >= sitePages;
        }
        assert(autoForecast == forecast && autoCloud == clouds && autoRose == rose);
      }
    }
  }
}

static void checkPicturePageSwitches() {
  Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = HIDE_CLOUDS | HIDE_SITES_ROSE;
  frame.config.widgets.intervalSeconds = 10;
  frame.sites.enabled = true;
  frame.dhv.pages[0] = 1;
  for (int mask = 0; mask < 4; ++mask) {
    frame.config.widgets.hiddenPages = HIDE_CLOUDS | HIDE_SITES_ROSE |
        ((mask & 1) ? HIDE_SITES_INTRO : 0) |
        ((mask & 2) ? HIDE_DHV_INTRO : 0);
    for (int manual = 0; manual < 2; ++manual) {
      int sitesIntro = 0, dhvIntro = 0, sites = 0, dhv = 0;
      frame.manualPage = manual ? 0 : -1;
      frame.elapsedMs = 0;
      const int pages = displayPage(frame).pages;
      for (int i = 0; i < pages; ++i) {
        if (manual) frame.manualPage = i;
        else frame.elapsedMs = i * 10000;
        const auto page = displayPage(frame);
        sitesIntro += page.kind == DisplayPageKind::SitesIntro;
        dhvIntro += page.kind == DisplayPageKind::DhvIntro;
        sites += page.kind == DisplayPageKind::Sites;
        dhv += page.kind == DisplayPageKind::Dhv;
      }
      assert(sitesIntro == !(mask & 1) && dhvIntro == !(mask & 2));
      assert(sites == 1 && dhv == 1);
    }
  }
}

static void checkSitesPageTimer() {
  Snapshot frame;
  frame.config.enabled = true;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.config.widgets.clock = true;
  frame.config.widgets.intervalSeconds = 10;
  frame.sites.enabled = true;
  SitesPageTimer timer;
  timer.update(frame, 3500);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 9000);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 20000);  // slow e-paper refresh must not skip the page
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.presented(frame, 22000);
  timer.update(frame, 31999);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  timer.update(frame, 32000);
  assert(displayPage(frame).kind == DisplayPageKind::Sites &&
         displayPage(frame).sites == 0);
  timer.presented(frame, 33000);
  timer.update(frame, 42999);
  assert(displayPage(frame).kind == DisplayPageKind::Sites);
  timer.update(frame, 43000);
  assert(displayPage(frame).kind == DisplayPageKind::Sites &&
         displayPage(frame).sites == sitesPageCount(frame.sites));
  timer.presented(frame, 44000);
  timer.update(frame, 54000);
  assert(displayPage(frame).kind == DisplayPageKind::Clock);

  // An incoming reception or a manual page always interrupts the hold.
  timer.update(frame, 64000);
  assert(displayPage(frame).kind == DisplayPageKind::SitesIntro);
  frame.targetCount = 1;
  timer.update(frame, 65000);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);
  frame.targetCount = 0;
  frame.manualPage = 0;
  timer.update(frame, 66000);
  assert(displayPage(frame).kind == DisplayPageKind::Radar);

  Snapshot dhv;
  dhv.config.enabled = true;
  dhv.config.widgets.forecast = false;
  dhv.config.widgets.hiddenPages |= HIDE_CLOUDS;
  dhv.config.widgets.intervalSeconds = 10;
  dhv.dhv.pages[0] = 1;
  SitesPageTimer dhvTimer;
  dhvTimer.update(dhv, 0);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.update(dhv, 20000);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.presented(dhv, 21000);
  dhvTimer.update(dhv, 30999);
  assert(displayPage(dhv).kind == DisplayPageKind::DhvIntro);
  dhvTimer.update(dhv, 31000);
  assert(displayPage(dhv).kind == DisplayPageKind::Dhv);

  Snapshot multi;
  multi.config.enabled = true;
  multi.config.widgets.forecast = false;
  multi.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  multi.config.widgets.clock = true;
  multi.config.widgets.intervalSeconds = 10;
  multi.sites.enabled = true;
  multi.sites.days[0].rowCount = 5;
  for (int i = 0; i < 5; ++i) multi.sites.days[0].rows[i].slots = 1;
  SitesPageTimer multiTimer;
  multiTimer.update(multi, 0);
  assert(displayPage(multi).kind == DisplayPageKind::SitesIntro);
  multiTimer.presented(multi, 1000);
  multiTimer.update(multi, 11000);
  assert(displayPage(multi).kind == DisplayPageKind::Sites && displayPage(multi).sites == 0);
  multiTimer.update(multi, 30000);  // second page is held until presented too
  assert(displayPage(multi).kind == DisplayPageKind::Sites && displayPage(multi).sites == 0);
  multiTimer.presented(multi, 31000);
  multiTimer.update(multi, 40999);
  assert(displayPage(multi).sites == 0);
  multiTimer.update(multi, 41000);
  assert(displayPage(multi).sites == 1);

  // Changing the page plan during the intro must not freeze rotation.
  for (int scenario = 0; scenario < 3; ++scenario) {
    Snapshot changed;
    changed.config.enabled = true;
    changed.config.widgets.intervalSeconds = 10;
    changed.config.widgets.forecast = false;
    changed.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    changed.config.widgets.clock = true;
    changed.sites.enabled = true;
    SitesPageTimer clock;
    clock.update(changed, 1000);
    assert(displayPage(changed).kind == DisplayPageKind::SitesIntro);
    if (scenario == 0) {
      changed.sites.enabled = false;
      changed.config.widgets.slots[0].station = 123;
    }
    if (scenario == 1) changed.config.widgets.slots[0].station = 123;
    if (scenario == 2) {
      // Move the held position away from Sites with a new interval and plan.
      changed.config.widgets.forecast = true;
      changed.config.widgets.hiddenPages &= ~flat::HIDE_CLOUDS;
      changed.config.widgets.intervalSeconds = 15;
    }
    clock.update(changed, 3000);
    assert(displayPage(changed).kind != DisplayPageKind::SitesIntro);
    const auto first = displayPage(changed);
    clock.update(changed, 19000);
    assert(displayPage(changed).kind != first.kind ||
           displayPage(changed).index != first.index);
  }
}

int main() {
  checkReceptionNavigation();
  checkDhvPages();
  checkOrderedPages();
  checkGroups();
  checkReceptionImage();
  checkSitesPages();
  checkIndependentPages();
  checkPicturePageSwitches();
  checkSitesPageTimer();
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= HIDE_CLOUDS;
    PageNavigation navigation;
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(!receptionImageActive(frame));
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(receptionImageActive(frame));
    frame.targetCount = 0;
    frame.ognCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(receptionImageActive(frame));
    frame.targetCount = 1;
    assert(receptionImageActive(frame));
    frame.targetCount = 0;
    frame.ognCount = 0;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    assert(!receptionImageActive(frame));
  }
  {
    Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.clock = true;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    frame.manualPage = 1;
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    frame.manualPage = 2;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    frame.manualPage = 3;
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    frame.manualPage = -1;
    frame.targetCount = 1;
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.targetCount = 0;
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.forecast = true;
    frame.config.widgets.hiddenPages &= ~flat::HIDE_CLOUDS;
    frame.ognCount = 1;
    assert(widgetPage(frame.config.widgets, 0, 120000, 1).kind == DisplayPageKind::Clock);
    frame.config.widgets.clock = false;
    for (uint32_t time = 0; time < 300000; time += 30000)
      assert(widgetPage(frame.config.widgets, 0, time, 1).kind != DisplayPageKind::Clock);
    int hour, minute;
    char date[16];
    assert(!clockTime(frame, hour, minute, date, sizeof(date)));
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    std::tm utc = {};
    utc.tm_year = 126;
    utc.tm_mon = 11;
    utc.tm_mday = 6;
    utc.tm_hour = 15;
    utc.tm_min = 25;
    frame.now = timegm(&utc);
    assert(clockTime(frame, hour, minute, date, sizeof(date)));
    assert(hour == 16 && minute == 25 && !strcmp(date, "06.12.2026"));
    utc.tm_mon = 5;
    utc.tm_mday = 30;
    utc.tm_hour = 22;
    utc.tm_min = 0;
    frame.now = timegm(&utc);
    assert(clockTime(frame, hour, minute, date, sizeof(date)));
    assert(hour == 0 && minute == 0 && !strcmp(date, "01.07.2026"));
    setenv("TZ", "UTC0", 1);
    tzset();
  }
  {
    PageButton button;
    assert(button.poll(true, 100) == PageButtonAction::None);
    assert(button.poll(false, 110) == PageButtonAction::None);
    assert(button.poll(false, 140) == PageButtonAction::None);
    assert(!button.active());
    assert(button.poll(true, 200) == PageButtonAction::None);
    assert(button.poll(true, 230) == PageButtonAction::None);
    assert(button.poll(false, 300) == PageButtonAction::None);
    assert(button.poll(true, 310) == PageButtonAction::None);
    assert(button.poll(false, 320) == PageButtonAction::None);
    assert(button.poll(false, 350) == PageButtonAction::None);
    assert(button.active());
    assert(button.poll(false, 400) == PageButtonAction::None);
    assert(button.poll(false, 844) == PageButtonAction::None);
    assert(button.poll(false, 845) == PageButtonAction::Next);
    assert(!button.active());
    assert(button.poll(true, 1000) == PageButtonAction::None);
    assert(button.poll(true, 1030) == PageButtonAction::None);
    assert(button.poll(true, 4000) == PageButtonAction::AllPages);
    assert(button.poll(true, 4001) == PageButtonAction::None);
    assert(button.poll(true, 5000) == PageButtonAction::None);
    assert(button.poll(false, 5100) == PageButtonAction::None);
    assert(button.poll(false, 5130) == PageButtonAction::None);
    // A release just before the threshold remains a short press after debounce.
    assert(button.poll(true, 6000) == PageButtonAction::None);
    assert(button.poll(true, 6030) == PageButtonAction::None);
    assert(button.poll(false, 8999) == PageButtonAction::None);
    assert(button.poll(false, 9029) == PageButtonAction::None);
    assert(button.poll(false, 9523) == PageButtonAction::None);
    assert(button.poll(false, 9524) == PageButtonAction::Next);
    assert(tap(button, 10000) == PageButtonAction::None);
    assert(tap(button, 10200) == PageButtonAction::None);
    assert(button.poll(false, 10804) == PageButtonAction::None);
    assert(button.poll(false, 10805) == PageButtonAction::Previous);
    assert(tap(button, 11000) == PageButtonAction::None);
    assert(tap(button, 11200) == PageButtonAction::None);
    assert(tap(button, 11400) == PageButtonAction::Automatic);
    assert(button.poll(false, 12000) == PageButtonAction::None);
    assert(!button.active());
    // A slower triple with gaps close to 525 ms is accepted too, and the
    // third click still fires immediately without waiting out the window.
    assert(tap(button, 40000) == PageButtonAction::None);
    assert(tap(button, 40600) == PageButtonAction::None);
    assert(tap(button, 41200) == PageButtonAction::Automatic);
    assert(button.poll(false, 41450) == PageButtonAction::None);
    assert(!button.active());
    // Holding the second click cancels the pending click sequence.
    assert(tap(button, 13000) == PageButtonAction::None);
    assert(button.poll(true, 13200) == PageButtonAction::None);
    assert(button.poll(true, 13230) == PageButtonAction::None);
    assert(button.poll(true, 16200) == PageButtonAction::AllPages);
    assert(button.poll(true, 16201) == PageButtonAction::None);
    assert(button.poll(false, 16300) == PageButtonAction::None);
    assert(button.poll(false, 16330) == PageButtonAction::None);
    assert(!button.active());
    // Exactly three seconds is a long press, including release debouncing.
    assert(button.poll(true, 17000) == PageButtonAction::None);
    assert(button.poll(true, 17030) == PageButtonAction::None);
    assert(button.poll(false, 20000) == PageButtonAction::None);
    assert(button.poll(false, 20030) == PageButtonAction::AllPages);
    assert(button.poll(false, 20350) == PageButtonAction::None);
    PageButton release;
    assert(release.poll(true, 100) == PageButtonAction::None);
    assert(release.poll(true, 130) == PageButtonAction::None);
    assert(release.poll(false, 3101) == PageButtonAction::None);
    assert(release.poll(false, 3131) == PageButtonAction::AllPages);
    assert(release.poll(false, 3500) == PageButtonAction::None);
    PageButton wrapped;
    assert(wrapped.poll(true, UINT32_MAX-99) == PageButtonAction::None);
    assert(wrapped.poll(true, UINT32_MAX-69) == PageButtonAction::None);
    assert(wrapped.poll(true, 2900) == PageButtonAction::AllPages);
    assert(wrapped.poll(true, 2901) == PageButtonAction::None);
    PageButton wrappedClicks;
    assert(tap(wrappedClicks, UINT32_MAX-199) == PageButtonAction::None);
    assert(wrappedClicks.poll(false, 404) == PageButtonAction::None);
    assert(wrappedClicks.poll(false, 405) == PageButtonAction::Next);
  }
  {
    // Advertising splash: the interval runs from the successful presentation.
    AdvertisingSplash splash;
    assert(!splash.update(1000, 30000) && !splash.onPanel());
    splash.trigger(1000);
    assert(splash.update(1000, 30000));
    assert(!splash.update(1000, 30000, true));  // A notice takes priority.
    assert(splash.update(20000, 30000));  // drawing may take long; still due
    splash.presented(true, 21000);
    assert(splash.onPanel());
    assert(splash.update(50999, 30000));
    assert(!splash.update(51000, 30000));  // 30 s after presentation, not event
    assert(splash.onPanel());              // the panel still shows it
    splash.presented(false, 51200);
    assert(!splash.onPanel() && !splash.update(51200, 30000));
    // A repeated trigger while visible restarts the interval reliably.
    splash.trigger(60000);
    splash.presented(true, 61000);
    splash.trigger(80000);
    assert(splash.update(90999, 30000));
    assert(splash.update(109999, 30000));
    assert(!splash.update(110000, 30000));
    splash.presented(false, 110100);
    // Switching the setting off or paging manually stops a pending splash.
    splash.trigger(120000);
    splash.stop();
    assert(!splash.update(120000, 30000));
    // ... and an active one, which stays on the panel until replaced.
    splash.trigger(130000);
    assert(splash.update(130000, 30000));
    splash.presented(true, 131000);
    splash.stop();
    assert(!splash.update(131500, 30000) && splash.onPanel());
    splash.presented(false, 132000);
    assert(!splash.onPanel());
  }
  {
    // The following press starts at the deadline, before it is debounced.
    PageButton button;
    assert(tap(button, 100) == PageButtonAction::None);          // release edge 180
    assert(button.poll(true, 705) == PageButtonAction::None);    // exactly at the deadline
    assert(button.poll(true, 735) == PageButtonAction::None);
    assert(button.poll(false, 785) == PageButtonAction::None);
    assert(button.poll(false, 815) == PageButtonAction::None);
    assert(tap(button, 1310) == PageButtonAction::Automatic);
    assert(button.poll(false, 2000) == PageButtonAction::None);
    assert(!button.active());
    // Holding that second press must not emit the earlier single click.
    assert(tap(button, 3000) == PageButtonAction::None);         // release edge 3080
    assert(button.poll(true, 3605) == PageButtonAction::None);
    assert(button.poll(true, 3635) == PageButtonAction::None);
    assert(button.poll(true, 6604) == PageButtonAction::None);
    assert(button.poll(true, 6605) == PageButtonAction::AllPages);
    assert(button.poll(false, 6700) == PageButtonAction::None);
    assert(button.poll(false, 6730) == PageButtonAction::None);
    assert(button.poll(false, 7300) == PageButtonAction::None);
    // A genuinely late press begins a separate gesture, not a double click.
    assert(tap(button, 8000) == PageButtonAction::None);         // release edge 8080
    assert(button.poll(true, 8606) == PageButtonAction::Next);   // 526 ms: a new gesture
    assert(button.poll(true, 8636) == PageButtonAction::None);
    assert(button.poll(false, 8700) == PageButtonAction::None);
    assert(button.poll(false, 8730) == PageButtonAction::None);
    assert(button.poll(false, 9225) == PageButtonAction::Next);
    // Contact bounce across the deadline must not split a double click.
    assert(tap(button, 10000) == PageButtonAction::None);        // release edge 10080
    assert(button.poll(true, 10595) == PageButtonAction::None);
    assert(button.poll(false, 10600) == PageButtonAction::None);
    assert(button.poll(false, 10605) == PageButtonAction::None);
    assert(button.poll(true, 10615) == PageButtonAction::None);
    assert(button.poll(true, 10645) == PageButtonAction::None);
    assert(button.poll(false, 10695) == PageButtonAction::None);
    assert(button.poll(false, 10725) == PageButtonAction::None);
    assert(button.poll(false, 11220) == PageButtonAction::Previous);
    assert(!button.active());
  }
  {
    Snapshot frame;
    frame.config.widgets.slots[0].station = 47800;
    frame.sequence = 7;
    frame.elapsedMs = 30000;
    PageNavigation navigation;
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    navigation.presented(frame);
    frame.elapsedMs = 600000;
    frame.sequence = 60;
    frame.now = 1800000000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    assert(frame.sequence == 7 && frame.now == 1800000000 && frame.elapsedMs == 600000);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Radar && frame.targetCount == 0);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(displayPage(frame).slots[0] == 0 && displayPage(frame).pages == 8);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::WeatherIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    frame.elapsedMs = 900000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.apply(frame, PageButtonAction::Previous);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Widgets);
    frame.elapsedMs = 30000;
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Forecast);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clouds);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.slots[0].station = 0;
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    assert(displayPage(frame).pages == 3);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Empty);
  }
  {
    Snapshot frame;
    frame.config.widgets.slots[0].station = 47800;
    PageNavigation navigation;
    navigation.presented(frame);
    frame.notice.visible = true;
    frame.notice.revision = 7;
    navigation.apply(frame);
    assert(frame.notice.visible);
    navigation.presented(frame);
    assert(navigation.apply(frame, PageButtonAction::Next));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(navigation.apply(frame, PageButtonAction::Automatic));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::WeatherIntro);
    frame.notice.visible = true;
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(!frame.notice.visible);
    // Alternating notifications must not reappear on their next visible interval.
    frame.notice.alternate = true;
    frame.notice.visible = false;
    navigation.apply(frame);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    frame.notice.revision = 8;
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(frame.notice.visible);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Widgets);
  }
  {
    Snapshot frame;
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.notice.visible = true;
    PageNavigation navigation;
    assert(navigation.apply(frame, PageButtonAction::Next));
    assert(frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Empty);
    assert(navigation.apply(frame, PageButtonAction::AllPages));
    assert(!frame.notice.visible && displayPage(frame).kind == DisplayPageKind::Empty);
    frame.notice.visible = true;
    navigation.apply(frame);
    assert(!frame.notice.visible);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Status);
  }
  {
    for (bool forecast : {false, true}) {
      Snapshot frame;
      frame.config.widgets.forecast = forecast;
      frame.ognCount = 1;
      frame.config.widgets.slots[0].station = 47800;
      for (int targets : {0, 1}) {
        frame.targetCount = targets;
        frame.manualPage = -1;
        for (int tick = 0; tick < 20; ++tick) {
          frame.elapsedMs = tick*30000;
          assert(displayPage(frame).kind != DisplayPageKind::Status);
        }
        frame.manualPage = 0;
        frame.manualPage = displayPage(frame).pages-1;
        assert(displayPage(frame).kind == DisplayPageKind::Status);
        const uint64_t key = displayPageKey(frame, Layout());
        frame.manualPage = 0;
        assert(displayPage(frame).kind == DisplayPageKind::Radar);
        assert(key != displayPageKey(frame, Layout()));
        PageNavigation navigation;
        navigation.apply(frame, PageButtonAction::AllPages);
        navigation.apply(frame, PageButtonAction::Previous);
        assert(displayPage(frame).kind == DisplayPageKind::Status);
        navigation.presented(frame);
        navigation.apply(frame, PageButtonAction::Next);
        assert(displayPage(frame).kind == DisplayPageKind::Radar);
        navigation.apply(frame, PageButtonAction::Automatic);
        assert(frame.manualPage == -1 && displayPage(frame).kind != DisplayPageKind::Status);
      }
    }
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.clock = true;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::WeatherIntro);
    navigation.presented(frame);
    frame.targetCount = 1;
    frame.elapsedMs = 10000;
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.presented(frame);
    // With only radio reception, neither widgets nor an empty OGN page is reachable.
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Radar && frame.manualPage == 0);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage == 0);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::AllPages);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.presented(frame);
    frame.targetCount = 0;
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    frame.targetCount = 2;
    receiveOgn(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::StationsIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Status);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.presented(frame);
    // Adding or expiring OGN reception must not shift a fixed clock to another page.
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.targetCount = 0;
    frame.ogn[0].available = false;
    collectOgnFavorites(frame);
    frame.elapsedMs = 0;
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Widgets);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.forecast = false;
    frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    frame.config.widgets.clock = true;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::AllPages);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::ReceptionIntro);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.presented(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.elapsedMs += 30000;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    frame.now += OGN_TTL_SECONDS;
    collectOgnFavorites(frame);
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    frame.targetCount = 0;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    // Long-hold protection also survives a reception-free period.
    navigation.presented(frame);
    navigation.apply(frame, PageButtonAction::AllPages);
    navigation.presented(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    navigation.apply(frame, PageButtonAction::Automatic);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.targetCount = 1;
    PageNavigation navigation;
    navigation.apply(frame);
    navigation.presented(frame);
    receiveOgn(frame);
    navigation.apply(frame);
    assert(frame.manualPage < 0 && displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.presented(frame);
    frame.targetCount = 0;
    navigation.apply(frame);
    frame.targetCount = 1;
    navigation.apply(frame);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
    // Commands queued during a refresh retain their order.
    navigation.apply(frame, PageButtonAction::AllPages);
    navigation.apply(frame, PageButtonAction::Next);
    navigation.apply(frame, PageButtonAction::Previous);
    navigation.apply(frame, PageButtonAction::Automatic);
    navigation.apply(frame, PageButtonAction::Next);
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    navigation.apply(frame, PageButtonAction::Previous);
    assert(displayPage(frame).kind == DisplayPageKind::Radar);
  }
  {
    Snapshot frame;
    configureOgn(frame);
    receiveOgn(frame);
    frame.config.widgets.slots[0].station = 47800;
    frame.config.widgets.clock = true;
    frame.targetCount = 3;
    frame.manualPage = 4;
    auto header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.manualPage = 0;
    header = receptionHeader(frame);
    assert(!header.radarCount && !header.ognNames[0]);
    frame.manualPage = 1;
    assert(displayPage(frame).kind == DisplayPageKind::Ogn);
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !header.ognNames[0]);
    frame.manualPage = 8;
    assert(displayPage(frame).kind == DisplayPageKind::Clock);
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.manualPage = 0;
    frame.notice.visible = true;
    header = receptionHeader(frame);
    assert(header.radarCount == 3 && !strcmp(header.ognNames, "Alex"));
    frame.notice.visible = false;
    frame.manualPage = 4;
    frame.config.favorites[0].label[0] = '\0';
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLARM:ABC123"));
    strcpy(frame.config.favorites[2].label, "Ben");
    frame.ognOrder[1] = 2;
    frame.ognCount = 2;
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLARM:ABC123, Ben"));
    frame.config.favorites[0].match[0] = '\0';
    header = receptionHeader(frame);
    assert(!strcmp(header.ognNames, "FLRABC123, Ben"));
    frame.ognCount = 0;
    frame.targetCount = 0;
    header = receptionHeader(frame);
    assert(!header.radarCount && !header.ognNames[0]);
  }
  for (uint16_t seconds : {10, 30, 120}) {
    WidgetSettings config;
    config.intervalSeconds = seconds;
    config.forecastView = ForecastView::Alternating;
    const uint32_t interval = uint32_t(seconds)*1000;
    assert(widgetPage(config, 0, interval-1).forecastView == ForecastView::Daily);
    assert(widgetPage(config, 0, interval).forecastView == ForecastView::Periods);
    assert(widgetPage(config, 0, 2*interval).kind == DisplayPageKind::Clouds);
    assert(widgetPage(config, 0, 3*interval).forecastView == ForecastView::Daily);
  }
  {
    WidgetSettings settings;
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::Forecast);
    for (int i = 0; i < MAX_WIDGETS; ++i) settings.slots[i].station = 47800+i;
    for (int i = 0; i < MAX_WIDGETS; ++i) {
      const auto page = widgetPage(settings, 0, i*30000);
      assert(page.kind == DisplayPageKind::Widgets && page.count == 1 && page.slots[0] == i);
    }
    assert(widgetPage(settings, 0, 360000).kind == DisplayPageKind::Forecast);
    assert(widgetPage(settings, 0, 390000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 420000).kind == DisplayPageKind::Widgets);
    assert(widgetPage(settings, 1, 360000).kind == DisplayPageKind::Radar);
    settings.grid = true;
    for (int i = 0; i < 3; ++i) {
      const auto page = widgetPage(settings, 0, i*30000);
      assert(page.count == 4 && page.slots[0] == 4*i && page.slots[3] == 4*i+3);
    }
    settings.forecast = false;
    settings.hiddenPages |= HIDE_CLOUDS;
    for (auto& slot : settings.slots) slot.page = false;
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::Widgets);
    assert(widgetPage(settings, 0, 0).count == 4);
    for (auto& slot : settings.slots) slot.station = 0;
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::Empty);
    settings.forecast = true;
    settings.hiddenPages &= ~HIDE_CLOUDS;
    settings.forecastView = ForecastView::Daily;
    assert(widgetPage(settings, 0, 0).forecastView == ForecastView::Daily);
    assert(widgetPage(settings, 0, 30000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Forecast);
    settings.forecastView = ForecastView::Alternating;
    assert(widgetPage(settings, 0, 29999).forecastView == ForecastView::Daily);
    assert(widgetPage(settings, 0, 30000).forecastView == ForecastView::Periods);
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Clouds);
    assert(widgetPage(settings, 0, 90000).forecastView == ForecastView::Daily);
    settings.slots[0].station = 47800;
    const auto daily = widgetPage(settings, 0, 30000);
    const auto periods = widgetPage(settings, 0, 60000);
    assert(widgetPage(settings, 0, 0).kind == DisplayPageKind::Widgets);
    assert(daily.kind == DisplayPageKind::Forecast && daily.forecastView == ForecastView::Daily);
    assert(periods.kind == DisplayPageKind::Forecast && periods.forecastView == ForecastView::Periods);
    assert(daily.pages == 4 && periods.pages == 4);
    assert(widgetPage(settings, 1, 60000).kind == DisplayPageKind::Radar);
    settings.forecast = false;
    settings.hiddenPages |= HIDE_CLOUDS;
    assert(widgetPage(settings, 0, 60000).kind == DisplayPageKind::Widgets);
    uint32_t station;
    assert(widgetStationId("w47800", station) && station == 47800);
    assert(widgetStationId("4294967295", station) && station == UINT32_MAX);
    assert(!widgetStationId("4294967296", station));
    assert(!widgetStationId("0", station));
    assert(!widgetStationId("47800.svg", station));
    WidgetConfig config;
    config.station = 47800;
    config.style = 1;
    strcpy(config.timezone, "Etc/GMT+1");
    char url[300];
    assert(widgetUrl(config, url, sizeof(url)));
    config.style = 2;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "style=timeline"));
    config.style = 3;
    assert(widgetUrl(config, url, sizeof(url)) && strstr(url, "style=rose"));
    config.style = 4;
    assert(!widgetUrl(config, url, sizeof(url)));
    config.style = 1;
    assert(widgetUrl(config, url, sizeof(url)));
    assert(strstr(url, "/47800.svg?style=rose") && strstr(url, "tz=Etc/GMT%2B1"));
    config.minutes = 31;
    assert(!widgetUrl(config, url, sizeof(url)));
  }
  {
    char normalized[49], error[112];
    assert(normalizeFavorite(" fanet:abc123, flarm:def456,adsl:123456 ",
                             normalized, sizeof(normalized), error, sizeof(error)));
    assert(!strcmp(normalized, "FANET:ABC123,FLARM:DEF456,ADSL:123456"));
    assert(!normalizeFavorite("FANET:ZZZZZZ", normalized, sizeof(normalized), error, sizeof(error)));
    assert(!normalizeFavorite("FANET:ABC123,", normalized, sizeof(normalized), error, sizeof(error)));
    assert(!normalizeFavorite("FANET:ABC123,FANET:123456",
                              normalized, sizeof(normalized), error, sizeof(error)));
    Snapshot raw;
    raw.targetCount = 3;
    for (int i = 0; i < 3; ++i) {
      Target& target = raw.targets[i];
      strcpy(target.id, "ABCDEF");
      target.protocol = i;
      target.aircraft = i == 0 ? 1 : 0;
      target.ageMs = (3-i)*1000;
      target.altitude = 1200+i*100;
    }
    strcpy(raw.targets[0].name, "Anna");
    raw.config.protocols = 0;
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    for (int count : raw.status.aircraftByProtocol) assert(count == 1);
    raw.targets[1].airborne = false;
    raw.targets[2].ageMs = TARGET_TTL_MS;
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    assert(raw.status.aircraftByProtocol[0] == 1 &&
           raw.status.aircraftByProtocol[1] == 0 && raw.status.aircraftByProtocol[2] == 0);
    raw.targets[1].airborne = true;
    raw.targets[2].ageMs = 1000;
    raw.config.protocols = 7;
    Snapshot merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].sourceMask == 7);
    assert(merged.targets[0].protocol == 2 && merged.targets[0].altitude == 1400);
    assert(merged.targets[0].aircraft == 1 && !strcmp(merged.targets[0].name, "Anna"));
    for (int mask = 0; mask < 8; ++mask) {
      merged = raw;
      merged.config.protocols = mask;
      mergeDisplayTargets(merged);
      assert(merged.targetCount == (mask ? 1 : 0));
      if (mask) assert(merged.targets[0].sourceMask == mask);
    }
    merged = raw;
    merged.config.protocols = 1;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].protocol == 0 &&
           merged.targets[0].sourceMask == 1 && merged.targets[0].altitude == 1200);
    merged = raw;
    merged.config.protocols = 0;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 0);
    strcpy(raw.targets[0].id, "ABC123");
    strcpy(raw.targets[1].id, "DEF456");
    strcpy(raw.targets[2].id, "123456");
    strcpy(raw.targets[1].name, "Anna");
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 3);  // Names or proximity are not identity proof.
    strcpy(raw.config.favorites[0].match, "FANET:ABC123,FLARM:DEF456,ADSL:123456");
    strcpy(raw.config.favorites[0].label, "Anna Berg");
    collectReceptionTargets(raw);
    assert(raw.status.aircraftCount == 1);
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && favoriteRank(merged.config, merged.targets[0]) == 0);
    assert(!strcmp(targetName(merged, 0), "Anna Berg"));
    merged.config.favoritesOnly = true;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1);
    merged = raw;
    merged.config.favorites[0] = Favorite();
    merged.config.favoritesOnly = true;
    mergeDisplayTargets(merged);
    filterDisplayTargets(merged);
    assert(merged.targetCount == 0);
    merged = raw;
    mergeDisplayTargets(merged);
    merged.config.targetTypes = 1;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1);
    merged.config.targetTypes = 4;
    merged.targets[0].airborne = false;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 1 && isPedestrian(merged.targets[0]));
    merged.config.targetTypes = 2;
    filterDisplayTargets(merged);
    assert(merged.targetCount == 0);
    raw.targets[0].ageMs = raw.targets[1].ageMs = 180000;
    raw.targets[2].ageMs = 179999;
    merged = raw;
    mergeDisplayTargets(merged);
    assert(merged.targetCount == 1 && merged.targets[0].sourceMask == 4);
    raw.targets[2].ageMs = 180000;
    mergeDisplayTargets(raw);
    assert(raw.targetCount == 0);
    Snapshot linked;
    linked.targetCount = 3;
    strcpy(linked.targets[0].id, "000001");
    strcpy(linked.targets[1].id, "000002");
    strcpy(linked.targets[2].id, "FFFFFF");
    strcpy(linked.config.favorites[0].match, "FANET:000001,FLARM:FFFFFF");
    strcpy(linked.config.favorites[1].match, "FANET:000002,ADSL:FFFFFF");
    mergeDisplayTargets(linked);
    assert(linked.targetCount == 1);
    assert(!strcmp(linked.targets[0].identityId, "000001"));
    for (int mask = 0; mask < 16; ++mask) {
      Snapshot types;
      types.config.targetTypes = mask;
      types.targetCount = 4;
      types.targets[0].aircraft = 1;
      types.targets[1].aircraft = 5;
      types.targets[1].airborne = false;
      types.targets[2].airborne = false;
      types.targets[2].groundState = 1;
      types.targets[3].airborne = false;
      filterDisplayTargets(types);
      int expected = 0;
      for (int bit = 0; bit < 4; ++bit) expected += bool(mask & (1 << bit));
      assert(types.targetCount == expected);
    }
  }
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
    strcpy(target.identityId, target.id);
    strcpy(target.id, "999999");
    target.protocol = 1;
    history.update(target, 180002, 180002);
    assert(target.trailCount == 2);
    target.airborne = false;
    history.update(target, 180003, 180003);
    assert(target.trailCount == 0);
    target.airborne = true;
    history.update(target, 180004, 180004);
    assert(target.trailCount == 1);
    history.clear();
    history.update(target, 180005, 180005);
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
  assert(favoriteRank(s.config, s.targets[19]) == 0);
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
    for (const RangeLabel& range : l.ranges) assert(!overlaps(a.rect, range.rect));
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
