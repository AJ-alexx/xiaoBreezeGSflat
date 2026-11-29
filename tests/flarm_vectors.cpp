// FTD-116 v1.02 Annex 2 reference data. LICENSE-FAMP.txt applies.
struct FampVector {
  uint32_t utc;
  int32_t refLat, refLon;
  uint8_t packet[24];
  uint8_t maxVersion, addressType;
  uint64_t address;
  uint8_t random, urgency;
  bool stealth, noTrack;
  uint8_t quarter, aircraft;
  int altitude;
  int32_t lat, lon;
  int turn, speed, climb, track, mode, horizontal, vertical, velocity, sil, sda, nic;
};

static const FampVector vectors[] = {
  {1996151268, -273941486, -67004173,
   {0xfb,0x18,0x0d,0x22,0x00,0x00,0xc0,0x03,0x42,0x1c,0x8b,0x57,0xf5,0x77,0x38,0xc2,0x0f,0x29,0xe5,0x61,0x15,0x40,0xa9,0x52},
   0,2,0x0d18fb,0,0,true,true,16,8,11240,-274178008,-67099756,304,1760,560,540,2,152,764,14,0,2,0},
  {1448385623, -350742399, -1008353120,
   {0x6f,0x96,0xdd,0x02,0x0f,0xcd,0x40,0x33,0xb1,0x8e,0x48,0xec,0x30,0x65,0xb4,0x26,0x83,0x95,0x92,0xe4,0x5a,0x34,0x13,0x8a},
   3,0,0xcddd966f,0x0f,0,true,false,28,4,-466,-350558468,-1008705411,376,1268,164,309,0,40,20,112,3,0,0},
  {1917945369, 211847422, -999236589,
   {0xb0,0xf3,0xf0,0xa2,0x00,0x00,0x80,0x03,0x55,0x77,0x49,0x0c,0xc8,0xfb,0x15,0x4c,0xa6,0xa4,0xfa,0xde,0x62,0xc2,0x72,0xdc},
   0,2,0xf0f3b0,0,2,false,true,36,17,1710,211932032,-999386640,-140,123,436,240,2,168,10,24,1,1,3},
  {2557412086, -521067434, 229778893,
   {0xa2,0x31,0x67,0x72,0xa5,0xdf,0x80,0x33,0x81,0x67,0xd8,0x28,0xa9,0x5c,0xe9,0x0f,0x26,0x18,0xcf,0xde,0x3d,0x6e,0xfd,0x39},
   3,3,0xdfa56731a2ULL,0,1,false,true,24,14,3236,-521345084,230040940,480,2184,-424,396,0,888,124,8,0,0,4},
  {3647407757, 39210529, -748523182,
   {0x95,0xa9,0x8a,0xe2,0x00,0x00,0xc0,0x33,0x21,0xd1,0x1f,0xbf,0x5b,0x53,0x88,0x39,0x98,0x7a,0x67,0xcf,0x9b,0x09,0x5b,0x3f},
   3,2,0x8aa995,0,3,true,true,52,10,143,39416364,-748571096,656,1368,304,589,0,22,10,3,3,0,8},
  {1657145206, 737698753, -551572165,
   {0x20,0x83,0x43,0xc2,0x6c,0x83,0xc0,0x33,0x7b,0xe7,0x4b,0x0e,0xd1,0xa0,0x16,0x78,0xee,0x42,0xa7,0xcd,0x5e,0xbc,0xb7,0xbb},
   3,0,0x83438320,0x6c,3,true,true,24,0,2585,737944480,-552922410,236,472,248,604,3,280,380,72,2,1,1},
  {1008426509, -166961921, 1500956331,
   {0xc0,0x7f,0xa4,0x52,0x00,0x00,0x80,0x33,0xac,0xa2,0x3c,0x90,0xf1,0x38,0xdb,0x4a,0x5c,0x44,0xf5,0x0a,0x08,0x36,0x61,0x95},
   3,1,0xa47fc0,0,1,false,true,52,4,9028,-167208288,1500930972,-912,3088,9,603,3,40,4,48,2,2,7},
  {1891960921, 102113980, 605718156,
   {0x2c,0xa6,0x5a,0x92,0x00,0x00,0x40,0x03,0xa7,0x44,0x1b,0x2c,0xaa,0xfa,0xf3,0xf4,0x76,0xce,0x37,0x72,0x50,0x25,0x0a,0x0b},
   0,1,0x5aa62c,0,2,true,false,36,16,5828,102040224,606113820,-146,614,60,536,1,824,0,10,2,0,6},
  {3243042182, -181928771, 1093943597,
   {0xa4,0xe1,0x2e,0x02,0xc4,0xfe,0x40,0x33,0xb9,0x8b,0xc3,0xb8,0xa6,0x55,0xba,0x1c,0xea,0xf3,0x0f,0x28,0x64,0x3c,0x60,0xe0},
   3,0,0xfe2ee1a4,0xc4,0,true,false,24,18,1950,-182132808,1093637875,76,1388,800,311,0,440,76,72,0,1,6},
  {2426921248, 189800145, -56924174,
   {0x28,0xbb,0x63,0x22,0x00,0x00,0x40,0x03,0x7a,0x2d,0x60,0xf2,0x34,0xf5,0x0d,0x2d,0x30,0x8f,0x7a,0x36,0x19,0x6b,0xda,0x9f},
   0,2,0x63bb28,0,0,true,false,0,19,1293,189727616,-56655885,76,256,-944,390,2,44,2,3,3,3,10}
};

static void frameFor(const FampVector& v, uint8_t decoded[26], uint8_t raw[52]) {
  memcpy(decoded, v.packet, 24);
  const uint16_t crc = flarm_crc(decoded);
  decoded[24] = uint8_t(crc);
  decoded[25] = uint8_t(crc >> 8);
  for (unsigned i = 0; i < 26; ++i) {
    uint16_t encoded = 0;
    for (int bit = 7; bit >= 0; --bit) {
      encoded = uint16_t((encoded << 2) | ((decoded[i] & (1 << bit)) ? 1 : 2));
    }
    raw[2 * i] = uint8_t(encoded >> 8);
    raw[2 * i + 1] = uint8_t(encoded);
  }
}

static void putTestBits(uint8_t* data, unsigned pos, unsigned width, uint32_t value) {
  for (unsigned bit = 0; bit < width; ++bit) {
    const uint8_t mask = uint8_t(1 << ((pos + bit) % 8));
    if (value & (1u << bit)) data[(pos + bit) / 8] |= mask;
    else data[(pos + bit) / 8] &= uint8_t(~mask);
  }
}

static uint32_t testWord(const uint8_t* data) {
  return uint32_t(data[0]) | uint32_t(data[1]) << 8 |
         uint32_t(data[2]) << 16 | uint32_t(data[3]) << 24;
}

static uint32_t encodeTestErc(int value, unsigned width, unsigned mantissa, bool signedValue = false) {
  const bool negative = value < 0;
  assert(!negative || signedValue);
  if (negative) value = -value;
  const unsigned limit = 1u << (width - (signedValue ? 1 : 0));
  for (unsigned code = 0; code < limit; ++code) {
    const unsigned base = 1u << mantissa;
    if (int(((base + (code & (base - 1))) << (code >> mantissa)) - base) == value) {
      return code | (negative ? 1u << (width - 1) : 0);
    }
  }
  assert(false);
  return 0;
}

// Test-only encoder, checked against every published ciphertext before use.
static FampVector encodeTestPacket(FampVector v) {
  uint8_t data[17] = {};
  v.packet[6] = uint8_t((v.stealth ? 0x40 : 0) | (v.noTrack ? 0x80 : 0));
  v.packet[7] = uint8_t(3 | (v.maxVersion << 4));
  data[0] = v.packet[7];
  putTestBits(data, 8, 6, v.quarter);
  putTestBits(data, 14, 5, v.aircraft);
  putTestBits(data, 19, 13, encodeTestErc(v.altitude + 1000, 13, 12));
  const int latitude = std::abs(v.lat) / 10000000;
  int divider = 52;
  const int thresholds[] = {12, 39, 56, 67, 73, 79, 82};
  for (unsigned i = 0; i < 7; ++i) {
    if (latitude > thresholds[i]) {
      const int difference = latitude - thresholds[i];
      divider += i == 0 ? difference / 2 : difference * (1 << (i - 1));
    }
  }
  auto compress = [](int32_t value, int div) {
    const int64_t reduced = (int64_t(value) + (value < 0 ? -div / 2 : div / 2)) / div;
    return uint32_t(reduced & 0xfffff);
  };
  putTestBits(data, 32, 20, compress(v.lat, 52));
  putTestBits(data, 52, 20, compress(v.lon, divider));
  putTestBits(data, 72, 9, encodeTestErc(v.turn, 9, 6, true));
  putTestBits(data, 81, 10, encodeTestErc(v.speed, 10, 8));
  putTestBits(data, 91, 9, encodeTestErc(v.climb, 9, 6, true));
  putTestBits(data, 100, 10, v.track);
  putTestBits(data, 110, 2, v.mode);
  putTestBits(data, 112, 6, encodeTestErc(v.horizontal, 6, 3));
  putTestBits(data, 118, 5, encodeTestErc(v.vertical, 5, 2));
  putTestBits(data, 123, 5, encodeTestErc(v.velocity, 5, 3));
  putTestBits(data, 128, 2, v.sil);
  putTestBits(data, 130, 2, v.sda);
  putTestBits(data, 132, 4, v.nic);
  uint8_t nonce[16];
  memcpy(nonce, v.packet, 8);
  putTestBits(nonce, 64, 32, v.utc / 16);
  putTestBits(nonce, 96, 32, 0x956F6C77);
  const uint32_t delta = 0x9e3779b9;
  uint32_t sum = 0;
  for (unsigned round = 0; round < 2; ++round) {
    sum += delta;
    uint32_t z = nonce[15];
    for (unsigned p = 0; p < 16; ++p) {
      const uint32_t y = nonce[(p + 1) % 16];
      nonce[p] = uint8_t(nonce[p] + (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^ (sum ^ y)));
      z = nonce[p];
    }
  }
  uint32_t words[4];
  for (unsigned i = 0; i < 4; ++i) words[i] = testWord(data + 1 + i * 4) ^ testWord(nonce + i * 4);
  const uint32_t key[] = {0xA5F9B21C,0xAB3F9D12,0xC6F34E34,0xD72FA378};
  sum = 0;
  uint32_t z = words[3];
  for (unsigned round = 0; round < 6; ++round) {
    sum += delta;
    for (unsigned p = 0; p < 4; ++p) {
      const uint32_t y = words[(p + 1) % 4];
      z = words[p] += (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^
                      ((sum ^ y) + (key[(p & 3) ^ ((sum >> 2) & 3)] ^ z)));
    }
  }
  for (unsigned i = 0; i < 4; ++i) putTestBits(v.packet + 8, 32 * i, 32, words[i]);
  return v;
}

static void testVectors() {
  for (const auto& v : vectors) {
    const auto encoded = encodeTestPacket(v);
    assert(memcmp(encoded.packet, v.packet, 24) == 0);
    uint8_t packet[26], raw[52], decoded[26];
    frameFor(v, packet, raw);
    flarm_manchester_decode(raw, decoded);
    assert(memcmp(decoded, packet, 26) == 0);
    assert(flarm_check_crc(decoded));
    FlarmTarget target{};
    if (!flarm_decode_payload(decoded, v.refLat / 1e7, v.refLon / 1e7, v.utc, &target)) {
      fprintf(stderr, "Reference UTC %u: %s\n", v.utc, flarm_debug_note);
      assert(false);
    }
    assert(target.protoVersion == 3 && target.maxVersion == v.maxVersion);
    assert(target.addr == v.address && target.addrType == v.addressType);
    assert(target.randomValue == v.random && target.urgency == v.urgency);
    assert(target.stealth == v.stealth && target.noTrack == v.noTrack);
    assert(target.timeQuarter == v.quarter && uint64_t(target.timestamp) == v.utc);
    assert(target.aircraftType == v.aircraft && target.altitude == v.altitude);
    assert(llround(target.lat * 1e7) == v.lat && llround(target.lon * 1e7) == v.lon);
    assert(lround(target.turnrate / 0.05) == v.turn);
    assert(lround(target.speed / 0.36) == v.speed && lround(target.climb / 0.1) == v.climb);
    assert(target.course * 2 == v.track && target.movementMode == v.mode);
    assert(target.onGround == (v.mode == 1));
    assert(lround(target.accuracyHorizontal * 10) == v.horizontal);
    assert(target.accuracyVertical * 4 == v.vertical);
    assert(lround(target.accuracyVelocity * 10) == v.velocity);
    assert(target.sil == v.sil && target.sda == v.sda && target.nic == v.nic);
    std::swap(decoded[24], decoded[25]);
    if (decoded[24] != decoded[25]) assert(!flarm_check_crc(decoded));
    decoded[9] ^= 1;
    assert(!flarm_check_crc(decoded));
    for (int offset : {-2, -1, 1, 2}) {
      assert(flarm_decode_payload(packet, v.refLat / 1e7, v.refLon / 1e7,
                                  time_t(v.utc) + offset, &target));
      assert(uint64_t(target.timestamp) == v.utc && target.addr == v.address);
    }
    target.addr = 42;
    assert(!flarm_decode_payload(packet, v.refLat / 1e7, v.refLon / 1e7,
                                 time_t(v.utc) + 8, &target));
    assert(target.addr == 42 && flarm_debug_note[0]);
    packet[7] = 0x32; // legacy v7 shares message type 2 but is not FAMP v3
    assert(!flarm_decode_payload(packet, 0, 0, v.utc, &target));
    packet[3] &= 0xf0; // legacy v6
    assert(!flarm_decode_payload(packet, 0, 0, v.utc, &target));
  }
}
