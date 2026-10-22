// clang++  -std=c++23 -Wall -g  -Iinclude -I/usr/include/gdal vsicurl.cpp -o vsicurl -lgdal

#include <iostream>
#include <string_view>
#include <vector>
#include <cmath>
#include <algorithm>
#include "gdal_priv.h"
#include "gdal_dataset.h"
#include "cpl_string.h"
#include "cpl_conv.h"
#include <memory>
#include <print>
#include <filesystem>
namespace fs = std::filesystem;
#include <ranges>
#include <map>
#include <SDL2/SDL.h>
#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_video.h>

// SDL stuff
SDL_Window* window;
SDL_Surface* screenSurface;
int width = 1500; 
int height = 1500;
int scale = 1;

std::vector<SDL_Color> bufRGB;
void visualUpdate(){

  if(window == nullptr || screenSurface == nullptr){
    fputs("needs declared SDL!", stderr);
    return;
  }
  if (SDL_MUSTLOCK(screenSurface)) {
    SDL_LockSurface(screenSurface);
  }
  uint32_t* pixels = (uint32_t*)screenSurface->pixels;
  int pitch = screenSurface->pitch / sizeof(uint32_t); 
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      pixels[x + (y * pitch)] = SDL_MapRGB(screenSurface->format, 0, 0, 0);
    }
  }


  for (int y = 0; y < height*scale; ++y) {
    for (int x = 0; x < width*scale; ++x) {
      int srcX = x / scale;
      int srcY = y / scale;
      int dataIndex = srcX + (srcY * width);
      SDL_Color c = bufRGB[dataIndex];
      pixels[x + (y * pitch)] = SDL_MapRGB(screenSurface->format,c.r,c.g,c.b);
    }
  }

  if (SDL_MUSTLOCK(screenSurface)) {
    SDL_UnlockSurface(screenSurface);
  }
  SDL_UpdateWindowSurface(window);
}

int main (int argc, char *argv[]) {
  GDALAllRegister();

  bool isRemote=false;

  // std::string pszRemoteURL_BASE = "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T30UXD.2022026T111331.v2.0/HLS.S30.T30UXD.2022026T111331.v2.0."; 

  // this was the first demo that worked right 
  // std::string pszRemoteURL_BASE = "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T30UXD.2022026T111331.v2.0/HLS.S30.T30UXD.2022026T111331.v2.0.";
  std::string pszRemoteURL_BASE =  "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T18STJ.2022153T155831.v2.0/HLS.S30.T18STJ.2022153T155831.v2.0.";


  // snow heavy
 // std::string pszRemoteURL_BASE = vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T18STJ.2022008T160639.v2.0/HLS.S30.T18STJ.2022008T160639.v2.0.";


  fs::path cacheDir = "./d_cache";
  fs::create_directories(cacheDir);
  std::vector<std::string> bandSuffixes = {"B04", "B03", "B02"};
  std::vector<std::vector<int16_t>> bandBuffers(3); 

  int nXOff = 0, nYOff = 0; 
  for (size_t b = 0; b < bandSuffixes.size(); ++b) {
    std::string suffix = bandSuffixes[b];
    std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
    size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
    std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
    std::string cacheFileName = baseName + suffix + ".tif";
    
    fs::path localFile = cacheDir / cacheFileName;

    std::string activeFilename;
    bool isRemote = false;

    if (fs::exists(localFile)) {
      std::print("Using cached band {}: {}\n", suffix, localFile.string());
      activeFilename = localFile.string();
      CPLSetConfigOption("GDAL_HTTP_HEADERS", nullptr);
    } else {
      std::print("Downloading band {} via vsicurl...\n", suffix);
      activeFilename = remoteURL;
      isRemote = true;

      CPLSetConfigOption("GDAL_HTTP_HEADERS", nullptr);
      CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "netscape_cookies.txt"); 
      CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "nasa_cookies_jar.txt"); 
      CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");
      CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
      CPLSetConfigOption("GDAL_HTTP_HEADERS", "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhcnRoZGF0YS5uYXNhLmdvdiIsImlkZW50aXR5X3Byb3ZpZGVyIjoiZWRsX29wcyIsImFjciI6ImVkbCIsImFzc3VyYW5jZV9sZXZlbCI6M30.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q");
    }

    CPLErrorReset();

    GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
    if (hDS == NULL) {
      std::print(stderr, "GDALOpenEx failed for {}: {}\n", suffix, CPLGetLastErrorMsg());
      return 1;
    }

    // Cache file locally if downloaded fresh
    if (isRemote) {
      GDALDriverH hDriver = GDALGetDriverByName("GTiff");
      if (hDriver != NULL) {
        GDALDatasetH hLocalDS = GDALCreateCopy(hDriver, localFile.string().c_str(), hDS, FALSE, NULL, NULL, NULL);
        if (hLocalDS != NULL) {
          GDALClose(hLocalDS);
          std::print("Cached {} successfully.\n", suffix);
        }
      }
    }

    GDALDataset* poDS = (GDALDataset*) hDS;
    GDALRasterBand* poBand = poDS->GetRasterBand(1);
    if (b == 0) {
      nXOff = (poDS->GetRasterXSize() / 2) - (width / 2);
      nYOff = (poDS->GetRasterYSize() / 2) - (height / 2);
      nXOff = std::max(0, std::min(nXOff, poDS->GetRasterXSize() - width));
      nYOff = std::max(0, std::min(nYOff, poDS->GetRasterYSize() - height));
      std::print("\n - {} {} - \n", nXOff, nYOff);
    }
    double adfGeoTransform[6];
    if (poDS->GetGeoTransform(adfGeoTransform) != CE_None) {
      std::cerr << "Failed to get GeoTransform" << std::endl;
      GDALClose(hDS);
      return 1;
    }
    std::print("TIFF info: \n");
    std::print("\t- Size: {} x {}\n", poDS->GetRasterXSize(), poDS->GetRasterYSize());
    std::print("\t- Bands: {}\n", poDS->GetRasterCount()); 

    for (const auto& gtf : adfGeoTransform){
      std::print("\t{:f}\n", gtf);
    }
    if (auto const* poSRS = poDS->GetSpatialRef(); poSRS != nullptr){
      char* pszWKT = nullptr;
      poSRS->exportToWkt(&pszWKT);
      if (auto const* pszName = poSRS->GetName(); pszName != nullptr) {
        std::print("  - Coordinate System: {}\n", pszName);
      }
    }
    bandBuffers[b].resize(width * height);
    CPLErr err = poBand->RasterIO(GF_Read, nXOff, nYOff, width, height, bandBuffers[b].data(), width, height, GDT_Int16, 0, 0);
    GDALClose(hDS);
    if (err != CE_None) {
      std::print(stderr, "Failed to read band raster data for {}\n", suffix);
      return 1;
    }
  }
  bufRGB.resize(width * height);
  float maxReflectance = 3000.0f; 
  for (int i = 0; i < width * height; ++i) {
    if (bandBuffers[0][i] == -9999 || bandBuffers[1][i] == -9999 || bandBuffers[2][i] == -9999) {
      bufRGB[i] = SDL_Color{0, 0, 0, 255}; 
      continue;
    }

    float r = (std::max(0.0f, static_cast<float>(bandBuffers[0][i])) / maxReflectance) * 255.0f;
    float g = (std::max(0.0f, static_cast<float>(bandBuffers[1][i])) / maxReflectance) * 255.0f;
    float b = (std::max(0.0f, static_cast<float>(bandBuffers[2][i])) / maxReflectance) * 255.0f;

    bufRGB[i] = SDL_Color{
      static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
      static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
      static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)),
      255
    };
  }

  if (SDL_Init(SDL_INIT_VIDEO) < 0) {
    std::print(stderr, "SDL initialization failed: {}\n", SDL_GetError());
    return 1;
  }

  window = SDL_CreateWindow("HLS True Color View", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 
      width * scale, height * scale, SDL_WINDOW_SHOWN);
  if (!window) {
    std::print(stderr, "Window Creation Error: {}\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  screenSurface = SDL_GetWindowSurface(window);
  visualUpdate();

  bool quit = false;
  SDL_Event e;
  while (!quit) {
    while (SDL_PollEvent(&e) != 0) {
      if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
        quit = true;
      }
    }
    SDL_Delay(16); 
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
