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
  concept GDALPixelType = std::same_as<T, uint8_t>  || std::same_as<T, int16_t>  || std::same_as<T, uint16_t> || std::same_as<T, int32_t>  || std::same_as<T, uint32_t> || std::same_as<T, float> || std::same_as<T, double>;

  // template <typename T>
  //   constexpr GDALDataType gdalType() {
  //     if constexpr (std::is_same_v<T, uint8_t>)       return GDT_Byte;
  //     else if constexpr (std::is_same_v<T, int16_t>)  return GDT_Int16;
  //     else if constexpr (std::is_same_v<T, uint16_t>) return GDT_UInt16;
  //     else if constexpr (std::is_same_v<T, int32_t>)  return GDT_Int32;
  //     else if constexpr (std::is_same_v<T, uint32_t>) return GDT_UInt32;
  //     else if constexpr (std::is_same_v<T, float>)    return GDT_Float32;
  //     else if constexpr (std::is_same_v<T, double>)   return GDT_Float64;
  //     else static_assert(false, "Unsupported pixel type for GDALDataType");
  //   }
  template <GDALPixelType T>
    constexpr GDALDataType gdalType() {
      if constexpr (std::same_as<T, uint8_t>)       return GDT_Byte;
      else if constexpr (std::same_as<T, int16_t>)  return GDT_Int16;
      else if constexpr (std::same_as<T, uint16_t>) return GDT_UInt16;
      else if constexpr (std::same_as<T, int32_t>)  return GDT_Int32;
      else if constexpr (std::same_as<T, uint32_t>) return GDT_UInt32;
      else if constexpr (std::same_as<T, float>)    return GDT_Float32;
      else if constexpr (std::same_as<T, double>)    return GDT_Float64;
      else static_assert(false, "Unsupported pixel type for GDALDataType");
    }
}

// template <typename T, typename... AllowedTypes>
// concept OneOf = (std::same_as<T, AllowedTypes> || ...);



template <tiffTools::GDALPixelType T>
struct Raster {
  std::vector<T> data;
  int width = 0;
  int height = 0;
  std::array<double, 6> geoTransform{};
  std::string crsWkt;
  std::optional<double> nodata;
  std::optional<HLS> bandEnum;
  bool isValid() const {
    return width > 0 && height > 0 && data.size() == static_cast<size_t>(width) * height;
  }

  
  bool isNoData(T val, std::optional<double> nd) { 
    if (!nd) return false;  
    if constexpr (std::floating_point<T>) {  
      if (std::isnan(*nd)) return std::isnan(val);  
    }  
    return static_cast<double>(val) == *nd;  
  };
  
  Raster<T>& operator-=(const Raster<T>& rhs) {
    if (!nodata) nodata=rhs.nodata;
    const T outNoData = static_cast<T>(nodata.value_or(0.0));

    // 2. Transform in-place
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (isNoData(data[i], nodata) || isNoData(rhs.data[i], rhs.nodata)) {
            data[i] = outNoData;
        } else if constexpr (std::unsigned_integral<T>) {
            data[i] = (data[i] > rhs.data[i]) ? (data[i] - rhs.data[i]) : T{0};
        } else {
            data[i] -= rhs.data[i];
        }
    }
    return *this;
}


  template <typename... Ts>
    bool areCompatible(const Raster<Ts>&... rest) const {
      //check ourselves first
      if (this->data.empty() || this->data.data() == nullptr) {
        return false;
      }
      return ((this->width == rest.width && this->height == rest.height && !rest.data.empty() && rest.data.data() != nullptr) && ...);
    }
  // [[nodiscard]] Raster<T> cloneWOData(bool reserveVec=false) const{
  //   Raster<T> copy{
  //     .width = this->width,
  //     .height = this->height,
  //     .geoTransform = this->geoTransform,
  //     .crsWkt = this->crsWkt,
  //     .nodata = this->nodata,
  //     .bandEnum = this->bandEnum
  //   }; 
  //   if (reserveVec && (width > 0) && (height > 0)) {
  //     copy.data.resize(static_cast<size_t>(width) * height);
  //   }
  //   return copy; 
  // }
  template <typename U = T>
    [[nodiscard]] Raster<U> cloneWOData(bool reserveVec = false) const {
      Raster<U> copy;
      copy.width        = this->width;
      copy.height       = this->height;
      copy.geoTransform = this->geoTransform;
      copy.crsWkt       = this->crsWkt;
      copy.nodata       = this->nodata;
      copy.bandEnum     = this->bandEnum;

      if (reserveVec && width > 0 && height > 0) {
        copy.data.resize(static_cast<size_t>(width) * height);
      }
      return copy;
    }

  bool operator==(const Raster& other) const {
    if (width != other.width || height != other.height ||
        bandEnum != other.bandEnum || crsWkt != other.crsWkt) {
      return false;  
    }
    if (nodata.has_value() != other.nodata.has_value()) return false;
    if (nodata.has_value()) {
      const bool bothNan = std::isnan(*nodata) && std::isnan(*other.nodata);
      if (!bothNan && *nodata != *other.nodata) return false;
    }
    constexpr double eps = 1e-9;
    for (size_t i = 0; i < 6; ++i) {
      if (std::abs(geoTransform[i] - other.geoTransform[i]) > eps) {
        return false;
      }
    }
    // if constexpr (std::floating_point<T>) {
    //   return std::ranges::equal(data, other.data, [](T a, T b) {
    //     return (std::isnan(a) && std::isnan(b)) || a == b;
    //   });
    // } else {
    //   return data == other.data;
    // }
  }
}; 
// #include <type_traits>
// template <typename T, std::same_as<Raster<T>> First, std::same_as<Raster<T>>... Rest>
// bool areCompatible(const First& first, const Rest&... rest) {
//
//   return ((first.width == rest.width && first.height == rest.height) && ...);
//   // if (width != other.width || height != other.height){
//   //   return false; 
//   // }
//   // if (this->data.empty() || other.data.empty()) {
//   //   return false;
//   // }
//   // if (this->data.data() == nullptr || other.data.data() == nullptr) {
//   //   return false;
//   // }
//   return true;
// }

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



template <tiffTools::GDALPixelType T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest);


template <tiffTools::GDALPixelType T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest, HLS band);
