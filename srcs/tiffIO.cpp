#include "tiffIO.hpp"
#include "internalTiffToolsInit.hpp"
#include "tiffCrop.hpp"
#include "tiffFileUtils.hpp"
#include "tiffTools.hpp"
#include <gdal_dataset.h>

template <typename T>
std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest){
  if(!tiffTools::detail::isGDALInitialized()){
    tiffTools::init();
  }
  // let try local files anyways 
  if (uri.starts_with("/vsicurl/") && !tiffTools::detail::isGDALConfigSet()){
    return std::unexpected("no api token set? unable to proceed\n");
  }
  GDALDatasetUniquePtr ds(GDALDataset::Open(std::string(uri).c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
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
