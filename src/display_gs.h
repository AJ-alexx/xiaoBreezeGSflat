#pragma once

#include <ArduinoJson.h>

void displayBegin(bool resetSettings);
void displayTick();
void displayReadSettings(JsonDocument& response);
bool displaySaveSettings(JsonVariantConst request, String& error);
