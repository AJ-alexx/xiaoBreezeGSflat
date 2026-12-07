#pragma once

#include <algorithm>
#include <cmath>
#include <stdint.h>

namespace flat {

constexpr int MAP_WIDTH = 512, MAP_HEIGHT = 352, MAP_STRIDE = MAP_WIDTH/8;
constexpr double MAP_LAT_LIMIT = 85.0511287798066;
constexpr double MAP_CIRCUMFERENCE = 40030173.592041;

struct MapPoint { double x, y; };
struct MapView {
  int zoom = 0, width = 0, height = 0;
  double left = 0, top = 0, step = 1;
  bool valid = false;
};
struct MapImage {
  const uint8_t* pixels = nullptr;
  MapView view;
  char error[96] = {};
};

inline bool mapPosition(double lat, double lon) {
  return std::isfinite(lat) && std::isfinite(lon) &&
      std::abs(lat) <= MAP_LAT_LIMIT && std::abs(lon) <= 180;
}

inline MapPoint mapWorld(double lat, double lon, int zoom) {
  const double size = double(256U << zoom);
  const double radians = lat*3.14159265358979323846/180;
  return {(lon+180)/360*size,
          (1-std::asinh(std::tan(radians))/3.14159265358979323846)/2*size};
}

inline MapPoint mapPixel(const MapView& view, double lat, double lon) {
  auto point = mapWorld(lat, lon, view.zoom);
  const double size = double(256U << view.zoom);
  double dx = point.x-(view.left+view.width*view.step/2);
  dx -= std::floor(dx/size+0.5)*size;
  return {view.width/2.0+dx/view.step, (point.y-view.top)/view.step};
}

inline bool sameMap(const MapView& a, const MapView& b) {
  return a.valid == b.valid && a.zoom == b.zoom && a.width == b.width &&
      a.height == b.height && a.left == b.left && a.top == b.top && a.step == b.step;
}

inline MapView favoriteMap(double lat, double lon) {
  MapView view;
  if (!mapPosition(lat, lon)) return view;
  view.valid = true;
  view.zoom = 13;
  view.width = MAP_WIDTH;
  view.height = MAP_HEIGHT;
  const auto point = mapWorld(lat, lon, view.zoom);
  view.left = std::floor(point.x/64)*64-MAP_WIDTH/2;
  view.top = std::floor(point.y/64)*64-MAP_HEIGHT/2;
  return view;
}

inline MapView radarMap(double lat, double lon, float rangeKm) {
  MapView view;
  if (!mapPosition(lat, lon) || !std::isfinite(rangeKm) || rangeKm <= 0) return view;
  const double equator = MAP_CIRCUMFERENCE*std::cos(lat*3.14159265358979323846/180)/256;
  const double resolution = rangeKm*1000/140;
  view.zoom = std::max(0, std::min(17, int(std::floor(std::log2(equator/resolution)))));
  view.step = resolution/(equator/(1U << view.zoom));
  // At world scale a complete globe is enough; never request a bulk tile range.
  if (view.step > 1) return view;
  view.width = 448;
  view.height = MAP_HEIGHT;
  const auto point = mapWorld(lat, lon, view.zoom);
  view.left = point.x-211*view.step;
  view.top = point.y-194*view.step;
  view.valid = true;
  return view;
}

}  // namespace flat
