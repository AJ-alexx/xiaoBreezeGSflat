#pragma once

#include <stddef.h>
#include <stdint.h>
#include "forecast_model.h"

// DHV launch-site database and the "Windprognose & Fluggelände" page: watched
// sites are compared against the wind direction, speed and gust of the
// station's existing 3-day point forecast. The forecast is regionally
// indicative only; nothing here is a flight clearance.

namespace flat {

constexpr int SITES_MAX_CHECKED = 120;   // nearby selections (worst case 48 within 30 km)
constexpr int SITES_MAX_FAVORITES = 24;  // hand-picked sites beyond the radius
constexpr int SITES_MAX_ACTIVE = SITES_MAX_CHECKED + SITES_MAX_FAVORITES;
constexpr int SITES_DAY_ROWS = 5;        // panel rows per day band
constexpr int SITES_SLOTS = 3;           // forecast wind hours 8/12/18
constexpr uint8_t SITES_RADIUS_DEFAULT = 30, SITES_RADIUS_MIN = 5, SITES_RADIUS_MAX = 100;
constexpr float SITES_WIND_LIMIT_MAX = 300;  // km/h, sanity bound for settings

// kind values of SiteRecord
constexpr uint8_t SITE_TOWING = 0;  // Schleppgelaende: GS without SP/LP marker
constexpr uint8_t SITE_SLOPE = 1;   // Hangstart: SP with GS

// One site of the generated read-only database (sites_db.inc, in flash).
struct SiteRecord {
  uint32_t id;           // FNV-1a over the source fields; stable across rebuilds
  int32_t latE6, lonE6;  // WGS84 degrees * 1e6
  uint16_t directions;   // launch sectors, bit 0 = N ... bit 15 = NNW; 0 = no data
  uint8_t kind;          // SITE_TOWING or SITE_SLOPE
  const char* name;      // UTF-8, lives in flash for the program's lifetime
};
extern const SiteRecord kSiteDb[];
extern const int kSiteDbCount;
extern const char kSiteDbSource[];

// Stored selection and wind limits; one NVS blob, PSRAM at runtime.
struct SitesSelection {
  uint32_t version = 1;
  bool enabled = true;
  // The wind limits have no invented defaults: until the user saves valid
  // values, no site is ever recommended ("Windgrenzen einstellen").
  bool limitsConfigured = false;
  uint8_t radiusKm = SITES_RADIUS_DEFAULT;
  uint8_t reserved = 0;
  float minWind = 0, maxWind = 0, maxGust = 0;  // km/h, inclusive bounds
  uint16_t checkedCount = 0, favoriteCount = 0;
  uint32_t checked[SITES_MAX_CHECKED] = {};    // watched while within the radius
  uint32_t favorites[SITES_MAX_FAVORITES] = {};  // watched at any distance
};
static_assert(sizeof(SitesSelection) == 24 + 4*SITES_MAX_CHECKED + 4*SITES_MAX_FAVORITES,
              "Keep the stored launch-site settings layout.");

// An active (watched) site resolved against the database.
struct ActiveSite {
  int index = -1;      // into kSiteDb
  float km = 0;        // great-circle distance to the station
  bool favorite = false;
};

// Why a forecast hour can or cannot recommend sites.
enum class SlotState : uint8_t {
  Missing = 0,     // no wind data for this hour
  NoLimits,        // wind limits not configured yet
  WindLow,         // mean wind below the configured minimum
  WindHigh,        // mean wind above the configured maximum
  GustMissing,     // no gust value delivered: never treated as zero
  GustHigh,        // gust above the configured maximum
  Eligible,
};

struct SitesSlot {
  bool valid = false;            // wind (direction + speed) delivered
  bool hasGust = false;
  float direction = 0, speed = 0, gust = 0;
  SlotState state = SlotState::Missing;
};

// One matched site row; name points into flash and stays valid across tasks.
struct SiteRow {
  const char* name = nullptr;
  float km = 0;
  uint16_t directions = 0;
  uint8_t kind = 0;
  bool favorite = false;
  uint8_t slots = 0;  // eligible hours whose wind direction the site allows
};

struct SitesDay {
  char date[11] = {};
  SitesSlot slots[SITES_SLOTS];
  uint16_t matched = 0;   // all matching watched sites of this day
  uint8_t rowCount = 0;   // nearest-first rows kept for the panel
  SiteRow rows[SITES_DAY_ROWS];
};

// Travels in the display snapshot; plain data plus flash name pointers.
struct SitesView {
  bool enabled = false;
  bool stationValid = false;
  bool limitsConfigured = false;
  uint8_t radiusKm = SITES_RADIUS_DEFAULT;
  float minWind = 0, maxWind = 0, maxGust = 0;
  uint16_t watched = 0;           // checked within radius + favorites
  uint16_t unknownDirection = 0;  // of these without source launch directions
  bool forecastAvailable = false, forecastStale = false;
  int64_t forecastFetchedAt = 0;
  SitesDay days[3];
};

// 16-sector compass index (N = 0, clockwise) of a meteorological wind
// direction in degrees (where the wind comes FROM, no inversion). Sector i
// covers [i*22.5 - 11.25, i*22.5 + 11.25) degrees.
int siteWindSector(float degrees);
bool siteMatchesWind(uint16_t directions, float degrees);
const char* siteSectorName(int sector);
// Compact text of a direction mask, e.g. "NW-N", "N O S W", "alle", "keine Angabe".
void siteDirectionsText(uint16_t directions, char* output, size_t capacity);
const char* siteKindText(uint8_t kind);
int siteIndexById(uint32_t id);  // -1 when the ID is not in the database
float siteDistanceKm(double lat1, double lon1, double lat2, double lon2);

bool validSiteLimits(float minWind, float maxWind, float maxGust);
SlotState siteSlotState(const ForecastWind& wind, const SitesSelection& selection);

// Union of checked sites within the radius and favorites at any distance,
// nearest first (unrounded distance, then name bytes, then ID). Unknown and
// duplicate IDs are skipped. Returns the count written (<= capacity).
int sitesActive(const SitesSelection& selection, double lat, double lon,
                ActiveSite* output, int capacity);

// Builds the 3-day view from the already fetched station forecast. Never
// fetches anything and never recommends from an ineligible hour.
void sitesCompute(SitesView& view, const SitesSelection& selection, bool stationValid,
                  double lat, double lon, const Forecast& forecast);

// Fingerprint of the forecast fields this feature depends on: availability,
// staleness, dates and per-hour wind validity/direction/speed/gust. A re-fetch
// with identical weather keeps the fingerprint, so cached proposals are reused
// instead of rescanning the database; fetch time and unrelated fields such as
// clouds or temperature are excluded. The dates make a local day roll and the
// stale flag makes forecast expiry invalidate even without a fresh fetch.
uint32_t sitesForecastFingerprint(const Forecast& forecast);

}  // namespace flat
