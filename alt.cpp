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
#include <iostream>
#include <filesystem>
namespace fs = std::filesystem;
#include <ranges>
#include <vector>
#include <map>


#include <SDL2/SDL.h>
#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_video.h>
  // constexpr std::string_view url_template = 
  //       "/vsicurl/https://nasa.gov"
  //       "HLSS30.020/HLS.S30.{0}.{1}{2}T{3}.{4}/HLS.S30.{0}.{1}{2}T{3}.{4}.";
  //
  //   // 2. Extracted variables (simulated from Leaflet inputs and coordinate conversion)
  //   std::string tile_id  = "T30UXD";   // Derived from Leaflet Lat/Lng
  //   int year             = 2022;       // Extracted from date picker
  //   int day_of_year      = 26;         // Extracted from date picker (Jan 26th)
  //   std::string time_str = "111331";   // Target pass time
  //   std::string version  = "v2.0";
  //   // 3. Construct the final string using std::format with width padding (03d for 3 digits)
  //   std::string remote_url = std::format(url_template, 
  //                                        tile_id, 
  //                                        year, 
  //                                        std::format("{:03d}", day_of_year), // e.g., 026
  //                                        time_str, 
  //                                        version);
  //
SDL_Window* window;// = SDL_CreateWindow("view", SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED, width,height , SDL_WINDOW_SHOWN);
SDL_Surface* screenSurface; //= SDL_GetWindowSurface(window);
int width = 500; 
int height = 500;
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
      // uint8_t byteCol = static_cast<uint8_t>(bufNDVI[dataIndex]);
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



  // CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
  // CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "cookies.txt");
  // CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "cookies.txt");
  // CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");

  bool isRemote=false;

  std::string pszRemoteURL_BASE = "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T30UXD.2022026T111331.v2.0/HLS.S30.T30UXD.2022026T111331.v2.0."; 
  std::string token = "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhdataLm5hc2EuZ292IiwiaWRlbnRpdHlfcHJvdmlkZXIiOiJlZGxfb3BzIiwiYWNyIjoiZWRsIiwiYXNzdXJhbmNlX2xldmVsIjozfQ.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q";
  fs::path cacheDir = "./d_cache";
  fs::create_directories(cacheDir);

  // HLS S30 True Color mappings: B04=Red, B03=Green, B02=Blue
  std::vector<std::string> bandSuffixes = {"B04", "B03", "B02"};
  std::vector<std::vector<uint16_t>> bandBuffers(3); // To store Raw HLS data (uint16)

  int nXOff = 0, nYOff = 0; // Will find the center after opening the first asset

  for (size_t b = 0; b < bandSuffixes.size(); ++b) {
    std::string suffix = bandSuffixes[b];
    std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
    std::string cacheFileName = "HLS.S30.T30UXD.2022026T111331.v2.0." + suffix + ".tif";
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
      // CPLSetConfigOption("GDAL_HTTP_HEADERS", token.c_str());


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

    // Center calculation coordinates base on the first file read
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

  int const nMaxXSize = poDS->GetRasterXSize();
  int const nMaxYSize = poDS->GetRasterYSize();
  double const minX = adfGeoTransform[0];
  double const maxY = adfGeoTransform[3];
  double const maxX = adfGeoTransform[0] + nMaxXSize * adfGeoTransform[1] + nMaxYSize * adfGeoTransform[2];
  double const minY = adfGeoTransform[3] + nMaxXSize * adfGeoTransform[4] + nMaxYSize * adfGeoTransform[5];
  std::print("Image Dimensions: {}x{} pixels\n", nMaxXSize, nMaxYSize);
  std::print("Full Bounds (Geographic):\n");
  std::print(" - X Range (Min/Max): {:.6f} to {:.6f}\n", std::min(minX, maxX), std::max(minX, maxX));
  std::print(" - Y Range (Min/Max): {:.6f} to {:.6f}\n", std::min(minY, minY), std::max(minY, minY));
//
// [0]	Top-left X coordinate	Min X (e.g., longitude or easting)
// [1]	West-East pixel resolution	Pixel width
// [2]	Row rotation	0 for north-up images
// [3]	Top-left Y coordinate	Max Y (e.g., latitude or northing)
// [4]	Column rotation	0 for north-up images
// [5]	North-South pixel resolution	Pixel height (usually negative)




  // [[-76.665833 39.274657] [-76.665833 39.301893] [-76.628399 39.301893] [-76.628399 39.274657] [-76.665833 39.274657]]
  // // Format: MinX, MaxX, MinY, MaxY based on your 4 points
  // double minX = 450000.0, maxX = 455000.0;
  // double minY = 5100000.0, maxY = 5105000.0;
  //
  // // Convert Map Coordinates to Pixel Space
  // // Formula for standard north-up images:
  // // X_pixel = (X_map - X_origin) / PixelWidth
  // // Y_line  = (Y_map - Y_origin) / PixelHeight (typically negative value)
  // int nXOff = static_cast<int>((minX - adfGeoTransform[0]) / adfGeoTransform[1]);
  // int nYOff = static_cast<int>((maxY - adfGeoTransform[3]) / adfGeoTransform[5]); 
  // int nXSize = static_cast<int>((maxX - minX) / adfGeoTransform[1]);
  // int nYSize = static_cast<int>((minY - maxY) / adfGeoTransform[5]); // results in positive size
  //
  // nXOff = std::max(0, std::min(nXOff, poDS->GetRasterXSize()));
  // nYOff = std::max(0, std::min(nYOff, poDS->GetRasterYSize()));
  // nXSize = std::min(nXSize, poDS->GetRasterXSize() - nXOff);
  // nYSize = std::min(nYSize, poDS->GetRasterYSize() - nYOff);

  // std::vector<float> scanlineBuffer(nXSize * nYSize);
    bandBuffers[b].resize(width * height);
CPLErr err = poBand->RasterIO(GF_Read, nXOff, nYOff, width, height, bandBuffers[b].data(), width, height, GDT_UInt16, 0, 0);
    GDALClose(hDS);

    if (err != CE_None) {
      std::print(stderr, "Failed to read band raster data for {}\n", suffix);
      return 1;
    }
  }

  // Merge Bands and Reflectance Scale (HLS valid data range is typically 0-10000)
  bufRGB.resize(width * height);
  float maxReflectance = 3000.0f; // Clip high values to boost brightness for human vision

  for (int i = 0; i < width * height; ++i) {
    float r = (static_cast<float>(bandBuffers[0][i]) / maxReflectance) * 255.0f;
    float g = (static_cast<float>(bandBuffers[1][i]) / maxReflectance) * 255.0f;
    float b = (static_cast<float>(bandBuffers[2][i]) / maxReflectance) * 255.0f;

    bufRGB[i] = SDL_Color{
      static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)),
        255
    };
  }

  // SDL Initialization Window Subsystems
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

  // Classic SDL Event Loop
  bool quit = false;
  SDL_Event e;
  while (!quit) {
    while (SDL_PollEvent(&e) != 0) {
      if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
        quit = true;
      }
    }
    SDL_Delay(16); // limit frame updates
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
