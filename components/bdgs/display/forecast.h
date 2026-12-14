#pragma once
#include "forecast_model.h"
void forecastBegin();
void forecastRead(flat::Forecast& result, double latitude, double longitude);
// Why the latest launch-site forecast did not load; empty after a success.
void forecastSiteNote(char* output, size_t size);
