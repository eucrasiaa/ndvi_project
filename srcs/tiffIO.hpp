#pragma once 
#include <expected>
#include <gdal.h>
#include <vector>
#include <array>
#include <string>
#include <optional>
#include <ranges>
#include "VecPair.hpp"
#include "tiffBandGroup.hpp"
#include "tiffFileUtils.hpp"

namespace tiffTools{
  template <typename T>
    constexpr GDALDataType gdalType() {
      if constexpr (std::is_same_v<T, uint8_t>)       return GDT_Byte;
      else if constexpr (std::is_same_v<T, int16_t>)  return GDT_Int16;
      else if constexpr (std::is_same_v<T, uint16_t>) return GDT_UInt16;
      else if constexpr (std::is_same_v<T, int32_t>)  return GDT_Int32;
      else if constexpr (std::is_same_v<T, uint32_t>) return GDT_UInt32;
      else if constexpr (std::is_same_v<T, float>)    return GDT_Float32;
      else if constexpr (std::is_same_v<T, double>)   return GDT_Float64;
      else static_assert(false, "Unsupported pixel type for GDALDataType");
    }
}

template <typename T>
struct Raster {
  std::vector<T> data;
  int width = 0;
  int height = 0;
  std::array<double, 6> geoTransform{};
  std::string crsWkt;
  std::optional<double> nodata;
  std::optional<HLS> bandEnum;
};
template <typename T>
struct std::formatter<Raster<T>> {
  constexpr auto parse(std::format_parse_context& ctx) {
    return ctx.begin();
  }
  auto format(const Raster<T>& r, std::format_context& ctx) const {
    return std::format_to(
      ctx.out(),
      "data (first 5 of {}): {}\n"
      "width: {}\n"
      "height: {}\n"
      "geoTransform: {}\n"
      "crsWkt: {}\n"
      "nodata: {}",
      r.data.size(),
      r.data | std::views::take(5),
      r.width,
      r.height,
      r.geoTransform,
      r.crsWkt,
      r.nodata ? std::to_string(*r.nodata) : "nullopt");
  }
};



template <typename T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest);

