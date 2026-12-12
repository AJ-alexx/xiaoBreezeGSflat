#pragma once

#include <ArduinoJson.h>
#include "display_model.h"

// DHV-XC club flights. No task of its own: the widget worker calls dhvTick(),
// HTTPS runs in the net task, flight lists live in PSRAM only.
void dhvBegin(bool resetSettings);
void dhvTick();
void dhvGeneralTick();
// Page counts for the next display snapshot.
void dhvRead(flat::DhvView& view);
// Flight lists for rendering; they stay valid until dhvUnlock().
bool dhvLock(flat::Snapshot& snapshot);
void dhvUnlock();
void dhvReadSettings(JsonDocument& response);
void dhvReadStatus(JsonDocument& response);
// True only after the settings are committed to NVS.
bool dhvSaveSettings(JsonVariantConst request, char* error, size_t errorSize);
