static time_t clockUtc;
static uint32_t clockMs = 10000;
time_t time(time_t* out) {
  if (out) *out = clockUtc;
  return clockUtc;
}
uint32_t millis() { return clockMs; }

static uint8_t onAir[52];
static int readState = 0, restarts = 0, logs = 0, stores = 0, publications = 0, forwards = 0, lastStored = 0;
struct TestRadio {
  int readData(uint8_t* data, size_t length) {
    assert(length == 52);
    memcpy(data, onAir, length);
    return readState;
  }
  void startReceive() { ++restarts; }
  float getRSSI() { return -85; }
} radio;
static TestRadio* radio_phy = &radio;
static bool receivedFlag = false, flarm_verbose_ws = true;
static uint32_t flarm_rx_frames = 0, flarm_crc_errors = 0, flarm_decode_fail = 0, flarm_decoded = 0;
static const int RADIOLIB_ERR_NONE = 0;
static Settings settings;
trackingData trackingStore[MAX_DEVICES];
int storeTrackingData(const trackingData& data) {
  ++stores;
  lastStored = storeFanetData(trackingStore, MAX_DEVICES, data);
  return lastStored;
}
void flarm_debug_print(const String&) { ++logs; }
void flarm_verbose_dump(const uint8_t*, const uint8_t*, int) { ++logs; }
String packTracking(trackingData*) { return "target"; }
struct TestWebsocket {
  void textAll(const String&) { ++publications; }
} ws;
using aircraft_t = uint8_t;
struct Aprs {
  bool connected() { return true; }
  void sendTrackingData(trackingData*) { ++forwards; }
  uint8_t getSenderDetails(bool online, aircraft_t type, uint8_t source);
} aprs;

void handle_flarm();

static void testReceiver() {
  uint8_t decoded[26];
  for (const auto& v : vectors) {
    stores = publications = forwards = logs = 0;
    frameFor(v, decoded, onAir);
    clockUtc = v.utc;
    settings.latitude = v.refLat / 1e7;
    settings.longitude = v.refLon / 1e7;
    receivedFlag = true;
    handle_flarm();
    assert(!receivedFlag);
    if (v.noTrack) {
      assert(stores == 0 && publications == 0 && forwards == 0 && logs == 0);
    } else {
      assert(stores == 1 && publications == 1 && forwards == 0); // all reference packets use stealth
      const auto& target = trackingStore[lastStored];
      assert(target.flarmAddress == v.address);
      assert(target.devId.size() == (v.addressType == 0 ? 8u : v.addressType == 3 ? 10u : 6u));
    }
    clockMs += 1000;
  }
  assert(restarts == 10 && flarm_crc_errors == 0 && flarm_decode_fail == 0);
  frameFor(vectors[0], decoded, onAir);
  onAir[10] ^= 1;
  receivedFlag = true;
  handle_flarm();
  assert(flarm_crc_errors == 1);

  FampVector ground = vectors[7];
  ground.stealth = false;
  ground = encodeTestPacket(ground);
  frameFor(ground, decoded, onAir);
  clockUtc = ground.utc;
  settings.latitude = ground.refLat / 1e7;
  settings.longitude = ground.refLon / 1e7;
  clockMs += 1000;
  receivedFlag = true;
  const int forwardedBefore = forwards;
  handle_flarm();
  assert(forwards == forwardedBefore + 1 && trackingStore[lastStored].state == state_Other);
  ground.noTrack = true;
  ground = encodeTestPacket(ground);
  frameFor(ground, decoded, onAir);
  receivedFlag = true;
  logs = stores = publications = 0;
  handle_flarm();
  assert(logs == 0 && stores == 0 && publications == 0 && forwards == forwardedBefore + 1);
  assert(trackingStore[lastStored].timestamp == 0);

  FampVector extended = vectors[3];
  extended.stealth = extended.noTrack = false;
  extended = encodeTestPacket(extended);
  frameFor(extended, decoded, onAir);
  clockUtc = extended.utc;
  settings.latitude = extended.refLat / 1e7;
  settings.longitude = extended.refLon / 1e7;
  clockMs += 1000;
  receivedFlag = true;
  handle_flarm();
  assert(forwards == forwardedBefore + 1);
  assert(trackingStore[lastStored].devId == "DFA56731A2");
  assert(!trackingStore[lastStored].onlineTracking && !trackingStore[lastStored].noTrack);

  frameFor(vectors[1], decoded, onAir);
  FlarmTarget epra{};
  assert(flarm_decode_payload(decoded, vectors[1].refLat / 1e7, vectors[1].refLon / 1e7,
                              vectors[1].utc, &epra));
  // Independently calculated AES MixColumns of 0xcddd966f ^ 0x0f.
  assert(epra.nextAddr == 0x6a1be671);
  trackingData previous{}, next{};
  previous.srcProto = next.srcProto = TRACK_SRC_FLARM;
  previous.flarmAddressType = next.flarmAddressType = 0;
  previous.timestamp = 100;
  next.timestamp = 110;
  previous.flarmAddress = epra.addr;
  previous.flarmNextAddress = epra.nextAddr;
  previous.devId = "CDDD966F";
  next.flarmAddress = epra.nextAddr;
  next.devId = "next";
  assert(previous.matches(next));
  next.timestamp = 111;
  assert(!previous.matches(next));
  next.timestamp = 110;
  previous.assign(next);
  assert(previous.devId == "CDDD966F" && previous.flarmAddress == epra.nextAddr);
  next.srcProto = TRACK_SRC_FANET;
  assert(!previous.matches(next));
  next.srcProto = TRACK_SRC_FLARM;
  next.flarmAddressType = 3;
  assert(!previous.matches(next));
  previous.flarmAddressType = 3;
  previous.flarmAddress = 0x1122334455ULL;
  next.flarmAddress = 0x9922334455ULL;
  assert(!previous.matches(next)); // no 24-bit truncation
  previous.flarmAddressType = next.flarmAddressType = 2;
  assert(!previous.matches(next));

  assert(flarm_to_fanet_acft(16) == acft_Helicopter);
  for (uint8_t aircraft : {17, 18, 19}) {
    assert(flarm_to_fanet_acft(aircraft) == acft_UAV);
    assert((aprs.getSenderDetails(true, aircraft, TRACK_SRC_FLARM) & 0xf) == 13);
  }
  assert((aprs.getSenderDetails(true, 16, TRACK_SRC_FLARM) & 0xf) == 3);
  assert(aprs.getSenderDetails(true, 7, TRACK_SRC_FANET) == 0x77);
}
