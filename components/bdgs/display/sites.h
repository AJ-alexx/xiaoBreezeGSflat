#pragma once

#include <ArduinoJson.h>
#include "sites_model.h"

// Launch-site watch list ("Fluggelände"): settings, persistence and the
// cached 3-day view for the external display. No network requests of its
// own; it only reads the already fetched station forecast.

void sitesBegin(bool resetSettings);
void sitesRead(flat::SitesView& view, double latitude, double longitude,
               bool stationValid, const flat::Forecast& forecast);
void sitesReadSettings(JsonDocument& response, double latitude, double longitude,
                       bool stationValid);
void sitesReadStatus(JsonDocument& response);
bool sitesSaveSettings(JsonVariantConst request, char* error, size_t errorSize);
// Paged nearest-first list of database sites within the radius (settings UI).
void sitesNearby(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid);
// Paged nearest-first name search over the whole database (favorites UI).
void sitesSearch(JsonVariantConst request, JsonDocument& response,
                 double latitude, double longitude, bool stationValid);
