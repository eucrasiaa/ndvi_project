#include "hlsCatalog.hpp"
#include "rasterOutput.hpp"
#include "tests.hpp"
#include "tiffProcess.hpp"
#include "tiffTools.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Options {
  std::filesystem::path aoiPath;
  std::filesystem::path manifestPath;
  std::filesystem::path outputDirectory;
};

struct SceneResult {
  hls::Scene scene;
  std::filesystem::path outputPath;
  std::optional<hls::RasterStats> stats;
  std::string error;
};

void printUsage(std::ostream& out) {
  out << "Usage: bins/ndvi-worker --aoi <polygon.geojson> "
         "--manifest <scenes.json> --output <directory>\n"
         "  --self-test  Run local unit tests\n"
         "The manifest is supplied by the Go web application.\n";
}

std::expected<Options, std::string> parseOptions(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    const std::string_view argument(argv[i]);
    if (argument == "--help") {
      printUsage(std::cout);
      return std::unexpected("");
    }
    if (argument != "--aoi" && argument != "--manifest" &&
        argument != "--output") {
      return std::unexpected("Unknown option: " + std::string(argument));
    }
    if (i + 1 >= argc) {
      return std::unexpected("Missing value for " + std::string(argument));
    }
    const std::filesystem::path value(argv[++i]);
    if (argument == "--aoi") {
      options.aoiPath = value;
    } else if (argument == "--manifest") {
      options.manifestPath = value;
    } else {
      options.outputDirectory = value;
    }
  }

  if (options.aoiPath.empty() || options.manifestPath.empty() ||
      options.outputDirectory.empty()) {
    return std::unexpected("--aoi, --manifest, and --output are required");
  }
  return options;
}

bool sameGrid(const Raster<std::int16_t>& first,
              const Raster<std::int16_t>& second) {
  if (first.width != second.width || first.height != second.height ||
      first.crsWkt != second.crsWkt) {
    return false;
  }
  for (std::size_t i = 0; i < first.geoTransform.size(); ++i) {
    if (std::abs(first.geoTransform[i] - second.geoTransform[i]) > 1e-8) {
      return false;
    }
  }
  return true;
}

bool sameGrid(const Raster<std::int16_t>& raster,
              const Raster<std::uint8_t>& mask) {
  if (raster.width != mask.width || raster.height != mask.height ||
      raster.crsWkt != mask.crsWkt) {
    return false;
  }
  for (std::size_t i = 0; i < raster.geoTransform.size(); ++i) {
    if (std::abs(raster.geoTransform[i] - mask.geoTransform[i]) > 1e-8) {
      return false;
    }
  }
  return true;
}

void writeJsonString(std::ostream& out, std::string_view value) {
  constexpr char hex[] = "0123456789abcdef";
  out.put('"');
  for (const unsigned char character : value) {
    switch (character) {
      case '"': out << "\\\""; break;
      case '\\': out << "\\\\"; break;
      case '\b': out << "\\b"; break;
      case '\f': out << "\\f"; break;
      case '\n': out << "\\n"; break;
      case '\r': out << "\\r"; break;
      case '\t': out << "\\t"; break;
      default:
        if (character < 0x20) {
          out << "\\u00" << hex[character >> 4] << hex[character & 0x0f];
        } else {
          out.put(static_cast<char>(character));
        }
    }
  }
  out.put('"');
}

std::expected<void, std::string> writeResultsJson(
    const std::filesystem::path& path,
    const std::vector<SceneResult>& results) {
  std::ofstream output(path, std::ios::binary);
  if (!output) {
    return std::unexpected("Could not create worker results file: " + path.string());
  }

  output << "{\"scenes\":[";
  for (std::size_t i = 0; i < results.size(); ++i) {
    const SceneResult& result = results[i];
    if (i != 0) output.put(',');
    output << "{\"title\":";
    writeJsonString(output, result.scene.title);
    output << ",\"tile\":";
    writeJsonString(output, result.scene.tile);
    output << ",\"date\":";
    writeJsonString(output, result.scene.date);
    output << ",\"cloud_cover\":" << result.scene.cloudCover
           << ",\"status\":";
    writeJsonString(output, result.stats ? "ok" : "failed");
    output << ",\"output\":";
    writeJsonString(output, result.outputPath.string());
    if (result.stats) {
      output << ",\"valid_pixels\":" << result.stats->validPixels
             << ",\"mean_ndvi\":" << result.stats->mean
             << ",\"min_ndvi\":" << result.stats->minimum
             << ",\"max_ndvi\":" << result.stats->maximum
             << ",\"error\":null}";
    } else {
      output << ",\"valid_pixels\":null,\"mean_ndvi\":null"
                ",\"min_ndvi\":null,\"max_ndvi\":null,\"error\":";
      writeJsonString(output, result.error);
      output.put('}');
    }
  }
  output << "]}\n";
  output.flush();
  if (!output) {
    return std::unexpected("Failed while writing worker results: " + path.string());
  }
  return {};
}

int runWorker(const Options& options) {
  auto aoi = hls::readAoiGeoJson(options.aoiPath);
  if (!aoi) {
    std::cerr << "AOI error: " << aoi.error() << '\n';
    return 1;
  }
  auto scenes = hls::readSceneManifest(options.manifestPath);
  if (!scenes) {
    std::cerr << "Manifest error: " << scenes.error() << '\n';
    return 1;
  }

  std::error_code filesystemError;
  std::filesystem::create_directories(options.outputDirectory, filesystemError);
  if (filesystemError) {
    std::cerr << "Could not create worker output directory: "
              << filesystemError.message() << '\n';
    return 1;
  }
  const auto resultsPath = options.outputDirectory / "results.json";
  if (std::filesystem::exists(resultsPath)) {
    std::cerr << "Worker results already exist; use a fresh output directory\n";
    return 1;
  }
  for (const auto& scene : *scenes) {
    if (std::filesystem::exists(
            options.outputDirectory / (scene.title + ".NDVI.tif"))) {
      std::cerr << "Scene output already exists; use a fresh output directory\n";
      return 1;
    }
  }

  tiffTools::init();
  std::vector<SceneResult> results;
  results.reserve(scenes->size());
  for (const auto& scene : *scenes) {
    SceneResult result{scene, options.outputDirectory / (scene.title + ".NDVI.tif"),
                       std::nullopt, {}};
    auto red = readWindow<std::int16_t>(hls::bandUrl(scene, "B04"), *aoi);
    if (!red) {
      result.error = red.error();
      results.push_back(std::move(result));
      continue;
    }
    auto nir = readWindow<std::int16_t>(hls::bandUrl(scene, "B08"), *aoi);
    if (!nir) {
      result.error = nir.error();
      results.push_back(std::move(result));
      continue;
    }
    auto fmask = readWindow<std::uint8_t>(hls::bandUrl(scene, "Fmask"), *aoi);
    if (!fmask) {
      result.error = fmask.error();
      results.push_back(std::move(result));
      continue;
    }
    if (!sameGrid(*red, *nir) || !sameGrid(*red, *fmask)) {
      result.error = "B04, B08, and Fmask do not share the same raster grid";
      results.push_back(std::move(result));
      continue;
    }

    auto ndvi = tiffTools::normalizedDiff(*nir, *red, &*fmask);
    if (!ndvi) {
      result.error = "Could not calculate NDVI from the scene bands";
      results.push_back(std::move(result));
      continue;
    }
    auto stats = hls::clipToAoi(*ndvi, *aoi);
    if (!stats) {
      result.error = stats.error();
      results.push_back(std::move(result));
      continue;
    }
    auto writeResult = hls::writeNdviGeoTiff(*ndvi, result.outputPath);
    if (!writeResult) {
      result.error = writeResult.error();
      results.push_back(std::move(result));
      continue;
    }
    result.stats = *stats;
    results.push_back(std::move(result));
  }

  auto writeResult = writeResultsJson(resultsPath, results);
  if (!writeResult) {
    std::cerr << writeResult.error() << '\n';
    return 1;
  }
  std::cout << "Processed " << results.size()
            << " Go-selected scenes; results are in " << resultsPath.string()
            << '\n';
  return 0;
}

}

int main(int argc, char* argv[]) {
  // if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
    // return tests::runAllTests() ? 0 : 1;
  // }

  auto options = parseOptions(argc, argv);
  if (!options) {
    if (!options.error().empty()) {
      std::cerr << options.error() << '\n';
      printUsage(std::cerr);
      return 2;
    }
    return 0;
  }
  return runWorker(*options);
}
