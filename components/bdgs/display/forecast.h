#pragma once
#include "forecast_model.h"
void forecastBegin();
void forecastRead(flat::Forecast& result, double latitude, double longitude);
