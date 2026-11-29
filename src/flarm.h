#pragma once

#include <Arduino.h>
#include "types.h"

// Receive-only FLARM FAMP v3 (FTD-116 v1.02); LICENSE-FAMP.txt applies.
// Legacy v6/v7 packets are deliberately unsupported.
#define FLARM_RAW_LEN     52
#define FLARM_PAYLOAD_LEN 26
#define FLARM_FREQ_LOW_MHZ  868.2f
#define FLARM_FREQ_HIGH_MHZ 868.4f

struct FlarmTarget {
  uint64_t addr;          // full 24-bit ICAO/FLARM, 32-bit EPRA or 40-bit FLARM address
  uint32_t nextAddr;      // predicted next EPRA address
  uint8_t randomValue;
  uint8_t addrType;       // 0 = EPRA, 1 = ICAO, 2 = FLARM, 3 = extended FLARM
  uint8_t urgency;
  uint8_t aircraftType;   // FAMP aircraft type (0..19)
  double lat;
  double lon;
  float altitude;        // m above WGS84 ellipsoid, NOT MSL
  float speed;           // km/h
  float climb;           // m/s
  float course;          // degrees
  float turnrate;        // degrees/s
  float accuracyHorizontal; // m, 95% CEP
  float accuracyVertical;   // m, 95% confidence
  float accuracyVelocity;   // m/s, 95% confidence
  uint8_t movementMode;
  uint8_t sil;
  uint8_t sda;
  uint8_t nic;
  bool stealth;
  bool noTrack;
  bool onGround;
  uint8_t protoVersion;  // 3
  uint8_t maxVersion;
  uint8_t timeQuarter;   // low 6 bits of Unix time in quarter seconds
  time_t timestamp;      // reconstructed GNSS fix UTC
};

void flarm_manchester_decode(const uint8_t* raw, uint8_t* out);
// CRC-16/CCITT over sync word and 24 data bytes; trailing CRC is little endian.
uint16_t flarm_crc(const uint8_t* payload);
bool flarm_check_crc(const uint8_t* payload);

// Requires a CRC-checked 26-byte payload, station reference position and UTC.
// Adjacent nonce intervals cover fixes within +/-2 s, including 16-second rollover.
// On failure, out is unchanged and flarm_debug_note contains the reason.
bool flarm_decode_payload(const uint8_t* payload, double refLat, double refLon,
                          time_t nowUtc, FlarmTarget* out);
extern char flarm_debug_note[160];

trck_acft_type flarm_to_fanet_acft(uint8_t flarmType);
const char* flarm_origin_prefix(uint8_t addrType);
