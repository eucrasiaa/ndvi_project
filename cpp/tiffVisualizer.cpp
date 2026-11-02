
//clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal tiffVisualizer.cpp -o tiffVisualizer -lgdal -lSDL2 && ./vsicurl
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
#include <format>
#include <optional>
#include <sstream>
#include <chrono>


const fs::path cacheDir = "./new_cache";


struct SDataGroup {
  std::string dateRaw;
  std::string tile;
  std::chrono::year_month_day date;
  fs::path b02Path; // blue
  fs::path b03Path; // green
  fs::path b04Path; // red
  fs::path b08Path; // NIR broad
  fs::path b8APath; // NIR narrow
  fs::path b11Path; // SWIR 1
  fs::path red(){return b04Path;};
  fs::path green(){return b03Path;};
  fs::path blue(){return b02Path;};
  fs::path NIR_broad(){return b08Path;};
  fs::path NIR_narrow(){return b8APath;};
  fs::path SWIR(){return b11Path;};
  SDataGroup(const SDataGroup &) = default;
  SDataGroup(SDataGroup &&) = default;
  SDataGroup &operator=(const SDataGroup &) = default;
  SDataGroup &operator=(SDataGroup &&) = default;
  // fs::path& red, green, blue;
  SDataGroup() = default;
  SDataGroup(std::string dateFromFile): dateRaw(dateFromFile) {
    std::stringstream ss;
    ss << dateFromFile; 
    std::chrono::sys_days date;
    ss >> std::chrono::parse("%Y%j", date);
    if (ss.fail()) {
      std::cerr << "Failed to parse the date string.\n";
    }
    this->date = std::chrono::year_month_day{date};
      // std::chrono::year_month_day ymd{date};
    // this->date=ymd;
  } 
  //TODO tile not got!!
};
template <>
struct std::formatter<SDataGroup> {
  constexpr auto parse(std::format_parse_context& ctx) {
    return ctx.begin();
  }
  auto format(const SDataGroup& obj, std::format_context& ctx) const {
    return std::format_to(
        ctx.out(), 
        "Date: {} ({}), Tile: {}, B02: {}, B03: {}, B04: {}, B08: {}, B8A: {}, B11: {}", 
        obj.date,
        obj.dateRaw, 
        obj.tile, 
        obj.b02Path.string(), 
        obj.b03Path.string(), 
        obj.b04Path.string(),
        obj.b08Path.string(), 
        obj.b8APath.string(), 
        obj.b11Path.string()
        );
  }
};

// SDL stuff
SDL_Window* window;
SDL_Surface* screenSurface;
int width = 1500; 
int height = 1500;
int scale = 1;
int max_x;
int max_y;
int nXOff;
int nYOff;
std::vector<SDL_Color> bufRGB;

void compScreen(int xoff, int yoff,  const std::vector<std::vector<int16_t>>& bandBuffers){

  float maxReflectance = 3000.0f; 
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      int destIdx = y * width + x;

      int srcX = x + xoff;
      int srcY = y + yoff;
      int srcIdx = srcY * max_x + srcX;
      if (srcX < 0 || srcX >= max_x || srcY < 0 || srcY >= max_y) {
        bufRGB[destIdx] = SDL_Color{0, 0, 0, 255};
        continue;
      }
      // int srcIdx = destIdx; 
      //   //  int srcIdx = (y + nYOff) * max_x + (x + nXOff);


      if (bandBuffers[0][srcIdx] == -9999 || 
          bandBuffers[1][srcIdx] == -9999 || 
          bandBuffers[2][srcIdx] == -9999) {
        bufRGB[destIdx] = SDL_Color{0, 0, 0, 255};
        continue;
      }
      float r = (std::max(0.0f, static_cast<float>(bandBuffers[0][srcIdx])) / maxReflectance) * 255.0f;
      float g = (std::max(0.0f, static_cast<float>(bandBuffers[1][srcIdx])) / maxReflectance) * 255.0f;
      float b = (std::max(0.0f, static_cast<float>(bandBuffers[2][srcIdx])) / maxReflectance) * 255.0f;
      bufRGB[destIdx] = SDL_Color{
        static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
          static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
          static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)),
          255
      };
    }
  }
}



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

enum class BANDS: unsigned int{
  B00=0,
  B01, B02, B03, B04, B05, B06, B07, B08, B09, B10, B11, B12, B13, B14,
  BLAST,
};

struct fileInfo{
  std::string date;
  std::string tile;
  std::string band;
};

std::optional<fileInfo> splitTitle(std::string_view title){
  std::print("splitting - {}: \n",title);
  //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
  auto tokens = title | std::views::split('.') | std::ranges::to<std::vector<std::string>>();
  try{
    return fileInfo {
     .date = tokens[3],
      .tile = tokens[2],
      .band = tokens[6],
    };
  } catch (const std::exception& e) {
    std::print(stderr, "error in title parsing, of {}", e.what());
    return {};
  }
  // for (auto const token : tokens) {
  //   auto s1 = std::ranges::to<std::string>(token);
  //   std::print("{} - ", s1);
  // }


}


std::map<std::string, SDataGroup> buildDirData(){
  std::map<std::string, SDataGroup> toRetMap;
  // std::print("path: {}", cacheDir.string());
  // return toRetMap;
  auto dirView = std::views::all(fs::recursive_directory_iterator(cacheDir));
  try {
    for (const fs::directory_entry& entry : dirView) {
      if (!entry.is_regular_file() || (entry.path().extension() != ".tiff" && entry.path().extension() != ".tif") ) {
        continue;
      }
      else if( entry.is_directory()){
        continue;
      //   dirView.push_back(entry);
      }
      if (entry.is_symlink()) continue;
      fs::path workingPath = entry.path();
      // std::string date_dir; 
      std::string filename = workingPath.filename().string();
      auto splitted = splitTitle(filename);
      if(!splitted) continue;
      //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
      if (!toRetMap.contains(splitted->date)) { 
        // toRetMap[splitted->date] = SDataGroup{ .dateRaw = splitted->date };
        toRetMap[splitted->date] = SDataGroup(splitted->date);
      }
      if (filename.find("B02") != std::string::npos) {
        toRetMap[splitted->date].b02Path = workingPath;
      } 
      else if (filename.find("B03") != std::string::npos) {
        toRetMap[splitted->date].b03Path = workingPath;
      }
      else if (filename.find("B04") != std::string::npos) {
        toRetMap[splitted->date].b04Path = workingPath;
      }

      else if (filename.find("B08") != std::string::npos) {
        toRetMap[splitted->date].b08Path = workingPath;
      }
      else if (filename.find("B8A") != std::string::npos) {
        toRetMap[splitted->date].b8APath = workingPath;
      }
      else if (filename.find("B11") != std::string::npos) {
        toRetMap[splitted->date].b11Path = workingPath;
      }
      // if(entry.is_regular_file()) {
      //   if(entry.path().extension() == ".tiff"){
      //     tiffs.push_back(entry);
      //   }
      // }
    }
  } catch (const fs::filesystem_error& e) {
    fputs("Major Filesystem walk error! ",stderr);
    fputs(e.what(),stderr); 
    fputs("\n",stderr);
  }
  
   std::vector<SDataGroup> datasets;
    for (auto& [date, group] : toRetMap) {
        datasets.push_back(group);
    }

    if (datasets.empty()) {
        fputs("No TIFFs found.\n",stderr);
        return toRetMap;
    }


    return toRetMap;
}

int main (int argc, char *argv[]) {
  GDALAllRegister();


  std::map<std::string, SDataGroup> groupedData = buildDirData();
  for (const auto& [name, structy] : groupedData) {
    std::print("!! {}: matched to {}\n", name, structy);
  }



reboot:
  std::print("\n\n\n\n");
  size_t i = 0;
  for (const auto& [key, value] : groupedData) {
    std::cout << (i + 1) << ") Date: " << value.date << "\n";
    ++i;
  }

  int choice = 0;
  SDataGroup selected; 
  std::cout << "\nPick a num (1-" << groupedData.size() << "): ";
  if (std::cin >> choice && choice >= 1 && choice <= static_cast<int>(groupedData.size())) {
    auto it = groupedData.begin();
    std::advance(it, choice - 1);
    selected = it->second; 
  } else {
    fputs("\nInvalid choice. Exiting application.\n", stderr);
    goto reboot;
  }

  int currentXOff = 0; 
  int currentYOff = 0;
  bool isRemote=false;
  // if(argc<2){
  //   // fputs("needs argument",stderr);
  //
  //
  // }
 
  std::print("path picked: {}\n", selected);

  // std::string pszRemoteURL_BASE(selected.b02Path);
  // std::string pszRemoteURL_BASE(argv[1]);
  // fs::create_directories(cacheDir);
  // std::vector<std::string> bandSuffixes = {"B04", "B03", "B02"};
  
  std::vector<std::vector<int16_t>> bandBuffers(3);
  std::vector<fs::path> paths;
  paths.push_back(selected.red());  //02 = blue
  paths.push_back(selected.green());  //03 = green
  paths.push_back(selected.blue());  //04 = red
  // for (const auto& pathy : paths){
  for (size_t b = 0;b < paths.size(); ++b){ 
    
    int nXOff = 0, nYOff = 0; 
  // for (size_t b = 0; b < bandSuffixes.size(); ++b) {
  //   std::string suffix = bandSuffixes[b];
  //   std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
  //   size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
  //   std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
  //   std::string cacheFileName = baseName + suffix + ".tif";

    // fs::path localFile = cacheDir / cacheFileName;
    fs::path localFile = paths[b];

    std::string activeFilename;
    bool isRemote = false;

    if (fs::exists(localFile)) {
      //std::print("found cached band {}: {}\n", suffix, localFile.string());
      std::print("found cached band: {}\n", localFile.string());
      activeFilename = localFile.string();
    } else{
      std::print("unable toaccess passed tiff. bad name or not downloaded? {}", localFile.string());
      return 1;
    }
    CPLErrorReset();
    GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
    if (hDS == NULL) {
      std::print(stderr, "GDALOpenEx failed for: {}\n", CPLGetLastErrorMsg());
      return 1;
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
    // std::print("TIFF info: \n");
    // std::print("\t- Size: {} x {}\n", poDS->GetRasterXSize(), poDS->GetRasterYSize());
    // std::print("\t- Bands: {}\n", poDS->GetRasterCount()); 


    max_x = poDS->GetRasterXSize();
    max_y = poDS->GetRasterYSize();
    if (b == 0) {
      currentXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
      currentYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
    }
    nXOff = std::clamp((max_x / 2) - (width / 2), 0, max_x - width);
    nYOff = std::clamp((max_y / 2) - (height / 2), 0, max_y - height);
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
    bandBuffers[b].resize(max_x * max_y);
    CPLErr err = poBand->RasterIO(GF_Read, 0, 0, max_x, max_y, bandBuffers[b].data(), max_x, max_y, GDT_Int16, 0, 0);
    GDALClose(hDS);
    if (err != CE_None) {
      std::print(stderr, "critical err on the rasterio step f for {}\n", localFile.string());
      return 1;
    }
  }


  bufRGB.resize(width * height);
  compScreen(currentXOff, currentYOff, bandBuffers);
  float maxReflectance = 3000.0f; 
  compScreen(0, 0, bandBuffers);
  if (SDL_Init(SDL_INIT_VIDEO) < 0) {
    std::print(stderr, "SDL initialization failed: {}\n", SDL_GetError());
    return 1;
  }
  window = SDL_CreateWindow("demo readin tiff rgb view", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 
      width * scale, height * scale, SDL_WINDOW_SHOWN);
  if (!window) {
    std::print(stderr, "sdl2 throw err on create: {}\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  screenSurface = SDL_GetWindowSurface(window);
  visualUpdate();
  bool quit = false;
  SDL_Event e;
  const int panSpeed = 50; 
  while (!quit) {
    bool needsUpdate = false;
    while (SDL_PollEvent(&e) != 0) {
      if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
        quit = true;
      }
      else if (e.type == SDL_KEYDOWN) {
        switch (e.key.keysym.sym) {
          case SDLK_LEFT:
            currentXOff = std::max(0, currentXOff - panSpeed);
            needsUpdate = true;
            break;
          case SDLK_RIGHT:
            currentXOff = std::min(max_x - width, currentXOff + panSpeed);
            needsUpdate = true;
            break;
          case SDLK_UP:
            currentYOff = std::max(0, currentYOff - panSpeed);
            needsUpdate = true;
            break;
          case SDLK_DOWN:
            currentYOff = std::min(max_y - height, currentYOff + panSpeed);
            needsUpdate = true;
            break;
        }
      }
    }

    if (needsUpdate) {
      compScreen(currentXOff, currentYOff, bandBuffers);
      visualUpdate();
    }

    SDL_Delay(16); 
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
