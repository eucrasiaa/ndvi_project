#include "NDVI_NDWI.hpp"
#include <gdal.h>
#include <gdal_dataset.h>
#include <gdal_fwd.h>
#include <gdal_priv.h>
#include <filesystem>
// #include "gdal_dataset.h"
SDL_Color GetRedToGreenColor(float t, float GRADIANT_BAR) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    Uint8 a = 255;
    if (t < GRADIANT_BAR) {
        r = 255;
        g = (Uint8)(t * 2.0f * 255.0f);
    } else {
        r = (Uint8)((1.0f - (t - 0.5f) * 2.0f) * 255.0f);
        g = 255;
    }
    SDL_Color color = {r, g, b, a};
    return color;
}


std::vector<float> calcND_Generic(GDALDataset* Dataset1, GDALDataset* Dataset2){
  if(!Dataset1 || !Dataset2){
    return {};
  }
  int width = 0; 
  int height = 0;
  width = Dataset1->GetRasterXSize();
  height = Dataset1->GetRasterYSize();
  int totalPx = width * height;
  std::vector<float> bufBand1(totalPx);
  std::vector<float> bufBand2(totalPx);
  std::vector<float> bufND_out(totalPx, 0.0f);
  // bufNDVI = std::vector<float>(totalPx, 0.0f);

  GDALRasterBand* band1 = Dataset1-> GetRasterBand(1);
  GDALRasterBand* band2 = Dataset2-> GetRasterBand(1);


  CPLErr err1 =band1->RasterIO(GF_Read, 0, 0, width, height, &bufBand1[0], width, height, GDT_Float32, 0, 0);
  CPLErr err2= band2->RasterIO(GF_Read, 0, 0, width, height, &bufBand2[0], width, height, GDT_Float32, 0, 0);
  if (err1 == CE_Failure || err2 == CE_Failure) {
    fputs("couldnt read raster data", stderr);
    return {};
  }
  for (int i = 0; i < totalPx; ++i) {
    float r = bufBand1[i];
    float nir = bufBand2[i];
    if ((nir + r) == 0.0f || r == 0.0f || nir == 0.0f) {
      bufND_out[i] = std::nanf("");
    } else {
      bufND_out[i] = (nir - r) / (nir + r);
    }
  }

  return bufND_out; 
}


std::vector<float> calcNDWI(GDALDataset* NIRDataSet, GDALDataset* SWIRDataset){
  // same MATH as NDVI, just diff bands
  return calcND_Generic(NIRDataSet, SWIRDataset);
}
// std::vector<float> bufNDVI; 
std::vector<float> calcNDVI(GDALDataset* redDataSet, GDALDataset* NIRDataSet){
  return calcND_Generic(redDataSet, NIRDataSet);
}


GDALDataset* openFrompath(std::filesystem::path pathtoTry){
  std::string activeFilename;
    bool isRemote = false;
    if (std::filesystem::exists(pathtoTry)) {
      //std::print("found cached band {}: {}\n", suffix, localFile.string());
#ifdef DEBUG 
      std::print("found cached band: {}\n", localFile.string());
#endif
      activeFilename = pathtoTry.string();
    } else{

#ifdef DEBUG 
      std::print("unable toaccess passed tiff. bad name or not downloaded? {}", localFile.string());
#endif
      return {};
    }
    CPLErrorReset();
    GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
    if (hDS == NULL) {
#ifdef DEBUG
      std::print(stderr, "GDALOpenEx failed for: {}\n", CPLGetLastErrorMsg());
#endif
      return {};
    }
    GDALDataset* dataset = (GDALDataset*) hDS;
    return dataset;

}


std::vector<float> calcNDWI(SDataGroup datagroup){
  GDALDataset* RedDS = openFrompath(datagroup.red());
  GDALDataset* NIRDS = openFrompath(datagroup.NIR_broad());
  auto toRet = calcNDVI(RedDS, NIRDS);
  GDALClose(RedDS);
  GDALClose(NIRDS);
  return toRet;
}
std::vector<float> calcNDVI(SDataGroup datagroup){
  GDALDataset* NIRNDS = openFrompath(datagroup.NIR_narrow());
  GDALDataset* SWIRDS = openFrompath(datagroup.NIR_broad());
  auto toRet = calcNDVI(NIRNDS, SWIRDS);
  GDALClose(NIRNDS);
  GDALClose(SWIRDS);
  return toRet;
}

  // if(!redDataSet || !NIRDataSet){
  //   return {};
  // }
  // int width = 0; 
  // int height = 0;
  // width = redDataSet->GetRasterXSize();
  // height = redDataSet->GetRasterYSize();
  // int totalPx = width * height;
  // std::vector<float> bufB4(totalPx);
  // std::vector<float> bufB8(totalPx);
  // std::vector<float> bufNDVI(totalPx, 0.0f);
  // // bufNDVI = std::vector<float>(totalPx, 0.0f);
  //
  // GDALRasterBand* red = redDataSet-> GetRasterBand(1);
  // GDALRasterBand* NIR = NIRDataSet-> GetRasterBand(1);
  //
  // CPLErr err1 =red->RasterIO(GF_Read, 0, 0, width, height, &bufB4[0], width, height, GDT_Float32, 0, 0);
  // CPLErr err2= NIR->RasterIO(GF_Read, 0, 0, width, height, &bufB8[0], width, height, GDT_Float32, 0, 0);
  // if (err1 == CE_Failure || err2 == CE_Failure) {
  //   fputs("couldnt read raster data", stderr);
  //   return {};
  // }
  // for (int i = 0; i < totalPx; ++i) {
  //   float r = bufB4[i];
  //   float nir = bufB8[i];
  //   if ((nir + r) == 0.0f || r == 0.0f || nir == 0.0f) {
  //     bufNDVI[i] = std::nanf("");
  //
  //     // std::cout<<"badzeroVal? "<<bufNDVI[i]<<"\n";
  //   } else {
  //     bufNDVI[i] = (nir - r) / (nir + r);
  //   }
  //   // if (isZeroApprox(bufNDVI[i])){
  //   //   std::cout<<"zeroVal? "<<bufNDVI[i]<<"\n";
  //   // }
  // }
  //
  //



std::vector<std::vector<int16_t>> calcRGB( SDataGroup datagroup, int width, int height, int&max_x, int&max_y){
  std::vector<std::filesystem::path> paths;
  paths.push_back(datagroup.red());  //02 = blue
  paths.push_back(datagroup.green());  //03 = green
  paths.push_back(datagroup.blue());  //04 = red
  std::vector<std::vector<int16_t>> bandBuffers(3);
  for (size_t b = 0;b < paths.size(); ++b){ 

    int nXOff = 0, nYOff = 0; 
    // for (size_t b = 0; b < bandSuffixes.size(); ++b) 
    //   std::string suffix = bandSuffixes[b];
    //   std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
    //   size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
    //   std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
    //   std::string cacheFileName = baseName + suffix + ".tif";

    // std::filesystem::path localFile = cacheDir / cacheFileName;
    std::filesystem::path localFile = paths[b];

    std::string activeFilename;
    bool isRemote = false;

    if (std::filesystem::exists(localFile)) {
      //std::print("found cached band {}: {}\n", suffix, localFile.string());
#ifdef DEBUG 
      std::print("found cached band: {}\n", localFile.string());
#endif
      activeFilename = localFile.string();
    } else{

#ifdef DEBUG 
      std::print("unable toaccess passed tiff. bad name or not downloaded? {}", localFile.string());
#endif
      return {};
    }
    CPLErrorReset();
    GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
    if (hDS == NULL) {
      // std::print(stderr, "GDALOpenEx failed for: {}\n", CPLGetLastErrorMsg());
      return {};
    }
    GDALDataset* poDS = (GDALDataset*) hDS;
    GDALRasterBand* poBand = poDS->GetRasterBand(1);
    if (b == 0) {
      nXOff = (poDS->GetRasterXSize() / 2) - (width / 2);
      nYOff = (poDS->GetRasterYSize() / 2) - (height / 2);
      nXOff = std::max(0, std::min(nXOff, poDS->GetRasterXSize() - width));
      nYOff = std::max(0, std::min(nYOff, poDS->GetRasterYSize() - height));
      // std::print("\n - {} {} - \n", nXOff, nYOff);
    }
    double adfGeoTransform[6];
    if (poDS->GetGeoTransform(adfGeoTransform) != CE_None) {
      std::cerr << "Failed to get GeoTransform" << std::endl;
      GDALClose(hDS);
      return {};
    }
    // std::print("TIFF info: \n");
    // std::print("\t- Size: {} x {}\n", poDS->GetRasterXSize(), poDS->GetRasterYSize());
    // std::print("\t- Bands: {}\n", poDS->GetRasterCount()); 


    max_x = poDS->GetRasterXSize();
    max_y = poDS->GetRasterYSize();
    if (b == 0) {
      // currentXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
      // currentYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
    }
    nXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
    nYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
    // for (const auto& gtf : adfGeoTransform){
    //   std::print("\t{:f}\n", gtf);
    // }
    if (auto const* poSRS = poDS->GetSpatialRef(); poSRS != nullptr){
      char* pszWKT = nullptr;
      poSRS->exportToWkt(&pszWKT);
      if (auto const* pszName = poSRS->GetName(); pszName != nullptr) {
        // std::print("  - Coordinate System: {}\n", pszName);
      }
    }
    bandBuffers[b].resize(max_x * max_y);
    CPLErr err = poBand->RasterIO(GF_Read, 0, 0, max_x, max_y, bandBuffers[b].data(), max_x, max_y, GDT_Int16, 0, 0);
    GDALClose(hDS);
    if (err != CE_None) {
      // std::print(stderr, "critical err on the rasterio step f for {}\n", localFile.string());
      return {};
    }
  }
  return bandBuffers;
}
