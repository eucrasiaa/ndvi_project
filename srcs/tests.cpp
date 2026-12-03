#include "tests.hpp"
#include "tiffTools.hpp"
#include "tiffCrop.hpp"
#include "tiffProcess.hpp"
#include "rasterOutput.hpp"
#include "hlsCatalog.hpp"
#include <cassert>
#include <latch>
#include <thread>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <ogr_spatialref.h>


namespace tests{
  bool tryToMultiRegister() {
    constexpr int numThreads = 10;
    constexpr int perThread = 10;
    std::latch start_gate(numThreads);
    std::atomic<int> initCount{0};
    std::vector<std::jthread> threads;
    threads.reserve(numThreads);
    for (int i = 0; i < numThreads; ++i) {
      threads.emplace_back([&]() {
        start_gate.arrive_and_wait();
        for (int j = 0; j < perThread; ++j) {
          if (tiffTools::detail::ensureGDALInitialized_test()) {
            initCount.fetch_add(1, std::memory_order_relaxed);
          }
        }
      });
    }

    threads.clear();
    assert(initCount.load() == 1); 
    return true;
  }

  // bool ensureAltLoadIsValid(){
  //
  // }

  bool allGroupConstructorsWorkRightLValRVal() {
    tiffBandGroup grp;
    const tiffBandGroup& cgrp = grp;
    // [] , at (), const
    static_assert(std::is_same_v<decltype(tiffBandGroup{}[HLS::Red]), std::string&>);
    static_assert(std::is_same_v<decltype(tiffBandGroup{}.at(HLS::Red)), std::string&>);
    static_assert(std::is_same_v<decltype(tiffBandGroup{}.at(0)), std::string&>);
    static_assert(std::is_same_v<decltype(std::declval<const tiffBandGroup>()[HLS::Red]), const std::string&>);
    static_assert(std::is_same_v<decltype(std::declval<const tiffBandGroup>().at(HLS::Red)), const std::string&>);
    grp[HLS::Red] = "red.tif";
    return cgrp.at(HLS::Red) == "red.tif" && cgrp.red() == "red.tif";
  }

  bool groupCorrectBoundsFailures(){
    tiffBandGroup grp;
    bool threwCount  = throwsOutOfRangeProperly([&] { (void)grp.at(HLS::COUNT); });
    bool threwMassiveOoB = throwsOutOfRangeProperly([&] { (void)grp.at(static_cast<HLS>(999)); });
    return threwCount && threwMassiveOoB;
  }



  bool groupEnumsAliasesAllSync() {
    tiffBandGroup grp;
    grp[HLS::B04] = "path/B04.tif";
    return grp[HLS::Band_04] == "path/B04.tif" && grp[HLS::Red] == "path/B04.tif" && grp.red() == "path/B04.tif";
  }

bool slotProxyActuallyWorks() {
    tiffBandGroup grp;
    // 1,2,3,4,8 
    // trust that first string is just insta at 0
    grp<<"b01.tif" << "b02.tif" << "b03.tif";

    //() band jump, uint jump
    grp(HLS::Red) << "b04.tif" << 7u << "b08.tif";
    // <<band jump, int jump
    grp<<HLS::Fmask << "fmask.tif" << 10 << "b10.tif";
    return grp[HLS::B01] == "b01.tif" &&
           grp[HLS::B02] == "b02.tif" &&
           grp[HLS::B03] == "b03.tif" &&
           grp[HLS::Red] == "b04.tif" &&
           grp[HLS::B08] == "b08.tif" &&
           grp[HLS::Fmask] == "fmask.tif" &&
           grp.at(10) == "b10.tif";
}

// slot proxy setup breaks correctly on stupid shit
bool slotProxyProperErrors() {
    tiffBandGroup grp;

    bool threwOnChainOverflow = throwsOutOfRangeProperly([&] { grp(HLS::Fmask) << "fmask.tif" << "overflow.tif"; });

    bool threwonBadjump = throwsOutOfRangeProperly([&] { grp(99u) << "bad.tif"; });

    bool threwonBadJumpAlt = throwsOutOfRangeProperly([&] { grp<<99 << "bad.tif"; });
    return threwOnChainOverflow && threwonBadjump && threwonBadJumpAlt;
}

// has bands, variadic too
bool testHasBands_andVariadic() {
    tiffBandGroup grp;
    if (grp.hasBand(HLS::Red)) return false;
    grp[HLS::Red]   = "r.tif";
    grp[HLS::Green] = "g.tif";
    grp[HLS::Blue]  = "b.tif";
    return grp.hasBands(HLS::Red, HLS::Green, HLS::Blue) && !grp.hasBands(HLS::Red, HLS::SWIR_1);
}

bool normalizedDiffUsesNirFirst() {
    Raster<std::int16_t> nir;
    nir.width = 1;
    nir.height = 1;
    nir.data = {8000};
    Raster<std::int16_t> red;
    red.width = 1;
    red.height = 1;
    red.data = {2000};
    Raster<std::uint8_t> fmask;
    fmask.width = 1;
    fmask.height = 1;
    fmask.data = {0};

    auto ndvi = tiffTools::normalizedDiff(nir, red, &fmask);
    return ndvi && ndvi->data.size() == 1 &&
           std::abs(ndvi->data[0] - 0.6f) < 1e-6f;
}

bool clipsAndWritesNdviGeoTiff() {
    tiffTools::detail::ensureGDALInitialized();
    Raster<float> raster;
    raster.width = 2;
    raster.height = 2;
    raster.data = {0.1f, 0.2f, 0.3f, 0.4f};
    raster.geoTransform = {0.0, 1.0, 0.0, 2.0, 0.0, -1.0};

    OGRSpatialReference srs;
    if (srs.importFromEPSG(4326) != OGRERR_NONE) {
      return false;
    }
    srs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    char* wkt = nullptr;
    if (srs.exportToWkt(&wkt) != OGRERR_NONE || !wkt) {
      return false;
    }
    raster.crsWkt = wkt;
    CPLFree(wkt);

    const VecPair aoi{
      .first = {0.0, 0.0, 1.0, 1.0, 0.0},
      .second = {0.0, 2.0, 2.0, 0.0, 0.0}
    };
    auto stats = hls::clipToAoi(raster, aoi);
    if (!stats || stats->validPixels != 2 ||
        std::abs(stats->mean - 0.2) > 1e-6 ||
        raster.data[1] != -9999.0f || raster.data[3] != -9999.0f) {
      return false;
    }

    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() /
                      std::format("ndvislop-output-test-{}.tif", suffix);
    auto writeResult = hls::writeNdviGeoTiff(raster, path);
    if (!writeResult) {
      return false;
    }

    GDALDataset* opened = static_cast<GDALDataset*>(
        GDALOpen(path.string().c_str(), GA_ReadOnly));
    if (!opened) {
      std::error_code cleanupError;
      std::filesystem::remove(path, cleanupError);
      return false;
    }
    std::array<float, 4> pixels{};
    GDALRasterBand* band = opened->GetRasterBand(1);
    const bool readOk = band &&
        band->RasterIO(GF_Read, 0, 0, 2, 2, pixels.data(), 2, 2,
                       GDT_Float32, 0, 0) == CE_None;
    const bool matches = readOk && opened->GetRasterXSize() == 2 &&
        opened->GetRasterYSize() == 2 && std::abs(pixels[0] - 0.1f) < 1e-6f &&
        pixels[1] == -9999.0f && std::abs(pixels[2] - 0.3f) < 1e-6f &&
        pixels[3] == -9999.0f;
    GDALClose(opened);
    std::error_code cleanupError;
    std::filesystem::remove(path, cleanupError);
    return matches && !cleanupError;
}

bool readsGoSceneManifest() {
    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() /
                      std::format("ndvislop-scenes-test-{}.json", suffix);
    {
      std::ofstream output(path, std::ios::binary);
      if (!output) return false;
      output << R"({"scenes":[{"title":"HLS.S30.T18SUJ.2025009T155539.v2.0",)"
                R"("tile":"T18SUJ","date":"2025-01-09","cloud_cover":0}]})";
    }
    const auto scenes = hls::readSceneManifest(path);
    std::error_code cleanupError;
    std::filesystem::remove(path, cleanupError);
    return scenes && scenes->size() == 1 &&
        scenes->front().title == "HLS.S30.T18SUJ.2025009T155539.v2.0" &&
        scenes->front().tile == "T18SUJ" &&
        scenes->front().date == "2025-01-09" &&
        scenes->front().cloudCover == 0.0 && !cleanupError;
}


}//namespace
