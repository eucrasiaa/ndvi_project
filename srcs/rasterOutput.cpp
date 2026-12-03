#include "rasterOutput.hpp"
#include "tiffCrop.hpp"

#include <gdal_alg.h>
#include <gdal_priv.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>

namespace hls {
namespace {

constexpr float kNoData = -9999.0f;

std::string gdalError(std::string_view operation) {
  return std::string(operation) + ": " + CPLGetLastErrorMsg();
}

}

std::expected<RasterStats, std::string> clipToAoi(Raster<float>& raster,
                                                  const VecPair& aoi) {
  if (!raster.isValid() || raster.crsWkt.empty()) {
    return std::unexpected("NDVI raster is missing valid dimensions or a CRS");
  }

  OGRSpatialReference sourceSrs;
  if (sourceSrs.importFromEPSG(4326) != OGRERR_NONE) {
    return std::unexpected("Could not initialize the AOI coordinate reference system");
  }
  sourceSrs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

  OGRSpatialReference targetSrs;
  if (targetSrs.SetFromUserInput(raster.crsWkt.c_str()) != OGRERR_NONE) {
    return std::unexpected("Could not parse the NDVI raster CRS");
  }
  targetSrs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

  std::unique_ptr<OGRCoordinateTransformation, tiffTools::CTDeleter> transform(
      OGRCreateCoordinateTransformation(&sourceSrs, &targetSrs));
  if (!transform) {
    return std::unexpected("Could not transform the AOI to the raster CRS");
  }

  OGRLinearRing ring;
  for (std::size_t i = 0; i < aoi.first.size(); ++i) {
    ring.addPoint(aoi.first[i], aoi.second[i]);
  }
  OGRPolygon polygon;
  if (polygon.addRing(&ring) != OGRERR_NONE ||
      polygon.transform(transform.get()) != OGRERR_NONE) {
    return std::unexpected("Could not transform the AOI polygon");
  }

  GDALDriver* memoryDriver = GetGDALDriverManager()->GetDriverByName("MEM");
  if (!memoryDriver) {
    return std::unexpected("GDAL MEM driver is unavailable");
  }
  GDALDatasetUniquePtr maskDataset(
      memoryDriver->Create("", raster.width, raster.height, 1, GDT_Byte, nullptr));
  if (!maskDataset) {
    return std::unexpected(gdalError("Could not create an AOI mask raster"));
  }
  auto transformValues = raster.geoTransform;
  if (maskDataset->SetGeoTransform(transformValues.data()) != CE_None ||
      maskDataset->SetProjection(raster.crsWkt.c_str()) != CE_None) {
    return std::unexpected(gdalError("Could not set AOI mask georeferencing"));
  }

  GDALRasterBand* maskBand = maskDataset->GetRasterBand(1);
  if (!maskBand || maskBand->Fill(0) != CE_None) {
    return std::unexpected(gdalError("Could not initialize AOI mask"));
  }
  const int bandNumber = 1;
  const double burnValue = 1.0;
  OGRGeometryH geometryHandle = &polygon;
  if (GDALRasterizeGeometries(maskDataset.get(), 1, &bandNumber, 1,
                              &geometryHandle, nullptr, nullptr, &burnValue,
                              nullptr, nullptr, nullptr) != CE_None) {
    return std::unexpected(gdalError("Could not rasterize AOI polygon"));
  }

  std::vector<std::uint8_t> mask(raster.data.size());
  if (maskBand->RasterIO(GF_Read, 0, 0, raster.width, raster.height, mask.data(),
                         raster.width, raster.height, GDT_Byte, 0, 0) != CE_None) {
    return std::unexpected(gdalError("Could not read AOI mask"));
  }

  RasterStats stats;
  double sum = 0.0;
  stats.minimum = std::numeric_limits<double>::infinity();
  stats.maximum = -std::numeric_limits<double>::infinity();
  raster.nodata = kNoData;
  for (std::size_t i = 0; i < raster.data.size(); ++i) {
    const float value = raster.data[i];
    if (mask[i] == 0 || !std::isfinite(value) || value <= kNoData) {
      raster.data[i] = kNoData;
      continue;
    }
    ++stats.validPixels;
    sum += value;
    stats.minimum = std::min(stats.minimum, static_cast<double>(value));
    stats.maximum = std::max(stats.maximum, static_cast<double>(value));
  }
  if (stats.validPixels == 0) {
    return std::unexpected("AOI contains no valid NDVI pixels after masking");
  }
  stats.mean = sum / static_cast<double>(stats.validPixels);
  return stats;
}

std::expected<void, std::string> writeNdviGeoTiff(
    const Raster<float>& raster, const std::filesystem::path& path) {
  if (!raster.isValid() || raster.crsWkt.empty()) {
    return std::unexpected("Cannot write an invalid or ungeoreferenced NDVI raster");
  }

  GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
  if (!driver) {
    return std::unexpected("GDAL GTiff driver is unavailable");
  }
  char** options = nullptr;
  options = CSLSetNameValue(options, "COMPRESS", "DEFLATE");
  options = CSLSetNameValue(options, "PREDICTOR", "3");
  GDALDatasetUniquePtr dataset(
      driver->Create(path.string().c_str(), raster.width, raster.height, 1,
                     GDT_Float32, options));
  CSLDestroy(options);
  if (!dataset) {
    return std::unexpected(gdalError("Could not create output GeoTIFF"));
  }

  auto transformValues = raster.geoTransform;
  if (dataset->SetGeoTransform(transformValues.data()) != CE_None ||
      dataset->SetProjection(raster.crsWkt.c_str()) != CE_None) {
    return std::unexpected(gdalError("Could not set output GeoTIFF georeferencing"));
  }
  GDALRasterBand* band = dataset->GetRasterBand(1);
  if (!band || band->SetNoDataValue(raster.nodata.value_or(kNoData)) != CE_None) {
    return std::unexpected(gdalError("Could not set output NDVI no-data value"));
  }
  if (band->RasterIO(GF_Write, 0, 0, raster.width, raster.height,
                     const_cast<float*>(raster.data.data()), raster.width,
                     raster.height, GDT_Float32, 0, 0) != CE_None) {
    return std::unexpected(gdalError("Could not write output NDVI pixels"));
  }
  return {};
}

}
