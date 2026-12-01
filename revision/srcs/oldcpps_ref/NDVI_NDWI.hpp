#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <gdal_dataset.h>
#include "CacheRead.hpp"
SDL_Color GetRedToGreenColor(float t, float GRADIANT_BAR= 0.5f);
std::vector<float> calcND_Generic(GDALDataset* Dataset1, GDALDataset* Dataset2);
std::vector<float> calcNDWI(GDALDataset* NIRDataSet, GDALDataset* SWIRDataset);
std::vector<float> calcNDVI(GDALDataset* redDataSet, GDALDataset* NIRDataSet);

std::vector<float> calcNDWI(SDataGroup datagroup);
std::vector<float> calcNDVI(SDataGroup datagroup);

std::vector<std::vector<int16_t>> calcRGB( SDataGroup datagroup, int width, int height, int&max_x, int&max_y);


GDALDataset* openFrompath(std::filesystem::path pathtoTry);
// {
//
//   std::vector<std::filesystem::path> paths;
//   paths.push_back(datagroup.red());  //02 = blue
//   paths.push_back(datagroup.green());  //03 = green
//   paths.push_back(datagroup.blue());  //04 = red
//   for (size_t b = 0;b < paths.size(); ++b){ 
//
//     std::vector<std::vector<int16_t>> bandBuffers(3);
//     int nXOff = 0, nYOff = 0; 
//     // for (size_t b = 0; b < bandSuffixes.size(); ++b) 
//     //   std::string suffix = bandSuffixes[b];
//     //   std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
//     //   size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
//     //   std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
//     //   std::string cacheFileName = baseName + suffix + ".tif";
//
//     // std::filesystem::path localFile = cacheDir / cacheFileName;
//     std::filesystem::path localFile = paths[b];
//
//     std::string activeFilename;
//     bool isRemote = false;
//
//     if (std::filesystem::exists(localFile)) {
//       //std::print("found cached band {}: {}\n", suffix, localFile.string());
//       std::print("found cached band: {}\n", localFile.string());
//       activeFilename = localFile.string();
//     } else{
//       std::print("unable toaccess passed tiff. bad name or not downloaded? {}", localFile.string());
//       return 1;
//     }
//     CPLErrorReset();
//     GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
//     if (hDS == NULL) {
//       std::print(stderr, "GDALOpenEx failed for: {}\n", CPLGetLastErrorMsg());
//       return 1;
//     }
//     GDALDataset* poDS = (GDALDataset*) hDS;
//     GDALRasterBand* poBand = poDS->GetRasterBand(1);
//     if (b == 0) {
//       nXOff = (poDS->GetRasterXSize() / 2) - (width / 2);
//       nYOff = (poDS->GetRasterYSize() / 2) - (height / 2);
//       nXOff = std::max(0, std::min(nXOff, poDS->GetRasterXSize() - width));
//       nYOff = std::max(0, std::min(nYOff, poDS->GetRasterYSize() - height));
//       std::print("\n - {} {} - \n", nXOff, nYOff);
//     }
//     double adfGeoTransform[6];
//     if (poDS->GetGeoTransform(adfGeoTransform) != CE_None) {
//       std::cerr << "Failed to get GeoTransform" << std::endl;
//       GDALClose(hDS);
//       return 1;
//     }
//     // std::print("TIFF info: \n");
//     // std::print("\t- Size: {} x {}\n", poDS->GetRasterXSize(), poDS->GetRasterYSize());
//     // std::print("\t- Bands: {}\n", poDS->GetRasterCount()); 
//
//
//     max_x = poDS->GetRasterXSize();
//     max_y = poDS->GetRasterYSize();
//     if (b == 0) {
//       currentXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
//       currentYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
//     }
//     nXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
//     nYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
//     for (const auto& gtf : adfGeoTransform){
//       std::print("\t{:f}\n", gtf);
//     }
//     if (auto const* poSRS = poDS->GetSpatialRef(); poSRS != nullptr){
//       char* pszWKT = nullptr;
//       poSRS->exportToWkt(&pszWKT);
//       if (auto const* pszName = poSRS->GetName(); pszName != nullptr) {
//         std::print("  - Coordinate System: {}\n", pszName);
//       }
//     }
//     bandBuffers[b].resize(max_x * max_y);
//     CPLErr err = poBand->RasterIO(GF_Read, 0, 0, max_x, max_y, bandBuffers[b].data(), max_x, max_y, GDT_Int16, 0, 0);
//     GDALClose(hDS);
//     if (err != CE_None) {
//       std::print(stderr, "critical err on the rasterio step f for {}\n", localFile.string());
//       return 1;
//     }
//   }
// }
