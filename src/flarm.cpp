#include "flarm.h"
#include "manchester.h"

#include <math.h>
#include <stdarg.h>

// Receive-only FAMP v3, FTD-116 v1.02. See LICENSE-FAMP.txt.
static const uint32_t FAMP_KEY[4] = {
  0xA5F9B21C, 0xAB3F9D12, 0xC6F34E34, 0xD72FA378
};
static const uint32_t FAMP_DELTA = 0x9e3779b9;

char flarm_debug_note[160] = {0};

static bool famp_error(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(flarm_debug_note, sizeof(flarm_debug_note), fmt, ap);
  va_end(ap);
  return false;
}

static uint32_t famp_bits(const uint8_t* data, unsigned pos, unsigned width) {
  uint32_t result = 0;
  for (unsigned i = 0; i < width; ++i) {
    result |= uint32_t((data[(pos + i) / 8] >> ((pos + i) % 8)) & 1) << i;
  }
  return result;
}

static void famp_put_word(uint8_t* data, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) data[i] = uint8_t(value >> (8 * i));
}

static uint32_t famp_erc(uint32_t code, unsigned mantissaBits) {
  const uint32_t base = 1u << mantissaBits;
  return ((base + (code & (base - 1))) << (code >> mantissaBits)) - base;
}

static int32_t famp_signed_erc(uint32_t code, unsigned width, unsigned mantissaBits) {
  const uint32_t sign = 1u << (width - 1);
  const int32_t value = int32_t(famp_erc(code & (sign - 1), mantissaBits));
  return (code & sign) ? -value : value;
}

static uint32_t famp_mx(uint32_t z, uint32_t y, uint32_t sum, unsigned p, unsigned e) {
  return (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^
          ((sum ^ y) + (FAMP_KEY[(p & 3) ^ e] ^ z)));
}

static void famp_decrypt(uint32_t words[4]) {
  uint32_t sum = 6u * FAMP_DELTA;
  uint32_t y = words[0];
  for (unsigned round = 0; round < 6; ++round) {
    const unsigned e = (sum >> 2) & 3;
    for (unsigned p = 3; p > 0; --p) {
      y = words[p] -= famp_mx(words[p - 1], y, sum, p, e);
    }
    y = words[0] -= famp_mx(words[3], y, sum, 0, e);
    sum -= FAMP_DELTA;
  }
}

static void famp_mix_nonce(uint8_t nonce[16]) {
  uint32_t sum = 0;
  uint32_t z = nonce[15];
  for (unsigned round = 0; round < 2; ++round) {
    sum += FAMP_DELTA;
    for (unsigned p = 0; p < 16; ++p) {
      const uint32_t y = nonce[(p + 1) % 16];
      const uint32_t mixed = (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^ (sum ^ y));
      nonce[p] = uint8_t(uint32_t(nonce[p]) + mixed);
      z = nonce[p];
    }
  }
}

static int64_t famp_acc(uint32_t code, int64_t reference, int32_t divider) {
  const int64_t modulus = 1 << 20;
  const int64_t reduced = reference / divider;
  int64_t result = code + (reduced / modulus) * modulus;
  while (result >= reduced + modulus / 2) result -= modulus;
  if (result <= reduced - modulus / 2) result += modulus;
  return result * divider;
}

static int32_t famp_lon_divider(int64_t latitude) {
  static const int thresholds[] = {12, 39, 56, 67, 73, 79, 82};
  const int degrees = int((latitude < 0 ? -latitude : latitude) / 10000000);
  int32_t divider = 52;
  for (unsigned i = 0; i < sizeof(thresholds) / sizeof(thresholds[0]); ++i) {
    const int difference = degrees - thresholds[i];
    if (difference > 0) {
      divider += (i == 0) ? difference / 2 : difference * (1 << (i - 1));
    }
  }
  return divider;
}

static uint32_t famp_mix_address(uint32_t address) {
  uint8_t a[4], b[4], result[4];
  for (unsigned i = 0; i < 4; ++i) {
    a[i] = uint8_t(address >> (8 * i));
    b[i] = uint8_t(a[i] << 1) ^ ((a[i] & 0x80) ? 0x1b : 0);
  }
  for (unsigned i = 0; i < 4; ++i) {
    result[i] = b[i] ^ b[(i + 1) % 4] ^ a[(i + 1) % 4] ^
                a[(i + 2) % 4] ^ a[(i + 3) % 4];
  }
  return famp_bits(result, 0, 32);
}

void flarm_manchester_decode(const uint8_t* raw, uint8_t* out) {
  manchester_decode(raw, out, FLARM_PAYLOAD_LEN);
}

uint16_t flarm_crc(const uint8_t* payload) {
  uint16_t crc = 0xffff;
  static const uint8_t sync[] = {0x31, 0xfa, 0xb6};
  for (unsigned i = 0; i < sizeof(sync) + 24; ++i) {
    const uint8_t byte = i < sizeof(sync) ? sync[i] : payload[i - sizeof(sync)];
    crc ^= uint16_t(byte) << 8;
    for (unsigned bit = 0; bit < 8; ++bit) {
      crc = uint16_t((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
    }
  }
  return crc;
}

bool flarm_check_crc(const uint8_t* payload) {
  return flarm_crc(payload) == (uint16_t(payload[24]) | (uint16_t(payload[25]) << 8));
}

trck_acft_type flarm_to_fanet_acft(uint8_t flarmType) {
  switch (flarmType) {
    case 1: return acft_Glider;
    case 2:
    case 5:
    case 8:
    case 9:
    case 10: return acft_Powered_Aircraft;
    case 3:
    case 16: return acft_Helicopter;
    case 6: return acft_Hangglider;
    case 7: return acft_Paraglider;
    case 11:
    case 12: return acft_Balloon;
    case 13:
    case 17:
    case 18:
    case 19: return acft_UAV;
    default: return acft_Other;
  }
}

const char* flarm_origin_prefix(uint8_t addrType) {
  switch (addrType) {
    case 1: return "ICA";
    case 2:
    case 3: return "FLR";
    default: return "RND";
  }
}

bool flarm_decode_payload(const uint8_t* payload, double refLat, double refLon,
                          time_t nowUtc, FlarmTarget* out) {
  flarm_debug_note[0] = '\0';
  if (!payload || !out || !isfinite(refLat) || !isfinite(refLon) ||
      fabs(refLat) > 90 || fabs(refLon) > 180 ||
      nowUtc < 0 || uint64_t(nowUtc) > UINT32_MAX) {
    return famp_error("FAMP: invalid input, reference position or UTC time");
  }
  if ((payload[3] & 0x0f) != 2 || (payload[6] & 0x3f) != 0) {
    return famp_error("FAMP: unsupported message type/subtype");
  }
  if ((payload[7] & 0x0f) != 3) {
    return famp_error("FAMP: unsupported version %u (want 3)", payload[7] & 0x0f);
  }

  uint32_t encrypted[4];
  for (unsigned i = 0; i < 4; ++i) encrypted[i] = famp_bits(payload + 8, 32 * i, 32);
  famp_decrypt(encrypted);

  const int64_t now = int64_t(nowUtc);
  const int64_t interval = now / 16;
  static const int offsets[] = {0, -1, 1};
  for (int offset : offsets) {
    const int64_t candidate = interval + offset;
    if (candidate < 0 || candidate > UINT32_MAX / 16) continue;
    uint8_t nonce[16];
    memcpy(nonce, payload, 8);
    famp_put_word(nonce + 8, uint32_t(candidate));
    famp_put_word(nonce + 12, 0x956F6C77);
    famp_mix_nonce(nonce);
    uint8_t data[17];
    data[0] = payload[7];
    for (unsigned i = 0; i < 4; ++i) {
      famp_put_word(data + 1 + 4 * i, encrypted[i] ^ famp_bits(nonce, 32 * i, 32));
    }

    const uint8_t quarter = famp_bits(data, 8, 6);
    const int64_t fixUtc = candidate * 16 + quarter / 4;
    const uint8_t aircraft = famp_bits(data, 14, 5);
    const uint16_t track = famp_bits(data, 100, 10);
    const uint8_t nic = famp_bits(data, 132, 4);
    if ((quarter & 3) || fixUtc < now - 2 || fixUtc > now + 2 ||
        aircraft > 19 || track > 719 || nic > 11) continue;

    const int64_t latitude = famp_acc(famp_bits(data, 32, 20), llround(refLat * 1e7), 52);
    if (latitude < -900000000 || latitude > 900000000) continue;
    const int32_t divider = famp_lon_divider(latitude);
    const int64_t longitude = famp_acc(famp_bits(data, 52, 20), llround(refLon * 1e7), divider);
    if (longitude < -1800000000 || longitude > 1800000000) continue;

    FlarmTarget target{};
    target.addrType = (payload[3] >> 4) & 3;
    target.addr = famp_bits(payload, 0, 24);
    if (target.addrType == 0) {
      target.addr |= uint64_t(payload[5]) << 24;
      target.randomValue = payload[4];
      target.nextAddr = famp_mix_address(uint32_t(target.addr) ^ target.randomValue);
    } else if (target.addrType == 3) {
      target.addr |= uint64_t(famp_bits(payload, 32, 16)) << 24;
    }
    target.urgency = payload[3] >> 6;
    target.stealth = (payload[6] & 0x40) != 0;
    target.noTrack = (payload[6] & 0x80) != 0;
    target.protoVersion = 3;
    target.maxVersion = payload[7] >> 4;
    target.timeQuarter = quarter;
    target.timestamp = time_t(fixUtc);
    target.aircraftType = aircraft;
    target.altitude = float(famp_erc(famp_bits(data, 19, 13), 12)) - 1000.0f;
    target.lat = double(latitude) / 1e7;
    target.lon = double(longitude) / 1e7;
    target.turnrate = famp_signed_erc(famp_bits(data, 72, 9), 9, 6) * 0.05f;
    target.speed = famp_erc(famp_bits(data, 81, 10), 8) * 0.36f;
    target.climb = famp_signed_erc(famp_bits(data, 91, 9), 9, 6) * 0.1f;
    target.course = track * 0.5f;
    target.movementMode = famp_bits(data, 110, 2);
    target.onGround = target.movementMode == 1;
    target.accuracyHorizontal = famp_erc(famp_bits(data, 112, 6), 3) * 0.1f;
    target.accuracyVertical = famp_erc(famp_bits(data, 118, 5), 2) * 0.25f;
    target.accuracyVelocity = famp_erc(famp_bits(data, 123, 5), 3) * 0.1f;
    target.sil = famp_bits(data, 128, 2);
    target.sda = famp_bits(data, 130, 2);
    target.nic = nic;
    *out = target;
    return true;
  }
  return famp_error("FAMP: no valid v3 navigation solution within +/-2 s of UTC");
}
