#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

namespace flat {

bool prepareWidgetSvg(std::string& svg, char* error, size_t errorSize);
bool renderWidgetSvg(const std::string& svg, uint8_t* gray, int width, int height,
                     char* error, size_t errorSize);
bool widgetFonts(const void* regular, size_t regularSize, const void* bold, size_t boldSize);

}
