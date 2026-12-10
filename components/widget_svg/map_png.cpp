#include "widget_svg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define STBI_MALLOC(size) ((size) <= 524288 ? heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr)
#define STBI_REALLOC(pointer, size) ((size) <= 524288 ? heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr)
#define STBI_FREE(pointer) heap_caps_free(pointer)
#endif
#define STBI_ONLY_PNG
#define STBI_MAX_DIMENSIONS 256
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "plutovg-stb-image.h"
#pragma GCC diagnostic pop

namespace flat {
bool decodeMapTile(const void* png, size_t length, uint8_t* mono,
                   char* error, size_t errorSize) {
  const auto* bytes = static_cast<const uint8_t*>(png);
  const uint8_t signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (!png || !mono || length < 33 || length > 262144 ||
      memcmp(bytes, signature, sizeof(signature)) || memcmp(bytes+12, "IHDR", 4) ||
      bytes[16] || bytes[17] || bytes[18] != 1 || bytes[19] ||
      bytes[20] || bytes[21] || bytes[22] != 1 || bytes[23]) {
    snprintf(error, errorSize, "Kachel ist kein 256x256-PNG");
    return false;
  }
  int width = 0, height = 0, channels = 0;
  // Keep the native depth/channels: stb's optional conversion leaks its input
  // when the conversion allocation fails in the pinned decoder version.
  const bool sixteen = bytes[24] == 16;
  void* pixels = sixteen ?
      static_cast<void*>(stbi_load_16_from_memory(bytes, int(length), &width, &height, &channels, 0)) :
      static_cast<void*>(stbi_load_from_memory(bytes, int(length), &width, &height, &channels, 0));
  if (!pixels || width != 256 || height != 256 || channels < 1 || channels > 4) {
    stbi_image_free(pixels);
    snprintf(error, errorSize, "Karten-PNG ungueltig / PSRAM fehlt");
    return false;
  }
  const auto gray = [&](int x, int y) {
    const size_t base = size_t(y*256+x)*channels;
    const auto component = [&](int offset) {
      return sixteen ? static_cast<const stbi_us*>(pixels)[base+offset] >> 8 :
          int(static_cast<const stbi_uc*>(pixels)[base+offset]);
    };
    const int r = component(0), g = channels >= 3 ? component(1) : r;
    const int b = channels >= 3 ? component(2) : r;
    const int alpha = channels == 2 || channels == 4 ? component(channels-1) : 255;
    return (77*r+150*g+29*b)/256*alpha/255+255-alpha;
  };
  memset(mono, 0, 8192);
  for (int y = 0; y < 256; ++y) {
    for (int x = 0; x < 256; ++x) {
      const auto shade = gray(x, y);
      if (shade >= 205) continue;
      const bool interior = shade >= 100 && x && y && x < 255 && y < 255 &&
          gray(x-1, y) < 205 && gray(x+1, y) < 205 &&
          gray(x, y-1) < 205 && gray(x, y+1) < 205;
      if (!interior) mono[y*32+x/8] |= 0x80 >> (x & 7);
    }
  }
  stbi_image_free(pixels);
  return true;
}
}
