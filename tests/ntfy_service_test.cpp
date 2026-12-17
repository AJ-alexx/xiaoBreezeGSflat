// Host test for the ntfy service: topic protection check, publishing with
// backpressure and the complete command flows, against a simulated server.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <map>

#include "ntfy_service.h"

using namespace flat;

namespace {
const int64_t EPOCH = 1700031600;

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

HttpReply reply(int status, const char* body = "") {
  HttpReply value;
  value.transport = status > 0;
  value.status = status;
  value.body = body;
  return value;
}
const HttpReply NONE = reply(0);
const char* OK_BODY = "{\"success\":true}\n";

// A scripted ntfy server. Records every request.
struct Server : NtfyIo {
  struct Request { std::string method, url, token, body; };
  std::vector<Request> requests;
  HttpReply anonymousAuth = reply(403), anonymousRead = reply(403), tokenAuth = reply(200, OK_BODY);
  std::vector<HttpReply> postScript;  // answers of the next posts; afterwards 200
  uint64_t clock = 100000;
  uint64_t waited = 0;
  bool alive = true;
  int cancelAfterPosts = -1;

  HttpReply get(const std::string& url, const std::string& token) override {
    requests.push_back({"GET", url, token, ""});
    const bool auth = url.size() >= 5 && url.compare(url.size()-5, 5, "/auth") == 0;
    if (!token.empty()) return auth ? tokenAuth : reply(200, "");
    return auth ? anonymousAuth : anonymousRead;
  }
  HttpReply post(const std::string& url, const std::string& token, const std::string& json) override {
    requests.push_back({"POST", url, token, json});
    if (cancelAfterPosts >= 0 && posts() > cancelAfterPosts) alive = false;
    if (postScript.empty()) return reply(200, "{}");
    const HttpReply next = postScript.front();
    postScript.erase(postScript.begin());
    return next;
  }
  uint64_t nowMs() override { return clock; }
  int64_t epoch() override { return EPOCH + int64_t(clock/1000); }
  void wait(uint32_t ms) override { clock += ms; waited += ms; }
  bool active() override { return alive; }

  int posts() const {
    int count = 0;
    for (const Request& request : requests) count += request.method == "POST";
    return count;
  }
  int gets() const { return int(requests.size()) - posts(); }
  std::string posted() const {
    std::string all;
    for (const Request& request : requests) if (request.method == "POST") all += request.body + "\n";
    return all;
  }
};

const NtfyTarget TARGET = {"https://ntfy.example", "mein-thema", "tk_secret"};

struct Station : NtfyData {
  std::vector<std::string> today, tomorrow;
  bool available = true;
  FavoriteSightings seen;
  std::string lastStatus;
  bool sitesBlocks(int day, std::vector<std::string>& blocks) override {
    blocks = day ? tomorrow : today;
    return available;
  }
  void sightings(FavoriteSightings& output) override { output = seen; }
  void status(const char* text) override { lastStatus = text; }
  void show(uint64_t nowMs, bool visible, uint8_t state = FAVORITE_STATE_FLYING) {
    seen = FavoriteSightings();
    seen.capturedMs = nowMs;
    seen.capturedAt = EPOCH;
    FavoriteSighting& slot = seen.slots[0];
    slot.configured = true;
    slot.identity = 1;
    snprintf(slot.name, sizeof(slot.name), "Anna");
    slot.visible = visible;
    slot.state = state;
    slot.lat = 47.12345;
    slot.lon = 11.54321;
  }
};

std::vector<NtfyCommand> command(NoticeCommand kind, int64_t sent = EPOCH + 100) {
  NtfyCommand value;
  value.command = kind;
  value.sent = sent;
  return {value};
}

// Which answers of the server count as "nobody reads this without a login".
void testClassification() {
  const HttpReply good = reply(200, OK_BODY);
  assert(classifyTopicProtection(reply(403), reply(403), good, true) == TopicProtection::Protected);
  assert(classifyTopicProtection(reply(401), reply(403), good, true) == TopicProtection::Protected);
  assert(classifyTopicProtection(reply(403), reply(401), reply(200, "{ \"success\" : true }"), true) ==
         TopicProtection::Protected);
  // Any anonymous 2xx on either route: public, whatever else is answered.
  for (int status : {200, 201, 204, 299}) {
    assert(classifyTopicProtection(reply(status), reply(403), good, true) == TopicProtection::Public);
    assert(classifyTopicProtection(reply(403), reply(status), good, true) == TopicProtection::Public);
    assert(classifyTopicProtection(reply(status), NONE, NONE, false) == TopicProtection::Public);
  }
  // A refusal of one route alone proves nothing.
  for (int other : {0, 100, 300, 301, 302, 307, 308, 400, 404, 405, 408, 409, 410, 418, 429,
                    451, 500, 502, 503, 504, 599}) {
    assert(classifyTopicProtection(reply(403), reply(other), good, true) == TopicProtection::Unverified);
    assert(classifyTopicProtection(reply(other), reply(403), good, true) == TopicProtection::Unverified);
    assert(classifyTopicProtection(reply(other), reply(other), good, true) == TopicProtection::Unverified);
    // The token must be accepted by the same access control.
    assert(classifyTopicProtection(reply(403), reply(403), reply(other, OK_BODY), true) ==
           TopicProtection::Unverified);
  }
  assert(classifyTopicProtection(reply(403), reply(403), reply(401), true) == TopicProtection::Unverified);
  assert(classifyTopicProtection(reply(403), reply(403), reply(403), true) == TopicProtection::Unverified);
  // 200 for the token without ntfy's answer (proxy page, empty, malformed, "false").
  for (const char* body : {"", "<html>Login</html>", "{\"success\":false}", "{\"success\":tru",
                           "success", "{}", "true"})
    assert(classifyTopicProtection(reply(403), reply(403), reply(200, body), true) ==
           TopicProtection::Unverified);
  assert(classifyTopicProtection(reply(403), reply(403), reply(204, OK_BODY), true) ==
         TopicProtection::Unverified);
  // Without a stored token nothing is ever protected.
  assert(classifyTopicProtection(reply(403), reply(403), good, false) == TopicProtection::Unverified);
  // No answer at all.
  assert(classifyTopicProtection(NONE, NONE, NONE, true) == TopicProtection::Unverified);
  assert(classifyTopicProtection(reply(403), reply(403), NONE, true) == TopicProtection::Unverified);
}

void testProbe() {
  Server server;
  assert(probeTopicProtection(server, TARGET) == TopicProtection::Protected);
  assert(server.requests.size() == 3);
  // The two anonymous requests carry no token and ask the auth and the read route.
  assert(server.requests[0].url == "https://ntfy.example/mein-thema/auth" && server.requests[0].token.empty());
  assert(server.requests[1].url.find("https://ntfy.example/mein-thema/json?poll=1&since=17000") == 0);
  assert(server.requests[1].token.empty());
  assert(server.requests[2].url == "https://ntfy.example/mein-thema/auth" &&
         server.requests[2].token == "tk_secret");

  // Open topic: found with the first request, the token is never sent for it.
  Server open;
  open.anonymousAuth = open.anonymousRead = reply(200, OK_BODY);
  assert(probeTopicProtection(open, TARGET) == TopicProtection::Public && open.requests.size() == 1);
  // The auth route is blocked by something, the read route is open: public.
  Server proxied;
  proxied.anonymousRead = reply(200, "");
  assert(probeTopicProtection(proxied, TARGET) == TopicProtection::Public);
  // Network failure, proxy errors, redirects, rate limit.
  for (int status : {0, 301, 302, 404, 429, 500, 502, 503}) {
    Server broken;
    broken.anonymousAuth = reply(status);
    assert(probeTopicProtection(broken, TARGET) == TopicProtection::Unverified);
    Server half;
    half.anonymousRead = reply(status);
    assert(probeTopicProtection(half, TARGET) == TopicProtection::Unverified);
    assert(half.requests.size() == 2);  // the token is not sent after an unclear answer
    Server token;
    token.tokenAuth = reply(status, OK_BODY);
    assert(probeTopicProtection(token, TARGET) == TopicProtection::Unverified);
  }
  // No token stored: never protected, and nothing but anonymous requests.
  Server noToken;
  NtfyTarget bare = TARGET;
  bare.token.clear();
  assert(probeTopicProtection(noToken, bare) == TopicProtection::Unverified);
  for (const Server::Request& request : noToken.requests) assert(request.token.empty());
}

void testPublish() {
  // Body: valid JSON with escaped text, UTF-8 unchanged, tagged as own answer.
  const std::string body = ntfyPublishBody("thema", "Bodenstation: Fluggel\xC3\xA4nde heute",
                                           "Zeile \"1\"\nB\xC3\xB6" "en \\ \t \x01 \xE2\x9B\x85");
  assert(body == "{\"topic\":\"thema\",\"title\":\"Bodenstation: Fluggel\xC3\xA4nde heute\","
                 "\"message\":\"Zeile \\\"1\\\"\\nB\xC3\xB6" "en \\\\ \\t \\u0001 \xE2\x9B\x85\","
                 "\"tags\":[\"breezegs-reply\"]}");

  Server server;
  int http = 0;
  assert(ntfyPublish(server, TARGET, "T", "Hallo", &http) == NtfySend::Sent && http == 200);
  assert(server.posts() == 1 && server.requests[0].url == "https://ntfy.example/" &&
         server.requests[0].token == "tk_secret" && server.waited == 0);

  // Rate limit: waits and repeats until the server accepts.
  Server limited;
  limited.postScript = {reply(429), reply(429), reply(429)};
  assert(ntfyPublish(limited, TARGET, "T", "Hallo") == NtfySend::Sent);
  assert(limited.posts() == 4 && limited.waited == 3*NTFY_RATE_LIMIT_WAIT_MS);
  // ... but not forever.
  Server stuck;
  stuck.postScript.assign(50, reply(429));
  assert(ntfyPublish(stuck, TARGET, "T", "Hallo", &http) == NtfySend::Failed && http == 429);
  assert(stuck.posts() == NTFY_RATE_LIMIT_RETRIES+1);
  // Network and server errors: three repeats with growing pauses.
  Server flaky;
  flaky.postScript = {NONE, reply(503), reply(500)};
  assert(ntfyPublish(flaky, TARGET, "T", "Hallo") == NtfySend::Sent);
  assert(flaky.posts() == 4 && flaky.waited == 3000+10000+30000);
  Server down;
  down.postScript.assign(50, NONE);
  assert(ntfyPublish(down, TARGET, "T", "Hallo", &http) == NtfySend::Failed && http == 0);
  assert(down.posts() == 4);
  // A refusal is final at once.
  for (int status : {301, 400, 401, 403, 404, 413}) {
    Server refusing;
    refusing.postScript.assign(5, reply(status));
    assert(ntfyPublish(refusing, TARGET, "T", "Hallo") == NtfySend::Failed);
    assert(refusing.posts() == 1 && refusing.waited == 0);
  }
  // Settings changed while waiting: stop.
  Server changed;
  changed.postScript.assign(5, reply(429));
  changed.cancelAfterPosts = 1;
  assert(ntfyPublish(changed, TARGET, "T", "Hallo") == NtfySend::Cancelled && changed.posts() == 2);
}

std::string message(const Server::Request& request) {
  // Undo the JSON string escapes that matter here.
  const size_t from = request.body.find("\"message\":\"") + 11;
  const size_t to = request.body.rfind("\",\"tags\"");
  std::string text;
  for (size_t i = from; i < to; ++i) {
    if (request.body[i] == '\\' && request.body[i+1] == 'n') { text += '\n'; ++i; }
    else if (request.body[i] == '\\') { text += request.body[++i]; }
    else text += request.body[i];
  }
  return text;
}

// A long answer arrives complete, in order, numbered - however long it is.
void testCompleteLongAnswer() {
  std::vector<std::string> blocks;
  blocks.push_back("Kopf");
  for (int site = 0; site < 144; ++site) {
    char name[32];
    snprintf(name, sizeof(name), "Gel\xC3\xA4nde %03d", site);
    std::string block = name;
    for (int hour = 9; hour < 20; ++hour) {
      char line[96];
      snprintf(line, sizeof(line), "\n%02d\xE2\x80\x93%02d Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h #%03d",
               hour, hour+1, site);
      block += line;
    }
    blocks.push_back(block);
  }
  blocks.push_back("Hinweise:\nEnde");
  Server server;
  server.postScript = {reply(200), reply(429), reply(200), NONE};  // some trouble on the way
  assert(ntfySendBlocks(server, TARGET, "Bodenstation: Fluggel\xC3\xA4nde heute", blocks) == NtfySend::Sent);
  std::string all;
  int part = 0, total = 0;
  std::string previous;
  for (const Server::Request& request : server.requests) {
    assert(request.method == "POST" && request.body.size() < 4096);
    const std::string text = message(request);
    assert(text.size() <= NTFY_MESSAGE_BYTES);
    if (text == previous) continue;  // a repeated attempt
    previous = text;
    int number = 0, of = 0;
    assert(sscanf(text.c_str(), "Teil %d/%d\n", &number, &of) == 2);
    assert(number == ++part);
    if (!total) total = of;
    assert(of == total);
    all += text.substr(text.find('\n')+1) + "\n\n";
  }
  assert(part == total && total > 20);
  // Every line of every site, each exactly once and in order.
  size_t at = 0;
  for (int site = 0; site < 144; ++site) {
    for (int hour = 9; hour < 20; ++hour) {
      char line[96];
      snprintf(line, sizeof(line), "%02d\xE2\x80\x93%02d Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h #%03d",
               hour, hour+1, site);
      const size_t found = all.find(line, at);
      assert(found != std::string::npos);
      assert(all.find(line, found+1) == std::string::npos);
      at = found;
    }
  }
  assert(all.find("Kopf") == 0 && has(all, "Hinweise:\nEnde") && !has(all, "Nicht gesendet"));
  // Parts are paced.
  assert(server.waited >= uint64_t(total-1)*NTFY_PART_PAUSE_MS);

  // The server stops accepting in the middle: no gap, a closing notice, failure reported.
  Server failing;
  failing.postScript = {reply(200), reply(200), reply(403)};
  assert(ntfySendBlocks(failing, TARGET, "T", blocks) == NtfySend::Failed);
  assert(failing.posts() == 4);
  assert(has(message(failing.requests[3]), "Antwort abgebrochen: Teil 3 von"));
  // A short answer has no numbering.
  Server small;
  assert(ntfySendBlocks(small, TARGET, "T", {"Eins", "Zwei"}) == NtfySend::Sent);
  assert(small.posts() == 1 && message(small.requests[0]) == "Eins\n\nZwei");
}

bool leaksPosition(const Server& server) {
  const std::string all = server.posted();
  return has(all, "47.12345") || has(all, "11.54321") || has(all, "openstreetmap") || has(all, "Anna");
}

void testFlows() {
  // Launch-site report: sent whatever the topic's protection is, no probe needed.
  {
    Server server;
    server.anonymousAuth = server.anonymousRead = reply(200, OK_BODY);
    Station station;
    station.today = {"Fluggel\xC3\xA4nde heute, 15.11.2023", "Alpha\n09\xE2\x80\x93" "10 Uhr"};
    station.tomorrow = {"Fluggel\xC3\xA4nde morgen, 16.11.2023"};
    NtfyResponder responder;
    std::vector<NtfyCommand> commands = command(NoticeCommand::SitesToday);
    commands.push_back(commands[0]);  // sent twice: answered once
    commands.push_back(command(NoticeCommand::SitesTomorrow)[0]);
    responder.run(server, station, TARGET, commands);
    assert(server.posts() == 2 && server.gets() == 0);
    assert(has(server.requests[0].body, "\"title\":\"Bodenstation: Fluggel\xC3\xA4nde heute\""));
    assert(has(message(server.requests[0]), "Alpha\n09"));
    assert(has(server.requests[1].body, "Fluggel\xC3\xA4nde morgen, 16.11.2023"));
    assert(has(server.requests[0].body, "\"tags\":[\"breezegs-reply\"]"));
    // Not available: said so.
    Server busy;
    station.available = false;
    responder.run(busy, station, TARGET, command(NoticeCommand::SitesToday));
    assert(busy.posts() == 1 && has(message(busy.requests[0]), "gerade nicht verf\xC3\xBCgbar"));
    // Nothing to do: no request at all.
    Server idle;
    responder.run(idle, station, TARGET, {});
    assert(idle.requests.empty());
    // A command that arrives too late is not executed.
    Server late;
    responder.run(late, station, TARGET, command(NoticeCommand::SitesToday, EPOCH - 1000));
    assert(late.posts() == 1 && has(message(late.requests[0]), "\xC3\xA4lter als 15 Minuten"));
    Server lateFavorites;
    responder.run(lateFavorites, station, TARGET, command(NoticeCommand::FavoritesInform, EPOCH - 1000));
    assert(lateFavorites.posts() == 1 && lateFavorites.gets() == 0 && !responder.watching());
  }

  // "Informiere Favoriten" on a protected topic: state, then events, then stop.
  {
    Server server;
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    assert(server.gets() == 3 && server.posts() == 1 && responder.watching());
    std::string text = message(server.requests[3]);
    assert(has(text, "ist 1 von 1") && has(text, "Anna: fliegend") && has(text, "Position 47.12345, 11.54321"));
    assert(has(text, "https://www.openstreetmap.org/?mlat=47.12345&mlon=11.54321"));
    assert(has(server.requests[3].body, "\"title\":\"Bodenstation: Favoriten\""));
    // The link is text: the station itself asked the ntfy server only.
    for (const Server::Request& request : server.requests)
      assert(request.url.find("https://ntfy.example/") == 0);
    // Polls without news: nothing is sent, the protection is not asked again yet.
    for (int i = 0; i < 20; ++i) {
      server.clock += 5000;
      station.show(server.clock, true);
      responder.run(server, station, TARGET, {});
    }
    assert(server.requests.size() == 4);
    // State change: one message, immediately.
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2);
    text = message(server.requests.back());
    assert(has(text, "Zustand ge\xC3\xA4ndert (vorher: fliegend)") && has(text, "Anna: zu Fu\xC3\x9F"));
    // Gone for 29 minutes, back with the same state: silence (protection re-checked meanwhile).
    const uint64_t lastSeen = server.clock;
    server.clock += 29*60000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2 && server.gets() == 6);
    // Gone for 30 minutes: announced again.
    server.clock += 30*60000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 3 && has(message(server.requests.back()), "Favorit sichtbar\nAnna: zu Fu\xC3\x9F"));
    (void)lastSeen;
    // The message is lost on the way: produced again with the next poll.
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_FLYING);
    server.postScript.assign(4, NONE);
    responder.run(server, station, TARGET, {});
    assert(station.lastStatus == "Favoriten-Nachricht nicht gesendet, wird wiederholt");
    const int before = server.posts();
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_FLYING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == before+1 && has(message(server.requests.back()), "Anna: fliegend"));
    // "Favoriten stopp": confirmation, then silence whatever happens.
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesStop, server.epoch()));
    assert(has(message(server.requests.back()), "Favoriten-Beobachtung ausgeschaltet") && !responder.watching());
    const size_t quiet = server.requests.size();
    server.clock += 40*60000;
    station.show(server.clock, true, FAVORITE_STATE_GROUND);
    responder.run(server, station, TARGET, {});
    assert(server.requests.size() == quiet);
  }

  // Unsafe topics: never a position, never a name.
  struct Unsafe { HttpReply anonymousAuth, anonymousRead, tokenAuth; bool token; const char* text; };
  const Unsafe unsafe[] = {
      {reply(200, OK_BODY), reply(200), reply(200, OK_BODY), true, "ohne Anmeldung lesbar"},
      {reply(403), reply(200), reply(200, OK_BODY), true, "ohne Anmeldung lesbar"},  // read route open
      {reply(200, OK_BODY), reply(200), reply(200, OK_BODY), false, "ohne Anmeldung lesbar"},
      {reply(403), reply(403), reply(200, OK_BODY), false, "konnte nicht nachweisen"},  // no token
      {NONE, NONE, NONE, true, "konnte nicht nachweisen"},                               // network
      {reply(403), reply(404), reply(200, OK_BODY), true, "konnte nicht nachweisen"},
      {reply(502), reply(502), reply(502), true, "konnte nicht nachweisen"},             // proxy
      {reply(302), reply(302), reply(302), true, "konnte nicht nachweisen"},
      {reply(403), reply(403), reply(200, "<html>"), true, "konnte nicht nachweisen"},
      {reply(403), reply(403), reply(403), true, "konnte nicht nachweisen"},             // token refused
      {reply(429), reply(429), reply(429), true, "konnte nicht nachweisen"},
  };
  for (const Unsafe& entry : unsafe) {
    Server server;
    server.anonymousAuth = entry.anonymousAuth;
    server.anonymousRead = entry.anonymousRead;
    server.tokenAuth = entry.tokenAuth;
    NtfyTarget target = TARGET;
    if (!entry.token) target.token.clear();
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, target, command(NoticeCommand::FavoritesInform));
    assert(server.posts() == 1 && has(message(server.requests.back()), entry.text));
    assert(!leaksPosition(server) && !responder.watching());
    for (int i = 0; i < 5; ++i) {
      server.clock += 5000;
      station.show(server.clock, true, FAVORITE_STATE_WALKING);
      responder.run(server, station, target, {});
    }
    assert(server.posts() == 1 && !leaksPosition(server));
  }

  // A protected topic that is opened while the watch runs: refusal, watch off, no position.
  {
    Server server;
    Station station;
    station.show(server.clock, false);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    assert(responder.watching() && server.posts() == 1 && !leaksPosition(server));
    server.anonymousAuth = server.anonymousRead = reply(200, OK_BODY);
    server.clock += FAVORITE_PROTECTION_VALID_MS;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2 && has(message(server.requests.back()), "ohne Anmeldung lesbar"));
    assert(!leaksPosition(server) && !responder.watching());
  }
  // The check fails while the watch runs: it pauses and continues once the check works again.
  {
    Server server;
    Station station;
    station.show(server.clock, false);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    server.anonymousAuth = NONE;
    server.clock += FAVORITE_PROTECTION_VALID_MS;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 1 && responder.watching() && !leaksPosition(server));
    assert(station.lastStatus == "Favoriten pausiert: Themenschutz nicht nachweisbar");
    server.anonymousAuth = reply(403);
    server.clock += FAVORITE_PROTECTION_RETRY_MS;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2 && has(message(server.requests.back()), "Favorit sichtbar\nAnna: fliegend"));
  }
  // Saving the ntfy settings ends the watch.
  {
    Server server;
    Station station;
    station.show(server.clock, false);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    responder.reset();
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(!responder.watching() && server.posts() == 1);
  }
}
}  // namespace

int main() {
  testClassification();
  testProbe();
  testPublish();
  testCompleteLongAnswer();
  testFlows();
  printf("ntfy service ok\n");
}
