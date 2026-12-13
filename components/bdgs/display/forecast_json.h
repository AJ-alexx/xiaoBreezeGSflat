#pragma once
#include "forecast_model.h"
namespace flat {
bool parseForecast(char* json, size_t length, int64_t now, Forecast& result,
                   char* error, size_t errorSize,
                   int elevationM = INT16_MIN, bool siteForecast = false);
// Like parseForecast, also extracting at most the first local day's winds.
// Neither output changes on failure.
bool parseForecastWithToday(char* json, size_t length, int64_t now, Forecast& result,
                            ForecastToday& today, char* error, size_t errorSize,
                            int elevationM = INT16_MIN, bool siteForecast = false);
}
