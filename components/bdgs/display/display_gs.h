#pragma once

#include <ArduinoJson.h>

void displayBegin(bool resetSettings);
bool displayIsEnabled();
void displayTick();
void displayReadSettings(JsonDocument& response);
void displayReadStatus(JsonDocument& response);
bool displaySaveSettings(JsonVariantConst request, String& error);
