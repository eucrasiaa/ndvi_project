#include "tiffIO.hpp"
#include "internalTiffToolsInit.hpp"
#include "tiffCrop.hpp"
#include "tiffFileUtils.hpp"
#include "tiffTools.hpp"
#include <gdal_dataset.h>

template <tiffTools::GDALPixelType T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest, HLS band){

  std::string_view base = uri;
  // cut extensiion
  if (base.ends_with(".tif")) {
    base.remove_suffix(4); // "...v2.0.B11"
    if (auto lastDot = base.rfind('.'); lastDot != std::string_view::npos) {
      base = base.substr(0, lastDot + 1); // cuut path 
    }
  }
  // now  form of .v2. !
  std::string targetPath = std::format("{}{}.tif", base, tiffTools::fileUtils::toString(band));
  return readWindow<T>(targetPath, areaOfInterest);
}


template <tiffTools::GDALPixelType T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest){
  tiffTools::init();
  std::string targetPath(uri);
  // let try local files anyways 
  if (uri.starts_with("/vsicurl/")){
    auto lastSlash = uri.find_last_of('/');
    if (lastSlash != std::string_view::npos) {
      std::filesystem::path cachedFile = std::filesystem::path(tiffTools::detail::configValue().tiffCache) / uri.substr(lastSlash + 1);
      if (std::filesystem::exists(cachedFile)) {
        std::print(stderr, "trying cache, actually!\n");
        targetPath = cachedFile.string();
      }
    }
    if (targetPath.starts_with("/vsicurl/") && !tiffTools::detail::isGDALConfigSet()) {
      return std::unexpected("no api token set? unable to proceed\n");
    }
  // } && !tiffTools::detail::isGDALConfigSet()){
  //   return std::unexpected("no api token set? unable to proceed\n");
  }
  // GDALDatasetUniquePtr ds(GDALDataset::Open(std::string(uri).c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));


GDALDatasetUniquePtr ds(GDALDataset::Open(std::string(targetPath).c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
if (!ds) return std::unexpected(std::string("Open failed: ") + CPLGetLastErrorMsg());

    // auto outVecs = getCTFromDataset(ds).and_then(
    //     [&areaOfInterest](auto&& ctExptd)-> std::expected<VecPair, std::string_view>{
    //     // if (!ctExptd) { return std::unexpected("dataset lacks spatial reference (incompPixWin)"); }
  auto win = tiffTools::computePixelWindow(*ds, areaOfInterest);
  if (!win) return std::unexpected(std::string(win.error()));
  Raster<T> out;
  out.width  = win->width;
  out.height = win->height;
  out.data.resize(static_cast<size_t>(win->width) * win->height);

  out.bandEnum = tiffTools::fileUtils::int_splitTitleADV(uri).and_then(&tiffTools::fileUtils::fileInfo::bandEnum);


if (uri.ends_with(".tif")) {
  uri.remove_suffix(4); // "...v2.0.B11"
  if (auto lastDot = uri.rfind('.'); lastDot != std::string_view::npos) {
    auto bandStr = uri.substr(lastDot + 1); // "B11"
    std::print("band:{} ", bandStr);  
    out.bandEnum = tiffTools::fileUtils::parseHLSBand(bandStr);
  }
}


  // out.bandEnum = tiffTools::fileUtils::int_splitTitleADV(uri).and_then([](tiffTools::fileUtils::fileInfo val){return val.bandEnum;});
  std::array<double, 6> gt{};
  ds->GetGeoTransform(gt.data());
  out.geoTransform = gt;
  out.geoTransform[0] = gt[0] + win->xOff * gt[1] + win->yOff * gt[2];
  out.geoTransform[3] = gt[3] + win->xOff * gt[4] + win->yOff * gt[5];

  if (const auto* srs = ds->GetSpatialRef()) {
    char* wkt = nullptr;
    srs->exportToWkt(&wkt);
    if (wkt) { out.crsWkt = wkt; CPLFree(wkt); }
  }
  GDALRasterBand* band = ds->GetRasterBand(1);
  int hasNoData = 0;
  double nd = band->GetNoDataValue(&hasNoData);
  if (hasNoData) out.nodata = nd;
  CPLErr err = band->RasterIO(
      GF_Read, win->xOff, win->yOff, win->width, win->height,
      out.data.data(), win->width, win->height,
       // gdalType<T>() maps int16_t->GDT_Int16, uint8_t->GDT_Byte, float->GDT_Float32
      tiffTools::gdalType<T>(), 0, 0);
  if (err != CE_None) return std::unexpected(std::string("RasterIO failed: ") + CPLGetLastErrorMsg());
// trust ds to auto close
  return out; 
}

template std::expected<Raster<uint8_t>, std::string> readWindow<uint8_t>(std::string_view, const VecPair&);
template std::expected<Raster<int16_t>, std::string> readWindow<int16_t>(std::string_view, const VecPair&);
template std::expected<Raster<uint16_t>, std::string> readWindow<uint16_t>(std::string_view, const VecPair&);
template std::expected<Raster<int32_t>, std::string> readWindow<int32_t>(std::string_view, const VecPair&);
template std::expected<Raster<uint32_t>, std::string> readWindow<uint32_t>(std::string_view, const VecPair&);
template std::expected<Raster<float>, std::string> readWindow<float>(std::string_view, const VecPair&);
template std::expected<Raster<double>, std::string> readWindow<double>(std::string_view, const VecPair&);






// template <tiffTools::GDALPixelType T>
// requires std::integral<T> // if  its already scaled the static cast to a slot would set it all to 0 basically. dont wanna process floats
// [[nodiscard]] std::pair<float, float> computePercentileBounds(const Raster<T>& band, const Raster<uint8_t>& fmask, const tiffTools::RGBStretchOptions& opts){
//   // "high as 1.6 in the visible bands ...  . If the surface reflectance value of a pixel is below -0.2, a NO_DATA value of -9999 is used"
//   // https://registry.opendata.aws/nasa-hlsl30/
//   // surface reflectance range of [-0.2, 1.6] ->   *10000 cause lambert refleectance stuff? ->  [-2000, 16000]
//   constexpr int MIN_BAND_VALUE = -2000;
//   constexpr int MAX_BAND_VALUE = 16000;
//   constexpr std::size_t HISTO_SIZE = MAX_BAND_VALUE - MIN_BAND_VALUE + 1;
//   // because values can only fall between -2000 and 16000, prealloc the the math
//   std::vector<std::size_t> hist(HISTO_SIZE, 0);
//   std::size_t validCount = 0;
//
//   for (auto [val, mask] : std::views::zip(band.data, fmask.data)) {
//     // all the reasons data might be excluded
//     if (Raster<T>::isNoData(val, band.nodata) || Raster<uint8_t>::isNoData(mask, fmask.nodata)) {
//       continue;
//     }
//     if (opts.excludeMaskedFromStats && tiffTools::mask::isMasked(mask)) {
//       continue;
//     }
//
//     const int dn = static_cast<int>(val);
//     const int clamped = std::clamp(dn, MIN_BAND_VALUE, MAX_BAND_VALUE);
//     ++hist[static_cast<std::size_t>(clamped - MIN_BAND_VALUE)];
//     ++validCount;
//   }
//
//   if(validCount==0){
//     std::print(stderr, "not a single valid pix? if this hits maybe its a worthwhile check but idk\n");
//   }
//   // maybe weird if lowPercent/highPercent = 0.0/1.0. idk i dont have this usecase lol 
//   // 2% is just the sum*2 rather than some fancy algo histogram stuff calc
//   const auto lowTarget = static_cast<std::size_t>(validCount * opts.lowPercentile);
//   const auto highTarget = static_cast<std::size_t>(validCount * opts.highPercentile);
//   std::size_t cumulative = 0;
//   int lowDn = MIN_BAND_VALUE;
//   int highDn = MAX_BAND_VALUE;
//   bool foundLow = false;
//   for (std::size_t i = 0; i < HISTO_SIZE; ++i) {
//     if (hist[i] == 0) continue;  
//     cumulative += hist[i];
//     if (!foundLow && cumulative >= lowTarget) {
//       lowDn = static_cast<int>(i) + MIN_BAND_VALUE;
//       foundLow = true;
//     }
//     if (cumulative >= highTarget) {
//       highDn = static_cast<int>(i) + MIN_BAND_VALUE;
//       break;
//     }
//   }
//
//   float minRefl = static_cast<float>(lowDn) * opts.scaleFactor;
//   float maxRefl = static_cast<float>(highDn) * opts.scaleFactor;
//
//   if (maxRefl <= minRefl) {
//     maxRefl = minRefl + opts.scaleFactor;
//   }
//
//   return {minRefl, maxRefl};
// }

//
// template <tiffTools::GDALPixelType T> 
// [[nodiscard]] Raster<uint8_t> stretchChannel(const Raster<T>& band, const Raster<uint8_t>& fmask, const tiffTools::RGBStretchOptions& opts){
//   auto out = band.template cloneWOData<uint8_t>(true);
//   out.nodata = opts.outNoData;
//   out.bandEnum = std::nullopt;
//
//   const auto [minRefl, maxRefl] = computePercentileBounds(band, fmask, opts);
//   const float invRange = 255.0f / (maxRefl - minRefl);
//   const uint8_t ndVal = static_cast<uint8_t>(opts.outNoData.value_or(0.0));
//
//   for (auto [dn, mask, dst] : std::views::zip(band.data, fmask.data, out.data)) {
//     if (Raster<T>::isNoData(dn, band.nodata) || Raster<uint8_t>::isNoData(mask, fmask.nodata)) {
//       dst = ndVal;
//       continue;
//     }
//     if (opts.zeroMaskedOutput && tiffTools::mask::isMasked(mask)) {
//       dst = ndVal;
//       continue;
//     }
//
//     const float reflectance = static_cast<float>(dn) * opts.scaleFactor;
//     const float stretched = (reflectance - minRefl) * invRange;
//     dst = static_cast<uint8_t>(std::lround(std::clamp(stretched, 0.0f, 255.0f)));
//   }
//
//   return out;
// }
//
