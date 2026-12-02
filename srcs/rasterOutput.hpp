#pragma once

#include "tiffIO.hpp"

#include <expected>
#include <filesystem>
#include <string>

namespace hls {

struct RasterStats {
  std::size_t validPixels = 0;
  double mean = 0.0;
  double minimum = 0.0;
  double maximum = 0.0;
};

std::expected<RasterStats, std::string> clipToAoi(
    Raster<float>& raster, const VecPair& aoi);

std::expected<void, std::string> writeNdviGeoTiff(
    const Raster<float>& raster, const std::filesystem::path& path);

}
