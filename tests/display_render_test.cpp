#include "display_render.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <fstream>
#include <string>
#include <ctime>
#include "panel_text.h"

#include "panel_render.inc"
#include <Fonts/FlatSansBold12pt.h>

using Pixels = std::array<uint8_t, 48000>;

static Pixels image(const flat::Snapshot& snapshot, flat::DisplayBackgroundState* state = nullptr) {
  Pixels pixels;
  present(pixels.data(), snapshot, state);
  return pixels;
}

static void checkRefreshSignature() {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  strcpy(frame.updated, "12:00:00");
  const Pixels first = image(frame);
  const uint64_t signature = flat::displayFrameSignature(first.data(), frame);
  strcpy(frame.updated, "12:01:10");
  const Pixels clockOnly = image(frame);
  assert(first != clockOnly);
  assert(signature == flat::displayFrameSignature(clockOnly.data(), frame));
  strcpy(frame.station, "Changed");
  const Pixels station = image(frame);
  assert(signature != flat::displayFrameSignature(station.data(), frame));
  frame.manualPage = 0;
  frame.targetCount = 1;
  strcpy(frame.targets[0].id, "ABCDEF");
  const Pixels fresh = image(frame);
  frame.targets[0].ageMs = 10000;
  const Pixels older = image(frame);
  assert(flat::displayFrameSignature(fresh.data(), frame) !=
         flat::displayFrameSignature(older.data(), frame));
  frame.manualPage = 1;
  const Pixels one = image(frame);
  frame.targetCount = 2;
  const Pixels two = image(frame);
  assert(flat::displayFrameSignature(one.data(), frame) !=
         flat::displayFrameSignature(two.data(), frame));
}

static bool sameArea(const Pixels& a, const Pixels& b, int x, int y, int width, int height) {
  for (int row = y; row < y+height; ++row)
    for (int column = x; column < x+width; ++column) {
      const auto mask = 0x80 >> (column%8);
      if ((a[row*100+column/8] & mask) != (b[row*100+column/8] & mask)) return false;
    }
  return true;
}

static void checkBackground(flat::Snapshot snapshot);

static bool shows(const Pixels& pixels, int x, int y, int scale, const char* cp437) {
  Pixels expected;
  PanelCanvas panel(expected.data());
  panel.fillScreen(0xFFFF);
  panel.cp437(true);
  panel.setTextColor(0x0000);
  panel.setTextSize(scale);
  panel.setCursor(x, y);
  panel.print(cp437);
  return sameArea(pixels, expected, x, y, int(strlen(cp437))*6*scale, 8*scale);
}

static bool showsCentredTitle(const Pixels& pixels, int cx, int baseline, const char* text) {
  Pixels expected;
  PanelCanvas panel(expected.data());
  panel.fillScreen(0xFFFF);
  panel.setFont(&FlatSansBold12pt);
  panel.setTextColor(0x0000);
  int16_t left, top;
  uint16_t width, height;
  panel.getTextBounds(text, 0, 0, &left, &top, &width, &height);
  panel.setCursor(cx-int(width)/2-left, baseline);
  panel.print(text);
  return sameArea(pixels, expected, cx-int(width)/2, baseline+top, width, height);
}

static void checkReceptionHeaders() {
  flat::Snapshot frame;
  frame.config.widgets.slots[0].station = 47800;
  frame.config.widgets.clock = true;
  frame.config.ogn[0].enabled = true;
  strcpy(frame.config.ogn[0].callsign, "FLRABC123");
  strcpy(frame.config.favorites[0].match, "FLARM:ABC123");
  strcpy(frame.config.favorites[0].label, "Alex");
  frame.now = 1800000000;
  frame.ogn[0].available = true;
  frame.ogn[0].timestamp = frame.now;
  // The radar and OGN pages lead the manual order only while their source
  // receives, so the same page is looked up again after each change.
  const auto select = [&frame](flat::DisplayPageKind kind) {
    frame.manualPage = 0;
    const int pages = flat::displayPage(frame).pages;
    for (int i = 0; i < pages; ++i) {
      frame.manualPage = i;
      if (flat::displayPage(frame).kind == kind) return;
    }
    assert(false);
  };
  for (const auto kind : {flat::DisplayPageKind::Widgets, flat::DisplayPageKind::Forecast,
                          flat::DisplayPageKind::Clouds, flat::DisplayPageKind::Clock}) {
    frame.ognCount = frame.targetCount = 0;
    select(kind);
    const Pixels empty = image(frame);
    frame.ognCount = 1;
    select(kind);
    const Pixels ogn = image(frame);
    assert(!sameArea(empty, ogn, 0, 0, 800, 54));
    strcpy(frame.config.favorites[0].label, "Ben");
    const Pixels renamed = image(frame);
    assert(!sameArea(ogn, renamed, 0, 0, 800, 54));
    strcpy(frame.config.favorites[0].label, "Alex");
    frame.targetCount = 2;
    select(kind);
    const Pixels both = image(frame);
    assert(!sameArea(ogn, both, 0, 0, 800, 54));
    frame.targetCount = 3;
    assert(!sameArea(both, image(frame), 0, 0, 800, 54));
    if (flat::displayPage(frame).kind != flat::DisplayPageKind::Status)
      checkBackground(frame);
    if (flat::displayPage(frame).kind == flat::DisplayPageKind::Widgets)
      assert(sameArea(empty, both, 0, 54, 800, 410));
    if (flat::displayPage(frame).kind == flat::DisplayPageKind::Clock) {
      assert(sameArea(empty, both, 0, 0, 440, 480));
      assert(sameArea(empty, both, 440, 140, 360, 340));
    }
  }
  frame.manualPage = 0;
  frame.targetCount = 1;
  frame.ognCount = 0;
  const Pixels radar = image(frame);
  frame.ognCount = 1;
  assert(sameArea(radar, image(frame), 0, 0, 800, 54));
  frame.manualPage = 1;
  assert(flat::displayPage(frame).kind == flat::DisplayPageKind::Ogn);
  const Pixels ognPage = image(frame);
  strcpy(frame.config.favorites[0].label, "Ben");
  assert(sameArea(ognPage, image(frame), 0, 0, 800, 54));
  frame.targetCount = 2;
  assert(!sameArea(ognPage, image(frame), 0, 0, 800, 54));
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Testnachricht");
  frame.targetCount = frame.ognCount = 0;
  const Pixels notice = image(frame);
  frame.targetCount = frame.ognCount = 1;
  const Pixels receivedNotice = image(frame);
  assert(!sameArea(notice, receivedNotice, 300, 0, 500, 60));
  assert(sameArea(notice, receivedNotice, 0, 61, 800, 419));
  checkBackground(frame);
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
  radar.elapsedMs = 30000;  // the radar page follows the group image
  assert(flat::displayPage(radar).kind == flat::DisplayPageKind::Radar);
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
    snapshot.elapsedMs = i < 2 ? 60000 : 90000;
    const Pixels pixels = image(snapshot);
    std::ofstream output(directory+"/"+names[i]+".pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : pixels) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

// Dark pixels in a rectangle of a white-background frame.
static int ink(const Pixels& pixels, int x, int y, int width, int height) {
  int count = 0;
  for (int row = y; row < y+height; ++row)
    for (int column = x; column < x+width; ++column)
      count += !(pixels[row*100+column/8] & (0x80 >> (column%8)));
  return count;
}

#include <Fonts/FlatSansBold24pt.h>
#include "reception_quiet_image.inc"
#include "reception_active_image.inc"
#include "weather_stations_intro_image.inc"
#include "weather_intro_image.inc"
#include "launch_sites_intro_image.inc"
#include "dhv_xc_intro_image.inc"
#include "compass_intro_image.inc"

// Every group image carries its group's name and state along the bottom.
static void checkGroupLabels(const char* examples) {
  struct Group { uint8_t bit; const char* latin1; const uint8_t* photo; const char* file; };
  const Group groups[] = {
      {flat::GROUP_RECEPTION, "Empfang", kReceptionQuietImage, "empfang"},
      {flat::GROUP_STATIONS, "Wetterstationen", kWeatherStationsIntroImage, "wetterstationen"},
      {flat::GROUP_WEATHER, "Wetterbericht", kWeatherIntroImage, "wetterbericht"},
      {flat::GROUP_SITES, "Fluggel\xe4nde", kLaunchSitesIntroImage, "fluggelaende"},
      {flat::GROUP_COMPASS, "Kompass Fluggebiete", kCompassIntroImage, "kompass"},
      {flat::GROUP_DHV, "DHV-XC", kDhvXcIntroImage, "dhv-xc"}};
  const int top = flat::GROUP_LABEL_TOP, height = 480-top;
  Pixels firstOpen, firstClosed;
  for (const Group& group : groups) {
    Pixels photo;
    memcpy(photo.data(), group.photo, photo.size());
    Pixels open = photo, closed = photo;
    PanelCanvas openPanel(open.data()), closedPanel(closed.data());
    flat::renderGroupLabel(openPanel, group.bit, false);
    flat::renderGroupLabel(closedPanel, group.bit, true);
    // The photo above the bar is untouched.
    assert(sameArea(open, photo, 0, 0, 800, top-2) && sameArea(closed, photo, 0, 0, 800, top-2));
    // The name stands exactly as the large title font writes it, on clean paper.
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setFont(&FlatSansBold24pt);
    panel.setTextColor(0x0000);
    panel.setCursor(18, 466);
    panel.print(group.latin1);
    assert(ink(expected, 0, top+3, 500, height-3) > 1500);  // large enough to read
    assert(sameArea(open, expected, 0, top+3, 500, height-3));
    // Closed: the same bar inverted, so the state is visible at a glance.
    const int area = 800*(height-3);
    assert(ink(open, 0, top+3, 800, height-3) < area/4);
    assert(ink(closed, 0, top+3, 800, height-3) > area*3/4);
    assert(ink(open, 0, top+3, 500, height-3)+ink(closed, 0, top+3, 500, height-3) ==
           500*(height-3));
    // State and hint on the right are the same for every group.
    assert(ink(open, 500, top+3, 300, height-3) > 600);
    if (group.bit == flat::GROUP_RECEPTION) { firstOpen = open; firstClosed = closed; }
    assert(sameArea(open, firstOpen, 500, top, 300, height));
    assert(sameArea(closed, firstClosed, 500, top, 300, height));
    assert(group.bit == flat::GROUP_RECEPTION || !sameArea(open, firstOpen, 0, top, 500, height));
    if (examples) {
      for (const bool shut : {false, true}) {
        std::ofstream output(std::string(examples)+"/gruppenbild-"+group.file+
                             (shut ? "-geschlossen.pbm" : ".pbm"), std::ios::binary);
        output << "P4\n800 480\n";
        for (uint8_t pixel : shut ? closed : open) output.put(char(~pixel));
      }
    }
  }
  // Reception image: the picture follows the reception (antenna alone or
  // antenna with pilot), the caption only the state the user chose.
  {
    const int top = flat::GROUP_LABEL_TOP;
    assert(memcmp(kReceptionQuietImage, kReceptionActiveImage, 48000));
    Pixels shown[2][2];  // [reception][closed]
    for (int reception = 0; reception < 2; ++reception) {
      for (int closed = 0; closed < 2; ++closed) {
        Pixels& pixels = shown[reception][closed];
        memcpy(pixels.data(), reception ? kReceptionActiveImage : kReceptionQuietImage, 48000);
        PanelCanvas panel(pixels.data());
        flat::renderGroupLabel(panel, flat::GROUP_RECEPTION, closed);
      }
    }
    for (int closed = 0; closed < 2; ++closed) {
      // Same caption with and without reception; different picture.
      assert(sameArea(shown[0][closed], shown[1][closed], 0, top-2, 800, 482-top));
      assert(!sameArea(shown[0][closed], shown[1][closed], 0, 0, 800, top-2));
    }
    for (int reception = 0; reception < 2; ++reception) {
      // Same picture open and closed; different caption.
      assert(sameArea(shown[reception][0], shown[reception][1], 0, 0, 800, top-2));
      assert(!sameArea(shown[reception][0], shown[reception][1], 0, top, 800, 480-top));
    }
    assert(shown[0][0] == firstOpen && shown[0][1] == firstClosed);
    // The open caption reads "Gruppe offen".
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setFont(&FlatSansBold12pt);
    panel.setTextColor(0x0000);
    int16_t left, y;
    uint16_t width, height;
    panel.getTextBounds("Gruppe offen", 0, 0, &left, &y, &width, &height);
    panel.setCursor(782-int(width)-left, 447);
    panel.print("Gruppe offen");
    // Compared above the baseline; the hint line follows closely below.
    assert(ink(expected, 500, 447+y, 300, -y) > 300);
    assert(sameArea(shown[1][0], expected, 500, 447+y, 300, -y));
    if (examples) {
      std::ofstream output(std::string(examples)+"/gruppenbild-empfang-aktiv.pbm", std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : shown[1][0]) output.put(char(~pixel));
      std::ofstream shut(std::string(examples)+"/gruppenbild-empfang-aktiv-geschlossen.pbm",
                         std::ios::binary);
      shut << "P4\n800 480\n";
      for (uint8_t pixel : shown[1][1]) shut.put(char(~pixel));
    }
  }
  // "offen" and "geschlossen" differ, also apart from the inversion.
  Pixels inverted = firstClosed;
  for (uint8_t& byte : inverted) byte = ~byte;
  assert(!sameArea(firstOpen, inverted, 500, top+3, 300, height-3));
}

// Invented fixture flights; nothing here is a DHV-XC value.
static void fixtureFlights(flat::DhvClub& club, const char* date, int count, int points) {
  for (int i = 0; i < count; ++i) {
    flat::DhvFlight& flight = club.flights[club.count];
    flight.id = 1000+club.count;
    strcpy(flight.date, date);
    strcpy(flight.start, "11:42");
    strcpy(flight.landing, "16:05");
    snprintf(flight.pilot, sizeof(flight.pilot), "Beispielpilot %d", club.count+1);
    strcpy(flight.place, "Beispielberg");
    flight.points = points-i*7.25f;
    flight.km = 102.3f-i*5;
    flight.duration = 15829-i*600;
    flight.hasPoints = flight.hasKm = flight.hasDuration = true;
    ++club.count;
  }
  club.latest = 0;
  while (club.latest < club.count && !strcmp(club.flights[club.latest].date, club.flights[0].date))
    ++club.latest;
  club.truncated = club.latest > flat::DHV_DAY_FLIGHTS;
  if (club.truncated) club.latest = flat::DHV_DAY_FLIGHTS;
  club.shown = club.latest >= 6 ? club.latest : std::min<int>(club.count, 6);
}

static void checkDhvPages(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  std::tm stamp = {};
  stamp.tm_year = 126;
  stamp.tm_mon = 6;
  stamp.tm_mday = 12;
  stamp.tm_hour = 18;
  frame.now = timegm(&stamp);
  static flat::DhvClub list, older, none;
  list = flat::DhvClub();
  strcpy(list.name, "Beispielverein (Testdaten) e.V.");
  fixtureFlights(list, "2026-07-12", 12, 150);
  assert(list.shown == 12 && flat::dhvPages(list.shown) == 2 && !list.truncated);
  auto& view = frame.dhv.clubs[0];
  view.data = &list;
  view.id = "123";
  view.fetched = frame.now;
  frame.dhv.pages[0] = 2;
  const auto rows = [](const Pixels& pixels) {
    int count = 0;
    // Every flight row starts with a rule across the panel and holds two text lines.
    for (int row = 0; row < 6; ++row)
      count += ink(pixels, 0, 130+row*55, 800, 1) == 800 && ink(pixels, 50, 131+row*55, 740, 50) > 400;
    return count;
  };
  const auto numbered = [](const Pixels& pixels, int row, int number) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.setTextColor(0x0000);
    panel.setTextSize(2);
    panel.setCursor(12, 136+row*55);
    panel.print(number);
    return sameArea(pixels, expected, 12, 136+row*55, 32, 16);
  };
  // Text as the panel font draws it; umlauts are given as their CP437 codes, so
  // that "ae" in place of the real letter does not pass.
  // Twelve flights of one day: six on each of the two pages, each with all its columns.
  Pixels pages[2];
  for (int page = 0; page < 2; ++page) {
    frame.elapsedMs = (page+2)*30000;
    assert(flat::displayPage(frame).kind == flat::DisplayPageKind::Dhv);
    pages[page] = image(frame);
    assert(rows(pages[page]) == 6);
    for (int row = 0; row < 6; ++row) {
      // One day: numbered through across both pages, thin rules only.
      assert(numbered(pages[page], row, page*6+row+1));
      assert(ink(pages[page], 0, 128+row*55, 800, 5) == 800);
      assert(ink(pages[page], 396, 133+row*55, 124, 22) > 1800);
      assert(ink(pages[page], 400, 136+row*55, 108, 16) < 108*16);
      for (int column : {56, 396, 530, 682})
        for (int line : {6, 28}) assert(ink(pages[page], column, 130+row*55+line, 100, 16) > 40);
    }
    assert(shows(pages[page], 12, 86, 2, "Flugtag 12.07.2026: 12 Fl\201ge"));
    // No text reaches into the footer or the panel's right edge.
    assert(!ink(pages[page], 0, 461, 800, 3) && !ink(pages[page], 794, 60, 6, 44));
    for (int row = 0; row < 6; ++row) assert(!ink(pages[page], 794, 131+row*55, 6, 54));
    if (examples) {
      std::ofstream output(std::string(examples)+"/bedienung-dhv-xc-"+char('1'+page)+".pbm",
                           std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t byte : pages[page]) output.put(static_cast<char>(~byte));
      assert(output.good());
    }
  }
  assert(pages[0] != pages[1]);
  assert(flat::displayFrameSignature(pages[0].data(), frame) !=
         flat::displayFrameSignature(pages[1].data(), frame));
  frame.elapsedMs = 60000;
  checkBackground(frame);
  // A day with more than twelve flights says that these are its best twelve.
  list.truncated = true;
  const Pixels selection = image(frame);
  assert(rows(selection) == 6 && !sameArea(selection, pages[0], 0, 84, 470, 18));
  assert(sameArea(selection, pages[0], 0, 130, 800, 330));
  list.truncated = false;
  // Seven flights: the second page holds the seventh alone, and no older flight.
  // A list that shrank after the snapshot was taken shows its last page, not garbage.
  frame.elapsedMs = 90000;
  list.shown = list.latest = 7;
  assert(rows(image(frame)) == 1);
  list.shown = list.latest = 3;
  assert(rows(image(frame)) == 3);
  list.shown = list.latest = 12;
  frame.elapsedMs = 60000;

  // Missing values and the longest names stay inside their columns.
  flat::DhvFlight& sparse = list.flights[0];
  const flat::DhvFlight complete = sparse;
  sparse.hasPoints = sparse.hasKm = sparse.hasDuration = false;
  sparse.landing[0] = '\0';
  const Pixels missing = image(frame);
  assert(missing != pages[0] && rows(missing) == 6);
  assert(ink(missing, 396, 133, 124, 22) < 1000);
  assert(shows(missing, 396, 136, 2, "n.v."));
  sparse = complete;
  // The largest value the parser lets through stays inside its badge and
  // leaves the gap to the next column free.
  sparse.points = 99999.99f;
  const Pixels most = image(frame);
  assert(ink(most, 396, 133, 124, 22) > 1800 && ink(most, 400, 136, 96, 16) < 96*16-200);
  assert(ink(most, 496, 135, 20, 18) == 20*18 && !ink(most, 520, 131, 10, 50));
  assert(sameArea(most, pages[0], 0, 185, 800, 275) && sameArea(most, pages[0], 396, 156, 124, 20));
  sparse = complete;
  strcpy(sparse.pilot, "Maximiliane-Alexandra von Beispielhausen");
  strcpy(sparse.place, "Startplatz mit einem sehr langen Namen 1");
  assert(strlen(sparse.pilot) == 40 && strlen(sparse.place) == 40);
  const Pixels longNames = image(frame);
  assert(ink(longNames, 56, 136, 330, 40) > 300 && !ink(longNames, 386, 131, 10, 50));
  sparse = complete;

  // Fewer than six flights on the newest day: older ones fill the single page.
  older = flat::DhvClub();
  strcpy(older.name, list.name);
  fixtureFlights(older, "2027-01-02", 1, 40);
  fixtureFlights(older, "2026-12-30", 3, 90);
  fixtureFlights(older, "2026-06-28", 5, 70);
  older.latest = 1;
  older.shown = 6;
  view.data = &older;
  frame.dhv.pages[0] = 1;
  const Pixels topped = image(frame);
  assert(rows(topped) == 6 && flat::displayPage(frame).pages == 3);
  const int ranks[] = {1, 1, 2, 3, 1, 2};
  for (int row = 0; row < 6; ++row) {
    assert(numbered(topped, row, ranks[row]));
    // A new day starts under a rule three pixels high, a further flight of the
    // same day under one pixel. Either way two free pixel rows follow, so the
    // black points badge never merges with the rule.
    const bool newDay = row == 1 || row == 4;
    assert(ink(topped, 0, 127+row*55, 800, 4) == (newDay ? 2400 : 800));
    assert(ink(topped, 0, 128+row*55, 800, 2) == (newDay ? 1600 : 0));
    assert(!ink(topped, 0, 131+row*55, 800, 2));
    assert(ink(topped, 396, 133+row*55, 124, 22) > 1800);
  }
  assert(shows(topped, 12, 86, 2, "02.01.2027: 1 Flug + \204ltere"));
  char note[120], fetchedAt[24];
  std::tm fetchedLocal;
  const time_t fetchedTime = view.fetched;
  assert(localtime_r(&fetchedTime, &fetchedLocal));
  strftime(fetchedAt, sizeof(fetchedAt), "%d.%m. %H:%M", &fetchedLocal);
  snprintf(note, sizeof(note), "Vereins-ID 123 | Stand %s | Abruf alle 30 min | "
           "h\224chstens 12 Fl\201ge des Tages", fetchedAt);
  assert(shows(topped, 12, 106, 1, note));
  older.shown = 4;  // only four flights exist at all: no invented rows
  assert(rows(image(frame)) == 4);
  older.shown = 6;

  // Two clubs: the second club's page names its position.
  frame.dhv.pages[1] = 1;
  frame.dhv.clubs[1].data = &older;
  frame.dhv.clubs[1].id = "456";
  const Pixels firstOfTwo = image(frame);
  if (examples) {
    std::ofstream output(std::string(examples)+"/bedienung-dhv-xc-aeltere.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : firstOfTwo) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
  assert(!sameArea(firstOfTwo, topped, 480, 84, 316, 18));
  frame.elapsedMs = 90000;
  assert(flat::displayPage(frame).dhv == 1 && !sameArea(image(frame), firstOfTwo, 480, 84, 316, 18));
  frame.elapsedMs = 60000;
  frame.dhv.pages[1] = 0;

  // Stale data keeps its date and shows the failure in an inverted bar.
  assert(ink(topped, 0, 104, 800, 12) < 2000);
  view.error = "DHV-XC HTTP 503: HTTP-Fehler";
  const Pixels stale = image(frame);
  assert(ink(stale, 0, 104, 800, 12) > 7000 && rows(stale) == 6);
  view.error = "";
  older.name[0] = '\0';  // the service named no club: said so, own label shown
  view.label = "Mein Verein";
  const Pixels unnamed = image(frame);
  assert(ink(unnamed, 0, 104, 800, 12) > 7000 && !sameArea(unnamed, topped, 0, 58, 500, 26));
  strcpy(older.name, list.name);

  // No list yet, an error, or an ID without flights: a readable message, no rows.
  view.data = nullptr;
  view.loading = true;
  const Pixels loading = image(frame);
  assert(!rows(loading) && ink(loading, 0, 58, 800, 400) > 1500);
  view.loading = false;
  view.error = "DHV-XC: Liste nennt mehrere Vereine - Vereins-ID pruefen";
  const Pixels refused = image(frame);
  assert(refused != loading && !rows(refused) && ink(refused, 0, 180, 800, 60) > 1500);
  view.error = "";
  none = flat::DhvClub();
  view.data = &none;
  const Pixels empty = image(frame);
  assert(empty != refused && !rows(empty) && ink(empty, 0, 180, 800, 60) > 1500);
}

// "Windprognose & Fluggelände": fixture view only, no real forecast or site.
// Exactly ONE page in the approved weather-report layout (3 day columns x 3
// time bands), with the adaptive row grid (2 -> 3 -> 4 rows per band), the
// nearest-first truncation with "+N", the launch-sector compass with the
// exact-degree external wind arrow and the per-band empty reasons.
static void checkSitesRender(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  strcpy(frame.station, "BEISPIEL");
  strcpy(frame.updated, "BEISPIEL");
  flat::SitesView& view = frame.sites;
  view.enabled = true;
  int sitesIdx[8];
  int sitesCount = 0;
  const auto findSitesPages = [&]() {
    sitesCount = 0;
    frame.manualPage = 0;
    const int pages = flat::displayPage(frame).pages;
    for (int i = 0; i < pages && sitesCount < 8; ++i) {
      frame.manualPage = i;
      const auto page = flat::displayPage(frame);
      if (page.kind == flat::DisplayPageKind::Sites && page.sites < flat::sitesPageCount(view))
        sitesIdx[sitesCount++] = i;
    }
    assert(sitesCount > 0);
    frame.manualPage = sitesIdx[0];
  };
  findSitesPages();
  const auto shows = [](const Pixels& pixels, int x, int y, int scale, const char* cp437) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.cp437(true);
    panel.setTextColor(0x0000);
    panel.setTextSize(scale);
    panel.setCursor(x, y);
    panel.print(cp437);
    return sameArea(pixels, expected, x, y, int(strlen(cp437))*6*scale, 8*scale);
  };
  // Faux-bold band header text: the renderer prints it twice, one pixel apart.
  const auto showsBold = [](const Pixels& pixels, int x, int y, const char* cp437) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0xFFFF);
    panel.cp437(true);
    panel.setTextColor(0x0000);
    panel.setTextSize(1);
    panel.setCursor(x, y);
    panel.print(cp437);
    panel.setCursor(x+1, y);
    panel.print(cp437);
    return sameArea(pixels, expected, x, y, int(strlen(cp437))*6+1, 8);
  };
  // Day-header date line: white text centred on the inverted strip.
  const auto showsInverted = [](const Pixels& pixels, int x, int y, const char* cp437) {
    Pixels expected;
    PanelCanvas panel(expected.data());
    panel.fillScreen(0x0000);
    panel.cp437(true);
    panel.setTextColor(0xFFFF);
    panel.setTextSize(1);
    panel.setCursor(x, y);
    panel.print(cp437);
    return sameArea(pixels, expected, x, y, int(strlen(cp437))*6, 8);
  };
  // Band geometry of the single page (see sitesColumns).
  const auto bandX = [](int day) { return 12 + day*262 + 4; };
  const auto bandY = [](int slot) { return 92 + slot*128 + 3; };

  // Guidance before data: station first, then the empty selection. The page
  // draws its own white header: bold title and rule, no black banner.
  const Pixels noStation = image(frame);
  assert(ink(noStation, 0, 0, 800, 44) > 500);       // bold title present
  assert(ink(noStation, 0, 44, 800, 2) == 1600);     // header rule
  view.stationValid = true;
  const Pixels unselected = image(frame);
  assert(unselected != noStation);
  assert(shows(unselected, 35, 266, 1,
               "WLAN-Einstellungen: unter Fluggel\204nde die Gel\204nde ankreuzen,"));

  // Weather-report page from a fully populated fixture view.
  view.limitsConfigured = true;
  view.radiusKm = 30;
  view.watched = 3;
  view.unknownDirection = 1;
  view.forecastAvailable = true;
  std::tm stamp = {};
  stamp.tm_year = 126;
  stamp.tm_mon = 6;
  stamp.tm_mday = 12;
  stamp.tm_hour = 6;
  view.forecastFetchedAt = timegm(&stamp);
  for (int day = 0; day < 3; ++day) {
    flat::SitesDay& data = view.days[day];
    snprintf(data.date, sizeof(data.date), "2026-07-%02d", 12+day);
    for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) {
      data.slots[slot].valid = true;
      data.slots[slot].hasGust = true;
      data.slots[slot].direction = 180;
      data.slots[slot].speed = 18;
      data.slots[slot].gust = 30;
      data.slots[slot].state = flat::SlotState::Eligible;
    }
  }
  flat::SitesDay& today = view.days[0];
  today.matched = 2;
  today.rowCount = 2;
  today.rows[0] = {"Hangwiese S\u00fcd", 3.4f, 0x0100, flat::SITE_SLOPE, false, 0x7, false, {}};
  today.rows[1] = {"Winde Nord", 12.0f, 0xFFFF, flat::SITE_TOWING, true, 0x1, false, {}};
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) {
    today.rows[0].winds[slot] = today.slots[slot];
    today.rows[1].winds[slot] = today.slots[slot];
  }
  // Tomorrow: one site, no wind data - compass without any arrow.
  view.days[1].rowCount = 1;
  view.days[1].matched = 1;
  view.days[1].rows[0] = {"Nordkante", 5.0f, 0x0001, flat::SITE_SLOPE, false, 0x7, false, {}};
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) {
    view.days[1].slots[slot].valid = false;
    view.days[1].slots[slot].state = flat::SlotState::Missing;
  }
  // Day after tomorrow: gusts over the limit, no rows.
  view.days[2].rowCount = 0;
  view.days[2].matched = 0;
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot)
    view.days[2].slots[slot].state = flat::SlotState::GustHigh;
  findSitesPages();
  assert(sitesCount == 1);  // the single fixed page
  const Pixels full = image(frame);
  assert(full != unselected);
  assert(shows(full, 14, 34, 1, "Wind/Bodenb\224e o. Tages-H\224henwind km/h"));
  today.rows[0].stationFallback = true;
  view.forecastFallback = 1;
  const Pixels fallback = image(frame);
  assert(shows(fallback, 14, 34, 1,
               "Wind/Bodenb\224e o. Tages-H\224henwind km/h | ** Station"));
  today.rows[0].stationFallback = false;
  view.forecastFallback = 0;
  // "*" directly after the name means: this site's forecast is not current.
  today.rows[0].localOld = true;
  view.forecastOld = 1;
  const Pixels old = image(frame);
  assert(shows(old, 14, 34, 1,
               "Wind/Bodenb\224e o. Tages-H\224henwind km/h | * alt"));
  today.rows[1].stationFallback = true;
  view.forecastFallback = 1;
  const Pixels marked = image(frame);
  // The legend ends left of the right-aligned status lines even with the
  // longest counters.
  view.forecastOld = 144;
  view.forecastMissing = 144;
  view.watched = 144;
  assert(ink(image(frame), 392, 26, 14, 16) == 0);
  view.forecastOld = 1;
  view.forecastMissing = 0;
  view.watched = 3;
  assert(shows(marked, 14, 34, 1, "Wind/Bodenb\224e o. Tages-H\224henwind km/h | * alt | "
               "** Station"));
  today.rows[1].stationFallback = false;
  view.forecastFallback = 0;
  today.rows[0].localOld = false;
  view.forecastOld = 0;
  // Both marks only add ink behind the unchanged name; the discreet station
  // mark is much smaller than the star and the two never look alike.
  const auto added = [&](const Pixels& marked) {
    int count = 0, removed = 0;
    for (int y = 92; y < 220; ++y)
      for (int x = 16; x < 262; ++x) {
        const bool before = !(full[y * 100 + x / 8] & (0x80 >> (x % 8)));
        const bool after = !(marked[y * 100 + x / 8] & (0x80 >> (x % 8)));
        count += after && !before;
        removed += before && !after;
      }
    assert(removed == 0);
    return count;
  };
  const int starInk = added(old), stationInk = added(fallback);
  assert(stationInk > starInk);  // station fallback has two stars, stale local data one
  assert(ink(full, 0, 477, 800, 3) == 0);
  assert(ink(full, 0, 462, 11, 18) == 0);
  assert(ink(full, 263, 462, 10, 18) == 0);
  // All nine band boxes with their top borders and header rules exist.
  for (int day = 0; day < 3; ++day)
    for (int slot = 0; slot < 3; ++slot) {
      assert(ink(full, bandX(day), bandY(slot), 242, 1) == 242);          // box top
      assert(ink(full, bandX(day), bandY(slot)+17, 242, 1) == 242);       // header rule
      assert(ink(full, bandX(day), bandY(slot)+121, 242, 1) == 242);
    }
  // Inverted day headers with their local dates (white on black).
  for (int day = 0; day < 3; ++day)
    assert(ink(full, 12 + day*262, 52, 250, 40) > 250*40/2);
  assert(showsInverted(full, 12+125-54, 80, "Sonntag \372 12. Juli"));
  assert(showsInverted(full, 274+125-51, 80, "Montag \372 13. Juli"));
  assert(showsInverted(full, 536+125-57, 80, "Dienstag \372 14. Juli"));
  // Faux-bold band names, plain hour and the compact wind right-aligned.
  assert(showsBold(full, bandX(0)+6, bandY(0)+5, "FR\232H"));
  assert(shows(full, bandX(0)+64, bandY(0)+5, 1, "09:00"));
  assert(showsBold(full, bandX(0)+6, bandY(1)+5, "MITTAG"));
  assert(shows(full, bandX(0)+64, bandY(1)+5, 1, "12:00"));
  assert(showsBold(full, bandX(0)+6, bandY(2)+5, "ABEND"));
  assert(shows(full, bandX(0)+64, bandY(2)+5, 1, "18:00"));
  assert(shows(full, 130, 134, 1, "18/30"));
  {
    char stand[24];
    struct tm local;
    const time_t fetched = view.forecastFetchedAt;
    assert(localtime_r(&fetched, &local));
    strftime(stand, sizeof(stand), "%d.%m. %H:%M", &local);
    char header[64];
    snprintf(header, sizeof(header), "Stand %s | Daten fehlen 0/3", stand);
    assert(shows(full, 786 - int(strlen(header))*6, 26, 1, header));
  }
  // Two large rows (50 px) today: distance directly after the name, then the
  // compass at the right edge; no terrain type, favorite or direction text.
  assert(shows(full, 166, 134, 1, "3,4 km"));
  assert(shows(full, 160, 184, 1, "12,0 km"));
  // Empty band of the third day names the truthful reason.
  assert(shows(full, bandX(2)+6, bandY(0)+26, 1, "Keine passenden Gel\204nde"));
  view.days[2].slots[0].state = flat::SlotState::WindHigh;
  view.days[2].slots[1].state = flat::SlotState::Eligible;
  view.days[2].slots[2].state = flat::SlotState::WindLow;
  const Pixels noSites = image(frame);
  assert(shows(noSites, bandX(2)+6, bandY(0)+26, 1, "Keine passenden Gel\204nde"));
  for (auto& slot : view.days[2].slots) slot.state = flat::SlotState::GustHigh;

  // Wind from the south: the thin arrow sits entirely OUTSIDE the ring on the
  // south side (where the wind comes from) and its tip points inward; the
  // north side above the ring stays empty - no arrow through the sector and
  // no "N" or other cardinal labels around the ring. Compass centre of row 0:
  // (228, 138), r=13, extent 22.
  assert(ink(full, 224, 152, 9, 8) > 0);   // external arrow below the ring
  assert(ink(full, 224, 116, 9, 8) == 0);  // nothing above the ring
  // No wind data (day 2, tomorrow): ring and the N launch sector only, no
  // arrow anywhere around the ring. Compass centre of tomorrow's row: (490, 138).
  assert(ink(full, 486, 126, 9, 6) > 0);    // N sector wedge inside ring top
  assert(ink(full, 481, 114, 19, 10) == 0); // nothing above the ring

  // The arrow uses the exact forecast degree angle, not a snapped 16-way
  // bearing: 62 and 73 degrees share the sector text "ONO" but render at
  // different angles.
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) today.rows[0].winds[slot].direction = 62;
  const Pixels at62 = image(frame);
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) today.rows[0].winds[slot].direction = 73;
  const Pixels at73 = image(frame);
  assert(shows(at62, 130, 134, 1, "18/30"));
  assert(shows(at73, 130, 134, 1, "18/30"));
  assert(!sameArea(at62, at73, 204, 114, 48, 48));  // arrow moved with the degrees
  for (int slot = 0; slot < flat::SITES_SLOTS; ++slot) today.rows[0].winds[slot].direction = 180;

  // A long UTF-8 name is ellipsized glyph-aware inside its row: the distance
  // stays intact and nothing bleeds into the compass or the column border.
  strcpy(today.rows[0].name, "\u00dcbungshang M\u00fcllerwiese-S\u00fcdost am G\u00e4nseh\u00fcgel");
  const Pixels longName = image(frame);
  assert(!sameArea(full, longName, 22, 120, 140, 20));  // name area changed
  assert(shows(longName, 166, 134, 1, "3,4 km"));       // distance kept complete
  assert(ink(longName, 262, 96, 2, 120) == 0);          // gap to next column clean
  strcpy(today.rows[0].name, "Hangwiese S\u00fcd");

  // Unconfigured limits and a stale forecast each say so instead of matching.
  view.limitsConfigured = false;
  assert(shows(image(frame), bandX(2)+6, bandY(0)+26, 1, "Windgrenzen einstellen (WLAN:"));
  view.limitsConfigured = true;
  view.forecastStale = true;
  assert(shows(image(frame), bandX(2)+6, bandY(0)+26, 1, "Prognose veraltet - keine Auswertung"));
  view.forecastStale = false;

  // Three matches in one band: the grid shrinks to 34-px rows and shows all
  // three (bold names kept), while the other bands and columns stay intact.
  today.rowCount = 3;
  today.matched = 3;
  today.rows[0] = {"Hangwiese S\u00fcd", 3.4f, 0x0100, flat::SITE_SLOPE, false, 0x2, false, {}};
  today.rows[1] = {"Winde Nord", 12.0f, 0xFFFF, flat::SITE_TOWING, true, 0x2, false, {}};
  today.rows[2] = {"Felskante Ost", 15.5f, 0x0010, flat::SITE_SLOPE, false, 0x2, false, {}};
  for (int i = 0; i < 3; ++i) today.rows[i].winds[1] = today.slots[1];
  findSitesPages();
  assert(sitesCount == 1);
  const Pixels three = image(frame);
  // MITTAG band of today: three distances at the 34-px grid (cy = 258/292/326,
  // compass centre x 234, extent 16).
  assert(shows(three, 234-16-4-36, 254, 1, "3,4 km"));
  assert(shows(three, 234-16-4-42, 288, 1, "12,0 km"));
  assert(shows(three, 234-16-4-42, 322, 1, "15,5 km"));
  // FRÜH and ABEND of today hold no match: truthful reason, not stale rows.
  assert(shows(three, bandX(0)+6, bandY(0)+26, 1, "Keine passenden Gel\204nde"));
  // Other columns unaffected: tomorrow still shows its site message rows.
  assert(ink(three, bandX(1), bandY(0), 242, 122) > 200);

  // Four matches: the densest legible grid (25-px rows, small name font) shows
  // all four in one band; nothing clips or overlaps the box borders.
  today.rowCount = 4;
  today.matched = 4;
  for (int i = 0; i < 4; ++i) {
    snprintf(today.rows[i].name, sizeof(today.rows[i].name), "Gel\303\244nde %d", i + 1);
    today.rows[i].km = float(i) + 0.5f;
    today.rows[i].directions = 0x0010;  // O
    today.rows[i].kind = flat::SITE_SLOPE;
    today.rows[i].favorite = false;
    today.rows[i].slots = 0x2;  // MITTAG only
    today.rows[i].winds[1] = today.slots[1];
  }
  findSitesPages();
  assert(sitesCount == 1);
  const Pixels four = image(frame);
  for (int i = 0; i < 4; ++i) {
    char name[16], km[16];
    snprintf(name, sizeof(name), "Gel\204nde %d", i + 1);
    snprintf(km, sizeof(km), "%d,5 km", i);
    const int cy = bandY(1) + 18 + 12 + 25*i;
    assert(shows(four, bandX(0)+6, cy-4, 1, name));      // small-font name
    assert(shows(four, 238-12-4-36, cy-4, 1, km));       // distance kept
    assert(ink(four, 238-7, cy-7, 15, 15) > 10);         // compass ring present
  }
  // No "+N" hint: everything fits. Header wind text sits at its plain place.
  assert(shows(four, 238-12-4-36-6-30, bandY(1)+18+12-4, 1, "18/30"));
  // Rows stay inside the box: bottom border intact, nothing right of the box.
  assert(ink(four, bandX(0), bandY(1)+121, 242, 1) == 242);
  assert(ink(four, bandX(0)+242, bandY(1)+18, 3, 103) == 0);

  for (int i = 0; i < 4; ++i) {
    today.rows[i].slots = 0x4;
    today.rows[i].winds[2] = today.slots[2];
  }
  const Pixels bottomBand = image(frame);
  assert(shows(bottomBand, 14, 34, 1, "Wind/Bodenb\224e o. Tages-H\224henwind km/h"));
  assert(shows(bottomBand, bandX(0)+6, bandY(2)+18+12+25*3-4, 1, "Gel\204nde 4"));

  // Overflow: eight matches in one band still keep the SINGLE page. Only the
  // four nearest sites are shown, "+4" names the hidden remainder and the
  // other day columns remain visible - no extra day or part pages exist.
  today.rowCount = 13;
  today.matched = 13;
  for (int i = 0; i < 13; ++i) {
    snprintf(today.rows[i].name, sizeof(today.rows[i].name), "Gel\303\244nde %d", i + 1);
    today.rows[i].km = float(i) + 0.5f;
    today.rows[i].directions = 0x0010;  // O
    today.rows[i].kind = flat::SITE_SLOPE;
    today.rows[i].favorite = false;
    today.rows[i].slots = 0x1;  // FRUEH only
    today.rows[i].winds[0] = today.slots[0];
  }
  findSitesPages();
  assert(sitesCount == 4);
  const Pixels crowded = image(frame);
  assert(shows(crowded, 14, 34, 1, "Wind/Bodenb\224e o. Tages-H\224henwind km/h"));
  for (int i = 0; i < 12; ++i) {
    char name[16];
    snprintf(name, sizeof(name), "Gel\204nde %d", i + 1);
    assert(shows(crowded, bandX(0)+6, bandY(0) + 18 + 14 + 29*i - 4, 1, name));
  }
  frame.manualPage = sitesIdx[1];
  const Pixels continuation = image(frame);
  assert(shows(continuation, bandX(0)+6, bandY(0)+18+14-4, 1, "Gel\204nde 13"));
  frame.manualPage = sitesIdx[2];
  assert(image(frame) != continuation);
  frame.manualPage = sitesIdx[0];

  if (examples) {
    std::ofstream overview(std::string(examples)+"/bedienung-fluggelaende.pbm",
                           std::ios::binary);
    overview << "P4\n800 480\n";
    for (uint8_t byte : crowded) overview.put(static_cast<char>(~byte));
    assert(overview.good());
    std::ofstream marks(std::string(examples)+"/fluggelaende-markierungen.pbm",
                        std::ios::binary);
    marks << "P4\n800 480\n";
    for (uint8_t byte : marked) marks.put(static_cast<char>(~byte));
    assert(marks.good());
    std::ofstream calm(std::string(examples)+"/bedienung-fluggelaende-wenig.pbm",
                       std::ios::binary);
    calm << "P4\n800 480\n";
    for (uint8_t byte : full) calm.put(static_cast<char>(~byte));
    assert(calm.good());
    const char* names[] = {"Sonnenhang", "Talblick", "Bergwiese", "Westhang"};
    for (flat::SitesDay& day : view.days) {
      day.matched = day.rowCount = 4;
      for (int i = 0; i < 4; ++i) {
        snprintf(day.rows[i].name, sizeof(day.rows[i].name), "%s", names[i]);
        day.rows[i].km = 4.2f + i * 5.3f;
        day.rows[i].directions = 0x0110;
        day.rows[i].kind = flat::SITE_SLOPE;
        day.rows[i].slots = 0x7;
      }
      for (flat::SitesSlot& slot : day.slots) {
        slot.valid = slot.hasGust = true;
        slot.direction = 180;
        slot.speed = 18;
        slot.gust = 30;
        slot.state = flat::SlotState::Eligible;
      }
    }
    const Pixels maximal = image(frame);
    for (int day = 0; day < 3; ++day)
      for (int slot = 0; slot < 3; ++slot)
        for (int i = 0; i < 4; ++i)
          assert(shows(maximal, bandX(day)+6, bandY(slot)+18+12+25*i-4, 1, names[i]));
    std::ofstream maximum(std::string(examples)+"/fluggelaende-maximal.pbm",
                          std::ios::binary);
    maximum << "P4\n800 480\n";
    for (uint8_t byte : maximal) maximum.put(static_cast<char>(~byte));
    assert(maximum.good());
  }
}

static void checkRoseRender(const char* examples) {
  flat::Snapshot frame;
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  frame.sites.enabled = true;
  frame.sites.stationValid = true;
  frame.sites.roseCount = 3;
  frame.sites.rose[0] = {"Nordkante", 24, 0xC001, flat::SITE_SLOPE, false, 0, false, {}};
  frame.sites.rose[1] = {"Sonnenhang", 21, 0x0004, flat::SITE_SLOPE, false, 0, false, {}};
  frame.sites.rose[2] = {"Ohne Richtung", 12, 0, flat::SITE_SLOPE, false, 0, false, {}};
  frame.manualPage = 0;
  const int pages = flat::displayPage(frame).pages;
  int rose = -1;
  for (int i = 0; i < pages; ++i) {
    frame.manualPage = i;
    const auto page = flat::displayPage(frame);
    if (page.kind == flat::DisplayPageKind::Rose) { rose = i; break; }
  }
  assert(rose >= 0);
  const Pixels first = image(frame);
  frame.sites.rose[0].directions = 0x0001;
  assert(image(frame) != first);
  frame.sites.rose[0].directions = 0xC001;
  frame.sites.rose[0].km = 12;
  assert(image(frame) != first);
  frame.sites.rose[0].km = 24;
  frame.sites.rose[0].favorite = true;
  frame.sites.rose[0].km = 45;
  const Pixels outside = image(frame);
  frame.sites.rose[0].km = 75;
  const Pixels farther = image(frame);
  assert(sameArea(outside, farther, 267, 129, 266, 268));  // fixed outer rim, no rescaling
  assert(!sameArea(outside, farther, 4, 82, 228, 358));  // actual distance in the label
  frame.sites.rose[0].favorite = false;
  frame.sites.rose[0].km = 24;
  frame.manualPage = rose + 1;  // the compass group image follows its only page
  assert(flat::displayPage(frame).kind == flat::DisplayPageKind::CompassIntro);
  frame.manualPage = rose;
  frame.sites.roseCount = flat::SITES_MAX_ACTIVE;
  for (int i = 3; i < flat::SITES_MAX_ACTIVE; ++i) {
    frame.sites.rose[i] = frame.sites.rose[0];
    frame.sites.rose[i].directions = 1u << (i % 16);
  }
  assert(image(frame) != first);
  if (examples) {
    std::ofstream output(std::string(examples) + "/windrose.pbm", std::ios::binary);
    output << "P4\n800 480\n";
    for (uint8_t byte : first) output.put(static_cast<char>(~byte));
    assert(output.good());
  }
}

static void checkSiteHourlyRender(const char* examples) {
  flat::Snapshot frame;
  strcpy(frame.station, "BEISPIEL");
  frame.config.widgets.forecast = false;
  frame.config.widgets.hiddenPages = flat::HIDE_CLOUDS | flat::HIDE_SITES_INTRO |
      flat::HIDE_SITES_ROSE;
  frame.sites.enabled = frame.sites.stationValid = true;
  frame.sites.watched = 1;
  auto& day = frame.sites.days[0];
  day.rowCount = day.matched = 1;
  strcpy(day.rows[0].name, "Testgel\u00e4nde");
  day.rows[0].slots = 1;
  auto& detail = frame.sites.hourly[0];
  strcpy(detail.forecast.date, "2026-12-13");
  detail.latE6 = 47123456;
  detail.lonE6 = 11654321;
  detail.elevationM = 400;
  detail.fetchedAt = 1797163200;
  // Example WMO codes 09-20 h; the sun has set from 17 h in mid-December.
  const int8_t codes[flat::SITE_FORECAST_HOURS] = {0, 1, 2, 2, 3, 3, 61, 80, 3, 2, 1, 0};
  for (int i = 0; i < flat::SITE_FORECAST_HOURS; ++i) {
    auto& hour = detail.forecast.hours[i];
    hour.weatherCode = codes[i];
    hour.night = i >= 8;
    hour.wind.valid = true;
    hour.wind.speed = 12+5*sinf(i*0.4f);
    hour.wind.gust = hour.wind.speed+10+4*cosf(i*0.5f);
    hour.wind.direction = 240+i*5;
    hour.source = i < 6 ? flat::ForecastSource::IconD2 : flat::ForecastSource::IconEU;
    for (int level = 0; level < flat::FORECAST_PROFILE_LEVELS; ++level) {
      auto& wind = hour.profile[level];
      wind.valid = true;
      wind.speed = 20+level*10+6*sinf(i*0.5f+level);
      wind.direction = 250+i*5+level*15;
      hour.profileSource[level] = flat::ForecastSource::IconD2;
    }
  }
  frame.manualPage = 0;
  const int pages = flat::displayPage(frame).pages;
  bool found = false;
  for (int page = 0; page < pages; ++page) {
    frame.manualPage = page;
    const auto selected = flat::displayPage(frame);
    if (selected.kind == flat::DisplayPageKind::Sites && selected.sites == 1) {
      found = true;
      break;
    }
  }
  assert(found);
  const Pixels original = image(frame);
  assert(ink(original, 13, 5, 490, 30) > 500);
  assert(showsCentredTitle(original, 121, 267, "09"));
  assert(showsCentredTitle(original, 759, 267, "20"));
  assert(ink(original, 53, 57, 90, 22) > 100);
  assert(ink(original, 543, 57, 99, 22) > 100);
  assert(shows(original, 78, 449, 1, "0"));
  assert(shows(original, 54, 438, 1, "400 m"));
  {
    // One weather symbol per hour column, between the legend and the curves.
    const auto cell = [](int hour) { return 92+hour*58; };
    for (int hour = 0; hour < flat::SITE_FORECAST_HOURS; ++hour)
      assert(ink(original, cell(hour), 80, 58, 44) > 40);
    auto& sample = detail.forecast.hours[5];
    sample.weatherCode = 95;
    const Pixels thunder = image(frame);
    assert(!sameArea(original, thunder, cell(5), 80, 58, 44));
    assert(sameArea(original, thunder, 0, 0, cell(5), 480));
    assert(sameArea(original, thunder, cell(6), 0, 800-cell(6), 480));
    assert(sameArea(original, thunder, 0, 127, 800, 353));  // wind curves and arrows kept
    sample.weatherCode = -1;  // not delivered: the report's "?" instead of a guessed symbol
    const Pixels unknown = image(frame);
    assert(shows(unknown, cell(5)+24, 94, 2, "?"));
    assert(ink(unknown, cell(5), 80, 58, 44) == ink(unknown, cell(5)+24, 94, 12, 16));
    sample.weatherCode = 3;
    sample.night = true;  // overcast looks the same by day and night
    assert(image(frame) == original);
    sample.night = false;
    auto& morning = detail.forecast.hours[0];
    morning.night = true;  // clear sky: moon instead of sun
    const Pixels moon = image(frame);
    assert(!sameArea(original, moon, cell(0), 80, 58, 44));
    assert(sameArea(original, moon, cell(1), 0, 800-cell(1), 480));
    morning.night = false;
    assert(image(frame) == original);
  }
  if (examples) {
    const auto save = [examples](const char* name, const Pixels& pixels) {
      std::ofstream output(std::string(examples)+"/"+name, std::ios::binary);
      output << "P4\n800 480\n";
      for (uint8_t pixel : pixels) output.put(char(~pixel));
    };
    save("fluggelaende-stunden.pbm", original);
    detail.elevationM = 550;
    save("fluggelaende-stunden-boden550.pbm", image(frame));
    detail.elevationM = 400;
  }
  auto& at1500 = detail.forecast.hours[5].profile[2];
  const float originalDirection = at1500.direction;
  at1500.direction = 0;
  const Pixels turned1500 = image(frame);
  assert(sameArea(original, turned1500, 92, 127, 697, 115));
  assert(!sameArea(original, turned1500, 401, 328, 21, 21));
  at1500.direction = originalDirection;
  const float originalSpeed = at1500.speed;
  at1500.speed += 3;
  assert(!sameArea(original, image(frame), 92, 127, 697, 115));
  at1500.speed = originalSpeed;
  detail.forecast.hours[5].wind.speed += 5;
  const Pixels changed = image(frame);
  assert(!sameArea(original, changed, 92, 127, 697, 115));
  assert(sameArea(original, changed, 92, 280, 697, 180));
  detail.forecast.hours[5].wind.direction = 90;
  assert(!sameArea(changed, image(frame), 389, 413, 21, 21));
  detail.forecast.hours[5].wind.valid = false;
  for (auto& hour : detail.forecast.hours)
    for (auto& level : hour.profile) level.valid = false;
  const Pixels missing = image(frame);
  assert(shows(missing, 396, 419, 1, "-"));
  checkBackground(frame);
  for (auto& hour : detail.forecast.hours) {
    hour.wind.valid = true;
    hour.wind.speed = 10;
    hour.wind.gust = 60;
  }
  const Pixels band = image(frame);
  assert(ink(band, 130, 172, 20, 8) == 10);  // exactly 1/16 grey, no dark fill
  for (auto& hour : detail.forecast.hours) {
    hour.profile[0].valid = true;
    hour.profile[0].speed = 25;
  }
  assert(ink(image(frame), 130, 193, 20, 1) > ink(band, 130, 193, 20, 1));
  detail.elevationM = 500;
  const Pixels at500 = image(frame);
  assert(shows(at500, 54, 430, 1, "500 m"));
  for (auto& hour : detail.forecast.hours) {
    hour.profile[0].speed = 500;
    hour.profile[0].direction = 180;
  }
  assert(image(frame) == at500);  // a 500 m layer at terrain level is not a separate wind
  detail.elevationM = 550;
  const Pixels at550 = image(frame);
  assert(shows(at550, 54, 426, 1, "550 m"));
  assert(ink(at550, 130, 434, 20, 10) >= 20);  // below the 550 m surface is hatched
  assert(ink(at550, 142, 400, 6, 8) == 0);  // above surface, between arrow columns
  for (auto& hour : detail.forecast.hours) hour.profile[0].speed = 1;
  assert(image(frame) == at550);  // 500 m lies below the terrain's ground
  detail.elevationM = 2000;
  const Pixels at2000 = image(frame);
  assert(shows(at2000, 48, 314, 1, "2000 m"));
  for (auto& hour : detail.forecast.hours)
    for (auto& level : hour.profile) level.speed = 500;
  assert(image(frame) == at2000);
  frame.notice.visible = true;
  strcpy(frame.notice.text, "Testnachricht");
  assert(image(frame) != missing);
}

int main(int argc, char** argv) {
  checkSiteHourlyRender(argc > 1 ? argv[1] : nullptr);
  checkGroupLabels(argc > 1 ? argv[1] : nullptr);
  checkRefreshSignature();
  checkDhvPages(argc > 1 ? argv[1] : nullptr);
  checkSitesRender(argc > 1 ? argv[1] : nullptr);
  checkRoseRender(argc > 1 ? argv[1] : nullptr);
  checkPageBackground();
  checkReceptionHeaders();
  {
    flat::Snapshot clock;
    clock.config.widgets.forecast = false;
    clock.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    clock.config.widgets.clock = true;
    clock.elapsedMs = 30000;  // the clock follows the reception image
    assert(flat::displayPage(clock).kind == flat::DisplayPageKind::Clock);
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
    snapshot.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    // The station overview is in no rotation; only the 10 s press shows it.
    snapshot.manualPage = 2;
    assert(flat::displayPage(snapshot).kind != flat::DisplayPageKind::Status);
    snapshot.statusPage = true;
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
    snapshot.statusPage = false;
    const Pixels automatic = image(snapshot);
    snapshot.status.weatherStations = 10;
    assert(image(snapshot) == automatic);
  }
  {
    flat::Snapshot ogn;
    ogn.config.widgets.forecast = false;
    ogn.config.widgets.hiddenPages |= flat::HIDE_CLOUDS;
    ogn.now = 1728043230;
    ogn.elapsedMs = 30000;  // with reception: the OGN page after the group image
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
    {
      std::array<uint8_t, flat::MAP_STRIDE*flat::MAP_HEIGHT> map = {};
      ogn.ogn[0].lat = 50;
      ogn.ogn[0].lon = 8;
      ogn.map.pixels = map.data();
      ogn.map.view = flat::favoriteMap(50, 8);
      const Pixels marker = image(ogn);
      const auto point = flat::mapPixel(ogn.map.view, 50, 8);
      const int mx = 14+int(std::lround(point.x)), my = 94+int(std::lround(point.y));
      flat::MapPlaces places;
      places.count = 1;
      places.items[0].x = int16_t(std::lround(point.x));
      places.items[0].y = int16_t(std::lround(point.y));
      strcpy(places.items[0].name, "Ort unter Pilot");
      ogn.map.places = &places;
      strcpy(ogn.map.error, "Letzter Kartenstand");
      map.fill(0xff); // dark, dense roads must never swallow the pilot or its number
      const Pixels dense = image(ogn);
      assert(sameArea(marker, dense, mx-10, my-10, 21, 21));
      const auto white = [&](int px, int py) {
        return (dense[py*100+px/8] & (0x80 >> (px & 7))) != 0;
      };
      assert(white(mx+11, my+3)); // white halo separates the solid black badge
      assert(!white(mx+7, my+3));
      int numberInk = 0;
      for (int dy = -4; dy < 4; ++dy)
        for (int dx = -3; dx < 3; ++dx) numberInk += white(mx+dx, my+dy);
      assert(numberInk >= 5 && numberInk < 30); // readable white number on black
      checkBackground(ogn);
      ogn.config.ogn[1] = ogn.config.ogn[0];
      strcpy(ogn.config.ogn[1].callsign, "FLRDEF456");
      ogn.ogn[1] = ogn.ogn[0];
      flat::collectOgnFavorites(ogn);
      for (bool reverse : {false, true}) {
        ogn.ognOrder[0] = reverse ? 1 : 0;
        ogn.ognOrder[1] = reverse ? 0 : 1;
        for (int selected : {0, 1}) {
          ogn.ognFavorite = selected;
          const Pixels overlap = image(ogn);
          ogn.ogn[1-selected].lon += 0.02;
          const Pixels alone = image(ogn);
          assert(sameArea(overlap, alone, mx-14, my-14, 29, 29));
          ogn.ogn[1-selected].lon -= 0.02;
        }
      }
      ogn.config.ogn[1].enabled = false;
      ogn.ognFavorite = -1;
      flat::collectOgnFavorites(ogn);
      ogn.map.places = nullptr;
      ogn.map.error[0] = '\0';
      map.fill(0);
      ogn.ogn[0].lon += 0.01;
      const Pixels moved = image(ogn);
      assert(!sameArea(marker, moved, 20, 120, 330, 290));
      ogn.ogn[0].available = false;
      const Pixels hidden = image(ogn);
      ogn.ogn[0].lon += 0.01;
      assert(sameArea(hidden, image(ogn), 20, 120, 330, 290));
      ogn.ogn[0].available = true;
      ogn.map = flat::MapImage();
    }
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
  assert(config.version == 8 && config.enabled &&
         config.background == flat::DisplayBackground::White);
  assert(config.widgets.forecastView == flat::ForecastView::Periods);
  assert(!strcmp(config.title, legacy.title));
  assert(!memcmp(config.favorites, legacy.favorites, sizeof(config.favorites)));
  assert(config.protocols == 5 && config.targetTypes == 3 && config.favoritesOnly);
  assert(!config.radarWeather);
  assert(!memcmp(config.widgets.slots, legacy.widgets.slots, sizeof(config.widgets.slots)));
  assert(config.widgets.intervalSeconds == 60 && config.widgets.radarSlot == 12);
  assert(config.widgets.grid && !config.widgets.forecast);
  assert(config.widgets.hiddenPages == flat::HIDE_CLOUDS);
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
    assert(migrated.version == 8 && migrated.background == mode);
    assert(!migrated.widgets.clock);
    assert(migrated.widgets.hiddenPages == flat::HIDE_CLOUDS);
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
  assert(restored.version == 8 && restored.widgets.clock && restored.ogn[0].enabled &&
         !strcmp(restored.ogn[0].callsign, "FNTABC123"));
  config.widgets.hiddenPages |= flat::HIDE_SITES_INTRO | flat::HIDE_DHV_INTRO;
  assert(loadConfig(&config, sizeof(config)).widgets.hiddenPages ==
         (flat::HIDE_CLOUDS | flat::HIDE_SITES_INTRO | flat::HIDE_DHV_INTRO));
  config.version = 6;
  const auto migratedV6 = loadConfig(&config, sizeof(config));
  assert(migratedV6.version == 8 && !migratedV6.widgets.clock);
  assert(migratedV6.ogn[0].enabled && migratedV6.widgets.slots[11].station == 47800);
  config.version = 7;
  config.widgets.hiddenPages = 255;  // old tail padding may contain arbitrary data
  const auto migratedV7 = loadConfig(&config, sizeof(config));
  assert(migratedV7.version == 8 && migratedV7.widgets.hiddenPages == flat::HIDE_CLOUDS);
  config.widgets.forecast = true;
  assert(loadConfig(&config, sizeof(config)).widgets.hiddenPages == 0);
  LegacyDisplayConfigV2 v2 = {};
  v2.version = 2;
  strcpy(v2.title, "Alt");
  assert(!strcmp(loadConfig(&v2, sizeof(v2)).title, "Alt"));
  LegacyDisplayConfig v1 = {};
  v1.version = 1;
  strcpy(v1.favorites[0].label, "Alt");
  assert(!strcmp(loadConfig(&v1, sizeof(v1)).favorites[0].label, "Alt"));
  flat::Snapshot snapshot;
  // Automatic rotation: reception image, weather image, forecast, clouds.
  snapshot.elapsedMs = 60000;
  assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Forecast);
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
    // Without reception there is no radar page; the first page is the group image.
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::ReceptionIntro);
    const Pixels emptyRadar = image(manual);
    assert(emptyRadar != image(snapshot));
    manual.targetCount = 1;
    strcpy(manual.targets[0].id, "ABC123");
    manual.targets[0].lat = manual.lat;
    manual.targets[0].lon = manual.lon;
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Radar);
    const Pixels occupiedRadar = image(manual);
    assert(occupiedRadar != emptyRadar);
    flat::Snapshot automatic = manual;
    automatic.manualPage = -1;
    automatic.elapsedMs = 30000;  // reception round: group image, then the radar
    assert(image(automatic) == occupiedRadar);
    manual.manualPage = 3;  // radar, reception image, weather image, forecast
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Forecast);
    const Pixels forecastWithReception = image(manual);
    assert(forecastWithReception != occupiedRadar);
    manual.targetCount = 0;
    manual.manualPage = 2;  // the radar page has gone: reception image, weather image, forecast
    assert(flat::displayPage(manual).kind == flat::DisplayPageKind::Forecast);
    assert(sameArea(image(manual), forecastWithReception, 0, 54, 800, 410));
    manual.elapsedMs = 120000;
    assert(sameArea(image(manual), forecastWithReception, 0, 54, 800, 410));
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
    snapshot.elapsedMs = 90000;
    assert(flat::displayPage(snapshot).kind == flat::DisplayPageKind::Clouds);
    const Pixels original = image(snapshot);
    for (int row = 0; row < 3; ++row)
      for (int y = 240+row*60; y < 260+row*60; ++y)
        for (int x = 18; x < 162; ++x)
          assert(original[y*100+x/8] & (0x80 >> (x%8)));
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
    snapshot.elapsedMs += 120000;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 1);
    snapshot.forecast.utcOffset = -3600;
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
    snapshot.forecast.utcOffset = 0;
    snapshot.now += 12*3600;
    flat::rollForecast(snapshot.forecast, snapshot.now);
    assert(flat::cloudForecastDay(snapshot.forecast, snapshot.now) == 0);
  }
  snapshot.elapsedMs = 60000;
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
