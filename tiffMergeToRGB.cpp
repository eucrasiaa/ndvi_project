//clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal tiffMergeToRGB.cpp -o tiffMergeToRGB -lgdal -lSDL2
// clang++ -std=c++23 -Wall -g -I/usr/include/gdal tiffMergeToRGB.cpp -o tiffMergeToRGB -lgdal
#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <memory>
#include <print>
#include <filesystem>
#include "gdal_priv.h"
#include "cpl_string.h"
#include "cpl_conv.h"
namespace fs = std::filesystem;
int main(int argc, char *argv[]) {
    GDALAllRegister();
    if (argc < 2) {
        fputs("needs argument",stderr);
        return -1;
    }
    std::string pszRemoteURL_BASE(argv[1]);
    std::string outputFilename;
    fs::path cacheDir = "./new_cache";
    std::vector<std::string> bandSuffixes = {"B04", "B03", "B02"};
    std::vector<std::vector<int16_t>> bandBuffers(3);
    int max_x = 0;
    int max_y = 0;
    double adfGeoTransform[6];
    const OGRSpatialReference* poSRS = nullptr;
    bool metadataCopied = false;

    outputFilename = pszRemoteURL_BASE.substr(pszRemoteURL_BASE.find_last_of('/') + 1) + "_AS_RGB" + ".tif";
    for (size_t b = 0; b < bandSuffixes.size(); ++b) {
        std::string suffix = bandSuffixes[b];
        std::string cacheFileName = pszRemoteURL_BASE.substr(pszRemoteURL_BASE.find_last_of('/') + 1) + suffix + ".tif";

        fs::path localFile = cacheDir / cacheFileName;
        std::string activeFilename = fs::exists(localFile) ? localFile.string() : pszRemoteURL_BASE + suffix + ".tif";
        if (!fs::exists(activeFilename)) {
            std::print(stderr, "couldnt find {}", activeFilename);
            return 1;
        }
        GDALDataset* poDS = (GDALDataset*)GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
        if (poDS == nullptr) {
            std::print(stderr, "GDALOpenEx failed for {}\n", suffix);
            return 1;
        }
        if (b == 0) {
            max_x = poDS->GetRasterXSize();
            max_y = poDS->GetRasterYSize();
            poDS->GetGeoTransform(adfGeoTransform);
            poSRS = poDS->GetSpatialRef();
            metadataCopied = true;
        }
        GDALRasterBand* poBand = poDS->GetRasterBand(1);
        bandBuffers[b].resize(max_x * max_y);
        CPLErr err = poBand->RasterIO(GF_Read, 0, 0, max_x, max_y, bandBuffers[b].data(), max_x, max_y, GDT_Int16, 0, 0);
        GDALClose((GDALDatasetH)poDS);
        if (err != CE_None) {
            std::print(stderr, "Critical error reading band {}\n", suffix);
            return 1;
        }
    }
    GDALDriver* poDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
    if (poDriver == nullptr) {
        std::print(stderr, "GTiff driver not available.\n");
        return 1;
    }
    GDALDataset* poDstDS = poDriver->Create(outputFilename.c_str(), max_x, max_y, 3, GDT_Byte, NULL);
    if (poDstDS == nullptr) {
        std::print(stderr, "Failed to create output file: {}\n", outputFilename);
        return 1;
    }
    if (metadataCopied) {
        poDstDS->SetGeoTransform(adfGeoTransform);
        if (poSRS) {
            poDstDS->SetSpatialRef(poSRS);
        }
    }
    std::print("Processing and saving RGB bands to {}...\n", outputFilename);
    std::vector<uint8_t> outBuffer(max_x * max_y);
    float maxReflectance = 3000.0f;

    for (int b = 0; b < 3; ++b) {
        GDALRasterBand* poDstBand = poDstDS->GetRasterBand(b + 1);
        
        // Convert 16-bit reflectance to 8-bit visual values
        for (int i = 0; i < max_x * max_y; ++i) {
            int16_t rawVal = bandBuffers[b][i];
            
            if (rawVal == -9999) {
                outBuffer[i] = 0; // Transparent/NoData fallback
            } else {
                float scaled = (std::max(0.0f, static_cast<float>(rawVal)) / maxReflectance) * 255.0f;
                outBuffer[i] = static_cast<uint8_t>(std::clamp(scaled, 0.0f, 255.0f));
            }
        }
        CPLErr err = poDstBand->RasterIO(GF_Write, 0, 0, max_x, max_y, outBuffer.data(), max_x, max_y, GDT_Byte, 0, 0);
        if (err != CE_None) {
            std::print(stderr, "Error writing band {} to output.\n", b + 1);
        }
    }

    GDALClose((GDALDatasetH)poDstDS);
    std::print("Done! RGB TIFF successfully generated.\n");

    return 0;
}
