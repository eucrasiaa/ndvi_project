#pragma once

#include "VecPair.hpp"

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace hls {

struct Scene {
  std::string title;
  std::string tile;
  std::string date;
  double cloudCover = 100.0;
};

std::expected<VecPair, std::string> readAoiGeoJson(const std::filesystem::path& path);

std::expected<std::vector<Scene>, std::string> readSceneManifest(
    const std::filesystem::path& path, std::size_t maximumScenes = 250);

std::string bandUrl(const Scene& scene, std::string_view band);

}
