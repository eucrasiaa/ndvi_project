#pragma once 
#include "tiffBandGroup.hpp"
#include "tiffIO.hpp"
#include <optional>
namespace tiffTools{


  constexpr float HLS_REFLECTANCE_SCALE_FACTOR = 0.0001f; 
  struct RGBStretchOptions {
    float scaleFactor = HLS_REFLECTANCE_SCALE_FACTOR;
    double lowPercentile = 0.02; // for percentile default bottom is 2%
    double highPercentile = 0.98; // for percentile default top is 98%
    bool excludeMaskedFromStats = true;  //
    bool zeroMaskedOutput = false; // true? masked pixels -> black on rgb
    std::optional<double> outNoData = 0.0;
  }; 


  struct BandStats {
    double mean = 0.0, min = 0.0, max = 0.0, validRatio = 0.0;
  };

  [[nodiscard]] inline BandStats computeStats(const Raster<float>& r) {
    double sum = 0.0;
    double lo = std::numeric_limits<double>::infinity();
    double hi = -std::numeric_limits<double>::infinity();
    std::size_t valid = 0;
    for (float v : r.data) {
      if (std::isnan(v) || Raster<float>::isNoData(v, r.nodata)) continue;
      sum += v;
      lo = std::min(lo, static_cast<double>(v));
      hi = std::max(hi, static_cast<double>(v));
      ++valid;
    }
    if (valid == 0) return {};
    return {
      .mean = sum / static_cast<double>(valid),
      .min = lo,
      .max = hi,
      .validRatio = static_cast<double>(valid) / static_cast<double>(r.data.size())
    };
  }

  namespace detail{

    // https://lpdaac.usgs.gov/documents/1698/HLS_User_Guide_V2.pdf
    // https://hls.gsfc.nasa.gov/products-description/s30/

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
          std::print(stderr, "incompatible for normalizedDiff\n");
          return std::nullopt;
        }
        return detail::normalizedDiffImpl_nomask(a, b);
      }

      if (!a.areCompatible(b, *fmask)) {
        std::print(stderr, "incompatible for normalizedDiff\n");
        return std::nullopt;
      }
      std::span<const uint8_t> mask_span{fmask->data};
      return detail::normalizedDiffImpl(a, b, mask_span); 
    }


  namespace detail{

    //"Percentile Contrast Stretch" mask invalid + filter blockers. build a histogram, clip percentiles!!!
    // then scale remaining values where 2%=0  98%=255 for colour

    template <tiffTools::GDALPixelType T>
      requires std::integral<T> // if  its already scaled the static cast to a slot would set it all to 0 basically. dont wanna process floats
      [[nodiscard]] std::pair<float, float> computePercentileBounds(const Raster<T>& band, const Raster<uint8_t>& fmask, const tiffTools::RGBStretchOptions& opts){
        // "high as 1.6 in the visible bands ...  . If the surface reflectance value of a pixel is below -0.2, a NO_DATA value of -9999 is used"
        // https://registry.opendata.aws/nasa-hlsl30/
        // surface reflectance range of [-0.2, 1.6] ->   *10000 cause lambert refleectance stuff? ->  [-2000, 16000]
        constexpr int MIN_BAND_VALUE = -2000;
        constexpr int MAX_BAND_VALUE = 16000;
        constexpr std::size_t HISTO_SIZE = MAX_BAND_VALUE - MIN_BAND_VALUE + 1;
        // because values can only fall between -2000 and 16000, prealloc the the math
        std::vector<std::size_t> hist(HISTO_SIZE, 0);
        std::size_t validCount = 0;

        for (auto [val, mask] : std::views::zip(band.data, fmask.data)) {
          // all the reasons data might be excluded
          if (Raster<T>::isNoData(val, band.nodata) || Raster<uint8_t>::isNoData(mask, fmask.nodata)) {
            continue;
          }
          if (opts.excludeMaskedFromStats && tiffTools::mask::isMasked(mask)) {
            continue;
          }

          const int dn = static_cast<int>(val);
          const int clamped = std::clamp(dn, MIN_BAND_VALUE, MAX_BAND_VALUE);
          ++hist[static_cast<std::size_t>(clamped - MIN_BAND_VALUE)];
          ++validCount;
        }

        if(validCount==0){
          std::print(stderr, "not a single valid pix? {}\n", fileUtils::toString(band.bandEnum.value_or(HLS::COUNT)) );
          return {MIN_BAND_VALUE * opts.scaleFactor, MAX_BAND_VALUE * opts.scaleFactor};
        }
        // maybe weird if lowPercent/highPercent = 0.0/1.0. idk i dont have this usecase lol 
        // 2% is just the sum*2 rather than some fancy algo histogram stuff calc
        const auto lowTarget = static_cast<std::size_t>(validCount * opts.lowPercentile);
        const auto highTarget = static_cast<std::size_t>(validCount * opts.highPercentile);
        std::size_t cumulative = 0;
        int lowDn = MIN_BAND_VALUE;
        int highDn = MAX_BAND_VALUE;
        bool foundLow = false;
        for (std::size_t i = 0; i < HISTO_SIZE; ++i) {
          if (hist[i] == 0) continue;  
          cumulative += hist[i];
          if (!foundLow && cumulative >= lowTarget) {
            lowDn = static_cast<int>(i) + MIN_BAND_VALUE;
            foundLow = true;
          }
          if (cumulative >= highTarget) {
            highDn = static_cast<int>(i) + MIN_BAND_VALUE;
            break;
          }
        }

        float minRefl = static_cast<float>(lowDn) * opts.scaleFactor;
        float maxRefl = static_cast<float>(highDn) * opts.scaleFactor;

        if (maxRefl <= minRefl) {
          maxRefl = minRefl + opts.scaleFactor;
        }

        return {minRefl, maxRefl};
      }

    // template <tiffTools::GDALPixelType T>
    // [[nodiscard]] std::pair<float, float> computePercentileBounds(const Raster<T>& band, const Raster<uint8_t>& fmask, const RGBStretchOptions& opts);

    template <tiffTools::GDALPixelType T> 
      [[nodiscard]] Raster<uint8_t> stretchChannel(const Raster<T>& band, const Raster<uint8_t>& fmask, const tiffTools::RGBStretchOptions& opts){
        auto out = band.template cloneWOData<uint8_t>(true);
        out.nodata = opts.outNoData;
        out.bandEnum = std::nullopt;

        const auto [minRefl, maxRefl] = computePercentileBounds(band, fmask, opts);
        const float invRange = 255.0f / (maxRefl - minRefl);
        const uint8_t ndVal = static_cast<uint8_t>(opts.outNoData.value_or(0.0));

        const float minOut = (opts.outNoData && *opts.outNoData == 0.0) ? 1.0f : 0.0f;
        const float maxOut = (opts.outNoData && *opts.outNoData == 255.0) ? 254.0f : 255.0f;

        for (auto [dn, mask, dst] : std::views::zip(band.data, fmask.data, out.data)) {
          if (Raster<T>::isNoData(dn, band.nodata) || Raster<uint8_t>::isNoData(mask, fmask.nodata)) {
            // dst = ndVal;
            continue;
          }
          if (opts.zeroMaskedOutput && tiffTools::mask::isMasked(mask)) {
            dst = ndVal;
            continue;
          }

          const float reflectance = static_cast<float>(dn) * opts.scaleFactor;
          const float stretched = (reflectance - minRefl) * invRange;
          dst = static_cast<uint8_t>(std::lround(std::clamp(stretched, minOut, maxOut)));
        }

        return out;
      }

    // template <tiffTools::GDALPixelType T> 
    // [[nodiscard]] Raster<uint8_t> stretchChannel(const Raster<T>& band, const Raster<uint8_t>& fmask, const RGBStretchOptions& opts);
  }



  //buildRGB is not combining 3 bands into 1 tiff!!!! Critical!!! 
  //it does the HLS formatting reqs like the percentile contrast stretch, and the scale factor stuff + masking
  template <tiffTools::GDALPixelType T = int16_t>
    [[nodiscard]] std::expected<std::array<Raster<uint8_t>, 3>, std::string> buildRGB(const Raster<T>& red, const Raster<T>& green, const Raster<T>& blue, const Raster<uint8_t>& fmask, const RGBStretchOptions& opts = {}) {
      if (!red.isValid() || !green.isValid() || !blue.isValid() || !fmask.isValid()) {
        return std::unexpected("One or more input rasters have invalid dimensions or buffer sizes.");
      }
      if (!red.areCompatible(green, blue, fmask)) {
        return std::unexpected("Red, Green, Blue, and Fmask rasters must share identical dimensions.");
      }
      return std::array<Raster<uint8_t>, 3>{
        detail::stretchChannel(red, fmask, opts),
          detail::stretchChannel(green, fmask, opts),
          detail::stretchChannel(blue, fmask, opts)
      };
    }

}//tifftools 
