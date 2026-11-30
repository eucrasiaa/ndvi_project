#pragma once 
#include <vector>
#include <array>
#include <string>
#include <optional>
template <typename T>
struct Raster {
  std::vector<T> data;
  int width = 0;
  int height = 0;
  std::array<double, 6> geoTransform{};
  std::string crsWkt;
  std::optional<double> nodata;
};


