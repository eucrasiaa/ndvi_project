#include "tiffProcess.hpp"
#include "tiffBandUtils.hpp"
namespace tiffTools{

  namespace detail{
    template <GDALPixelType T>
    Raster<float> normalizedDiffImpl(const Raster<T>& a, const Raster<T>& b, std::span<const uint8_t> fmaskData){
      Raster<float> out = a.template cloneWOData<float>(true);
      constexpr T GDALNULLVAL = -9999;
      constexpr float GDALNULLVAL_f = -9999.0;
      for (size_t i = 0; i < fmaskData.size(); ++i) {
        float val_a = static_cast<float>(a.data[i]);
        float val_b = static_cast<float>(b.data[i]);
        float sum = val_a + val_b;
        float diff = val_a - val_b;
        // bool is_invalid = mask::isMasked(fmaskData[i]) || (a.data[i] == GDALNULLVAL) || (b.data[i] == GDALNULLVAL) || (sum == 0.0f);
        bool is_invalid = mask::isMasked(fmaskData[i]) || Raster<T>::isNoData(a.data[i], a.nodata) || Raster<T>::isNoData(b.data[i], b.nodata) || (sum==0.0f);
        
        float ndvi = std::clamp(diff / sum, -1.0f, 1.0f);
        // float ndvi = diff / sum;
        out.data[i] = is_invalid ? GDALNULLVAL_f : ndvi;
      }

      out.nodata = GDALNULLVAL_f; 
      out.bandEnum = std::nullopt;
      return out;
      // for (size_t i = 0; i < fmaskData.size(); ++i) {
      //   if (mask::isMasked(fmaskData[i]) || a[i] == GDALNULLVAL || b[i] == GDALNULLVAL || (a[i] + b[i]) == 0) {  
      //     out.data[i] = GDALNULLVAL_f; std::numeric_limits<float>::quiet_NaN();
      //   }
      //   else{
      //     out.data[i] = (float(a[i]) - b[i]) / (float(a[i]) + b[i]);
      //   }
      //
      // }
    }
  template <GDALPixelType T>
    Raster<float> normalizedDiffImpl_nomask(const Raster<T>& a, const Raster<T>& b){
      Raster<float> out = a.template cloneWOData<float>(true);
      constexpr T GDALNULLVAL = -9999;
      constexpr float GDALNULLVAL_f = -9999.0;
      for (size_t i = 0; i < b.data.size(); ++i) {
        float val_a = static_cast<float>(a.data[i]);
        float val_b = static_cast<float>(b.data[i]);
        float sum = val_a + val_b;
        float diff = val_a - val_b;
        // bool is_invalid = (a.data[i] == GDALNULLVAL) || (b.data[i] == GDALNULLVAL) || (sum == 0.0f);
        
        bool is_invalid = Raster<T>::isNoData(a.data[i], a.nodata) || Raster<T>::isNoData(b.data[i], b.nodata) || (sum==0.0f);
        // float ndvi = diff / sum;
        float ndvi = std::clamp(diff / sum, -1.0f, 1.0f);
        out.data[i] = is_invalid ? GDALNULLVAL_f : ndvi;
      }

      out.nodata = GDALNULLVAL_f; 
      out.bandEnum = std::nullopt;
      return out;
    }

    template <GDALPixelType T>
    __attribute__((noinline, optimize("no-trapping-math")))
    Raster<float> normDiff_VECD(const Raster<T>& a, const Raster<T>& b, std::span<const uint8_t> fmaskData) {
      Raster<float> out = a.cloneWOData(true);
      constexpr T GDALNULLVAL = -9999;
      constexpr float GDALNULLVAL_f = -9999.0f;
      const auto* __restrict pa = a.data.data();
      const auto* __restrict pb = b.data.data();
      const uint8_t* __restrict pfmask = fmaskData.data();
      float* __restrict pout = out.data.data();
      const size_t n = a.data.size();
//checked in godbolt with -O3 -march=haswell it proper vectorizes
#pragma omp parallel for simd schedule(static) if(n > 65536)
      for (size_t i = 0; i < n; ++i) {
        float val_a = static_cast<float>(pa[i]);
        float val_b = static_cast<float>(pb[i]);
        float sum = val_a + val_b;
        float diff = val_a - val_b;
        float ndvi = diff / sum;
        bool is_invalid = mask::isMasked(pfmask[i]) |
          (pa[i] == GDALNULLVAL) |
          (pb[i] == GDALNULLVAL) |
          (sum == 0.0f);
        pout[i] = is_invalid ? GDALNULLVAL_f : ndvi;
      }
      return out;
    }


    template <GDALPixelType T>
    __attribute__((noinline, optimize("no-trapping-math")))
    Raster<float> normDiffNoMask_VECD(const Raster<T>& a, const Raster<T>& b) {
      Raster<float> out = a.cloneWOData(true);
      constexpr T GDALNULLVAL = -9999;
      constexpr float GDALNULLVAL_f = -9999.0f;
      const auto* __restrict pa = a.data.data();
      const auto* __restrict pb = b.data.data();
      float* __restrict pout = out.data.data();
      const size_t n = a.data.size();

#pragma omp parallel for simd schedule(static) if(n > 65536)
      for (size_t i = 0; i < n; ++i) {
        float val_a = static_cast<float>(pa[i]);
        float val_b = static_cast<float>(pb[i]);
        float sum = val_a + val_b;
        float diff = val_a - val_b;
        float ndvi = diff / sum;
        bool is_invalid = (pa[i] == GDALNULLVAL) | (pb[i] == GDALNULLVAL) | (sum == 0.0f);
        pout[i] = is_invalid ? GDALNULLVAL_f : ndvi;
      }

      return out;
    }


    template Raster<float>  normalizedDiffImpl<float>(const Raster<float>&, const Raster<float>&, std::span<const uint8_t>);
    template Raster<float>  normalizedDiffImpl<uint16_t>(const Raster<uint16_t>&, const Raster<uint16_t>&, std::span<const uint8_t>);
    template Raster<float>  normalizedDiffImpl<int16_t>(const Raster<int16_t>&, const Raster<int16_t>&, std::span<const uint8_t>);
    template Raster<float>  normalizedDiffImpl<uint8_t>(const Raster<uint8_t>&, const Raster<uint8_t>&, std::span<const uint8_t>);

    template Raster<float>  normalizedDiffImpl_nomask<float>(const Raster<float>&, const Raster<float>&);
    template Raster<float>  normalizedDiffImpl_nomask<uint16_t>(const Raster<uint16_t>&, const Raster<uint16_t>&);
    template Raster<float>  normalizedDiffImpl_nomask<int16_t>(const Raster<int16_t>&, const Raster<int16_t>&);
    template Raster<float>  normalizedDiffImpl_nomask<uint8_t>(const Raster<uint8_t>&, const Raster<uint8_t>&);

  }//detail
  



}//tiff traits

  // template <GDALPixelType T, typename B>
  // std::optional<Raster<T>> normalizedDiff(const Raster<T>& a, const Raster<T>& b, const Raster<uint8_t>* fmask = nullptr) {



