#include "hlsCatalog.hpp"

#include <cpl_json.h>
#include <ogr_geometry.h>

#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>
#include <vector>

namespace hls {
namespace {

}

std::expected<VecPair, std::string> readAoiGeoJson(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    return std::unexpected("Could not open AOI GeoJSON: " + path.string());
  }

  const std::string json{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
  std::unique_ptr<OGRGeometry, decltype(&OGRGeometryFactory::destroyGeometry)> geometry(
      OGRGeometryFactory::createFromGeoJson(json.c_str()), &OGRGeometryFactory::destroyGeometry);
  if (!geometry) {
    return std::unexpected("AOI must be a valid GeoJSON Polygon geometry");
  }

  const OGRPolygon* polygon = geometry->toPolygon();
  if (!polygon || polygon->getNumInteriorRings() != 0) {
    return std::unexpected("AOI must be a Polygon without holes");
  }
  const OGRLinearRing* ring = polygon->getExteriorRing();
  if (!ring || ring->getNumPoints() != 5) {
    return std::unexpected("AOI must be a closed rectangle with five coordinates");
  }

  VecPair aoi{};
  for (int i = 0; i < ring->getNumPoints(); ++i) {
    const double lon = ring->getX(i);
    const double lat = ring->getY(i);
    if (!std::isfinite(lon) || !std::isfinite(lat) || lon < -180.0 || lon > 180.0 ||
        lat < -90.0 || lat > 90.0) {
      return std::unexpected("AOI coordinates must be finite longitude/latitude values");
    }
    aoi.first[static_cast<std::size_t>(i)] = lon;
    aoi.second[static_cast<std::size_t>(i)] = lat;
  }

  if (std::abs(aoi.first.front() - aoi.first.back()) > 1e-10 ||
      std::abs(aoi.second.front() - aoi.second.back()) > 1e-10) {
    return std::unexpected("AOI rectangle ring must be closed");
  }
  return aoi;
}

std::expected<std::vector<Scene>, std::string> readSceneManifest(
    const std::filesystem::path& path, std::size_t maximumScenes) {
  CPLJSONDocument document;
  const std::string manifestPath = path.string();
  if (!document.Load(manifestPath.c_str())) {
    return std::unexpected("Could not parse the Go scene manifest");
  }
  const CPLJSONArray entries = document.GetRoot().GetArray("scenes");
  if (entries.Size() == 0) {
    return std::unexpected("The Go scene manifest contains no scenes");
  }
  if (static_cast<std::size_t>(entries.Size()) > maximumScenes) {
    return std::unexpected("The Go scene manifest exceeds the processing limit");
  }

  std::vector<Scene> scenes;
  scenes.reserve(static_cast<std::size_t>(entries.Size()));
  for (const CPLJSONObject& entry : entries) {
    Scene scene{
        entry.GetString("title"),
        entry.GetString("tile"),
        entry.GetString("date"),
        entry.GetDouble("cloud_cover", 100.0)};
    if (!scene.title.starts_with("HLS.S30.") ||
        scene.title.find_first_of("/\\") != std::string::npos ||
        scene.tile.size() != 6 || scene.date.size() != 10 ||
        !std::isfinite(scene.cloudCover) || scene.cloudCover < 0.0 ||
        scene.cloudCover > 100.0) {
      return std::unexpected("The Go scene manifest contains an invalid scene");
    }
    scenes.push_back(std::move(scene));
  }
  return scenes;
}

std::string bandUrl(const Scene& scene, std::string_view band) {
  return std::format(
      "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/"
      "HLSS30.020/{0}/{0}.{1}.tif",
      scene.title, band);
}

}
