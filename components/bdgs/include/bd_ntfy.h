#pragma once

#include <ArduinoJson.h>
#include <WString.h>
#include "ntfy_model.h"

void ntfyBegin(bool resetSettings);
void ntfyReadSettings(JsonDocument& response, bool includeSecret = false);
bool ntfySaveSettings(JsonVariantConst request, String& error);
uint32_t ntfyDisplayState();
void ntfyReadNotice(flat::Notice& output);
String ntfyStatus();
