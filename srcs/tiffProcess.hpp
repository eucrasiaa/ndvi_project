#pragma once 
#include "tiffIO.hpp"
#include <optional>
#include <cstdio>
namespace tiffTools{

  namespace detail{

    

    template <GDALPixelType T>
    Raster<float> normalizedDiffImpl(const Raster<T>& a, const Raster<T>& b, std::span<const uint8_t> fmaskData);
    template <GDALPixelType T>
    Raster<float> normalizedDiffImpl_nomask(const Raster<T>& a, const Raster<T>& b);

    template <GDALPixelType T>
    Raster<float> normDiff_VECD(const Raster<T>& a, const Raster<T>& b, std::span<const uint8_t> fmaskData);
    
    template <GDALPixelType T>
    Raster<float> normDiffNoMask_VECD(const Raster<T>& a, const Raster<T>& b);

  }//detail

  template <GDALPixelType T, std::same_as<Raster<T>>... Rest>
  [[nodiscard]] std::optional<Raster<T>> computeDiff(const Raster<T>& first, const Raster<T>& second, const Rest&... rest){
    // bool sameSize = (first.width() == second.width() && first.height() == second.height()) && ((first.width() == rest.width() && first.height() == rest.height()) && ...);
    if (!first.areCompatible(second, rest...)) {
      return std::nullopt;
    }
    Raster<T> result = first;
    result -= second;
    ((result -= rest), ...);
    return result;
  }

  // template <GDALPixelType T, std::same_as<Raster<T>>... Rest>
  // [[nodiscard]] std::optional<Raster<T>> computeDiff(const Raster<T>& first, const Raster<T>& second, const Rest&... rest);
  
  template <GDALPixelType T>//, typename B>
  [[nodiscard]] std::optional<Raster<float>> normalizedDiff(const Raster<T>& a, const Raster<T>& b, const Raster<uint8_t>* fmask = nullptr) {
    if (!fmask) {
      if (!a.areCompatible(b)) {
        std::fputs("Incompatible rasters for normalized difference.\n", stderr);
        return std::nullopt;
      }
      return detail::normalizedDiffImpl_nomask(a, b);
    }

    if (!a.areCompatible(b, *fmask)) {
      std::fputs("Incompatible rasters for normalized difference.\n", stderr);
      return std::nullopt;
    }
    std::span<const uint8_t> mask_span{fmask->data};
    return detail::normalizedDiffImpl(a, b, mask_span); 
  }
}
