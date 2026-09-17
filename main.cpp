#define SDL_MAIN_HANDLED

#include <cpl_error.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include "gdal_priv.h"
#include "gdal_dataset.h"
#include "cpl_conv.h"
#include <memory>





#include <SDL2/SDL.h>
#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_video.h>

#include <iostream>
#include <filesystem>
#include <ranges>
#include <vector>
#include <map>
namespace fs = std::filesystem;


struct SDataGroup {
  std::string date;
  fs::path b04Path;
  fs::path b08Path;
  fs::path colorPath;
};


inline constexpr float EPSILON = 1e-5f;
inline constexpr bool isZeroApprox(float s) {
  return std::abs(s) < EPSILON;
}


struct GDALDSDEL {
  void operator()(GDALDataset* ds) const {
    puts("del!\n");
    if (ds) {
      GDALClose(ds);
    }
  }
};
using sGDALDataset = std::unique_ptr<GDALDataset,GDALDSDEL>;


SDL_Window* window;// = SDL_CreateWindow("view", SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED, width,height , SDL_WINDOW_SHOWN);
SDL_Surface* screenSurface; //= SDL_GetWindowSurface(window);
int width = 0; 
int height = 0;

int scale = 3;
float GRADIANT_BAR = 0.5f;

std::vector<float> bufNDVI;//(totalPx, 0.0f);


SDL_Color GetRedToGreenColor(float t) {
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
      SDL_Color c = GetRedToGreenColor(bufNDVI[dataIndex]);
      pixels[x + (y * pitch)] = SDL_MapRGB(screenSurface->format,c.r,c.g,c.b);
    }
  }

  if (SDL_MUSTLOCK(screenSurface)) {
    SDL_UnlockSurface(screenSurface);
  }
  SDL_UpdateWindowSurface(window);
}


void processEvent(const SDL_Event& event, bool& run) {

  float scalar = 0.05f;
  if (event.type == SDL_KEYDOWN){//#|| event.type == SDL_KEYUP) {
    if (event.key.repeat != 0) return;
    bool isPressed = (event.type == SDL_KEYDOWN);
    SDL_Scancode scancode = event.key.keysym.scancode;
    Uint16 mod = event.key.keysym.mod;
    bool isShift = (mod & KMOD_SHIFT) != 0;
    bool isCtrl = (mod & KMOD_CTRL) != 0;
    if(isShift && isCtrl) scalar = 0.001f;
    else if(isShift) scalar = 0.01f;
    else if(isCtrl) scalar = 0.1f; 

    if(scancode == SDL_SCANCODE_RIGHT){
      GRADIANT_BAR = std::min(GRADIANT_BAR+scalar,1.0f); 
      visualUpdate();
    }
    if(scancode == SDL_SCANCODE_LEFT){
      GRADIANT_BAR = std::max(GRADIANT_BAR-scalar,0.0f); 
      visualUpdate();
    }
    if(scancode == SDL_SCANCODE_ESCAPE){
      run=false;
    }
  }
  if(event.type == SDL_QUIT){
    run = false;
  } 
}

int main(int argc, char* argv[]) {
  GDALAllRegister();

  fs::path root_path = ".";
  auto dirView = std::views::all(fs::recursive_directory_iterator(root_path));

  // std::vector<fs::directory_entry> tiffs;

  std::map<std::string, SDataGroup> groupedData;
  try {
    for (const fs::directory_entry& entry : dirView) {
      if (!entry.is_regular_file() || entry.path().extension() != ".tiff") {
        continue;
      }
      if (entry.is_symlink()) continue;
      fs::path workingPath = entry.path();
      std::string date_dir = workingPath.parent_path().filename().string();
      std::string filename = workingPath.filename().string();


      if (!groupedData.contains(date_dir)) { 
        groupedData[date_dir] = SDataGroup{ .date = date_dir };
      }
      if (filename.find("B04") != std::string::npos) {
        groupedData[date_dir].b04Path = workingPath;
      } 
      else if (filename.find("B08") != std::string::npos) {
        groupedData[date_dir].b08Path = workingPath;
      }
      else if (filename.find("True_color") != std::string::npos) {
        groupedData[date_dir].colorPath = workingPath;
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
    for (auto& [date, group] : groupedData) {
        datasets.push_back(group);
    }

    if (datasets.empty()) {
        fputs("No TIFFs found.\n",stderr);
        return 0;
    }

reboot:
  for (size_t i = 0; i < datasets.size(); ++i) {
    std::cout << (i + 1) << ") Date: " << datasets[i].date << "\n";
  }

  int choice = 0;
  SDataGroup selected; 
  std::cout << "\nPick a num (1-" << datasets.size() << "): ";
  if (std::cin >> choice && choice >= 1 && choice <= static_cast<int>(datasets.size())) {
    selected = datasets[choice - 1];
  } else {
    fputs("\nInvalid choice. Exiting application.\n",stderr);
  }


  const char* b4TiffPath = selected.b04Path.c_str();
  const char* b8TiffPath = selected.b08Path.c_str();// "2023-02-04-00_00_2023-02-04-23_59_Sentinel-2_L1C_B08_(Raw).tiff";
  // const char* trueColorPath = "2023-02-04-00_00_2023-02-04-23_59_Sentinel-2_L1C_True_color.tiff";

  // const char* b4TiffPath = "2023-02-04-00_00_2023-02-04-23_59_Sentinel-2_L1C_B04_(Raw).tiff";
  // const char* b8TiffPath = "2023-02-04-00_00_2023-02-04-23_59_Sentinel-2_L1C_B08_(Raw).tiff";
  // const char* trueColorPath = "2023-02-04-00_00_2023-02-04-23_59_Sentinel-2_L1C_True_color.tiff";
  const char* outPath = "result.tiff";

  sGDALDataset b4Dataset(static_cast<GDALDataset*>(GDALOpen(b4TiffPath, GA_ReadOnly)));
  sGDALDataset b8Dataset(static_cast<GDALDataset*>(GDALOpen(b8TiffPath, GA_ReadOnly)));
  // GDALDataset* b4Dataset = (GDALDataset*) GDALOpen(b4TiffPath, GA_ReadOnly);
  // GDALDataset* b8Dataset = (GDALDataset*) GDALOpen(b8TiffPath, GA_ReadOnly);

  if (!b4Dataset || !b8Dataset) {
    fputs("error opening a tiff!", stderr);
    return 1;
  }

  width = b4Dataset->GetRasterXSize();
  height = b4Dataset->GetRasterYSize();
  if( width != b8Dataset->GetRasterXSize() || height != b8Dataset->GetRasterYSize() ){
    fputs("mismatched sizes!",stderr);
    return 1;
  }
  int totalPx = width * height;

  GDALRasterBand* b4Band = b4Dataset->GetRasterBand(1);
  GDALRasterBand* b8Band = b8Dataset->GetRasterBand(1);

  std::vector<float> bufB4(totalPx);
  std::vector<float> bufB8(totalPx);
  // std::vector<float> bufNDVI(totalPx, 0.0f);
  bufNDVI = std::vector<float>(totalPx, 0.0f);

  CPLErr err1 =b4Band->RasterIO(GF_Read, 0, 0, width, height, &bufB4[0], width, height, GDT_Float32, 0, 0);
  CPLErr err2= b8Band->RasterIO(GF_Read, 0, 0, width, height, &bufB8[0], width, height, GDT_Float32, 0, 0);
  if (err1 == CE_Failure || err2 == CE_Failure) {
    fputs("couldnt read raster data", stderr);
    return 1;
  }
  for (int i = 0; i < totalPx; ++i) {
    float r = bufB4[i];
    float nir = bufB8[i];
    if ((nir + r) == 0.0f || r == 0.0f || nir == 0.0f) {
      bufNDVI[i] = std::nanf("");

      // std::cout<<"badzeroVal? "<<bufNDVI[i]<<"\n";
    } else {
      bufNDVI[i] = (nir - r) / (nir + r);
    }
    // if (isZeroApprox(bufNDVI[i])){
    //   std::cout<<"zeroVal? "<<bufNDVI[i]<<"\n";
    // }
  }





  GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
  if (!driver) {
    fputs("geotiff driver unavailable",stderr);
    return 1;
  }

  sGDALDataset outDataset(driver->Create(outPath, width, height, 1, GDT_Float32, nullptr));
  double geo_transform[6];
  if (b8Dataset->GetGeoTransform(geo_transform) == CE_None) {
    outDataset->SetGeoTransform(geo_transform);
  }
  outDataset->SetProjection(b8Dataset->GetProjectionRef());

  GDALRasterBand* outBand = outDataset->GetRasterBand(1);
  outBand->SetNoDataValue(std::nanf("")); 
  err1= outBand->RasterIO(GF_Write, 0, 0, width, height, &bufNDVI[0], width, height, GDT_Float32, 0, 0);

  if (err1 == CE_Failure) {
    fputs("failed to write data!", stderr);
    // SDL_DestroyWindow(window);
    // SDL_Quit();
    return 1;
  }
  puts("dine!\n");



  if (SDL_Init(SDL_INIT_VIDEO) < 0) {
    return 1;
  }
  window = SDL_CreateWindow("view", SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED, width*scale,height*scale, SDL_WINDOW_SHOWN);
  screenSurface = SDL_GetWindowSurface(window);

  auto [min_it, max_it] = std::minmax_element(bufNDVI.begin(), bufNDVI.end(), 
      [](float a, float b) {
      if(std::isnan(a)){a=0.0f;}
      if(std::isnan(b)){b=0.0f;}
      return a < b;
      }
      );
  float current_min = *min_it;
  float current_max = *max_it;
  float current_range = current_max - current_min;
  if (current_range == 0.0f) {
    std::fill(bufNDVI.begin(), bufNDVI.end(), 0.0f);
    fputs("fucked up fill",stderr);
    // return 0;
  }

  for (float& val : bufNDVI) {
    val = ((val - current_min) / current_range); 
    // std::cout<<val<<'\n';
  } 



  // GDALRasterBand* poBand = poDataset->GetRasterBand(1);
  // if (poBand == nullptr) {
  //   fputs("error opening band", stderr);
  //   GDALClose(poDataset);
  //   return 1;
  // }
  // int nXSize = poDataset->GetRasterXSize();
  // int nYSize = poDataset->GetRasterYSize();
  // int nTotalPixels = nXSize * nYSize;
  // std::vector<float> buffer(nTotalPixels);
  // CPLErr err = poBand->RasterIO(GF_Read, 0, 0, nXSize, nYSize, buffer.data(), nXSize, nYSize, GDT_Float32, 0, 0);
  // if (err == CE_Failure) {
  //   fputs("couldnt read raster data", stderr);
  //   GDALClose(poDataset);
  //   return 1;
  // }
  // float minVal = std::numeric_limits<float>::max();
  // float maxVal = -std::numeric_limits<float>::max();
  // int nonZeroCount = 0;
  //
  // for (float pixel : buffer) {
  //   if (std::isfinite(pixel)) {
  //     if (pixel < minVal) minVal = pixel;
  //     if (pixel > maxVal) maxVal = pixel;
  //     if (pixel > 0.0f)   nonZeroCount++;
  //   }
  // }
  //
  // std::cout << "--- Data Verification ---" << std::endl;
  // std::cout << "Total pixels read: " << buffer.size() << std::endl;
  // std::cout << "Non-zero pixels:   " << nonZeroCount << std::endl;
  // std::cout << "Actual Min Value:  " << minVal << std::endl;
  // std::cout << "Actual Max Value:  " << maxVal << std::endl;
  //

  // GDALClose(b4Dataset);
  // GDALClose(b8Dataset);

  visualUpdate();
  SDL_Event event;
  bool run = true;
  while(run){
    while (SDL_PollEvent(&event)) {
      processEvent(event, run);
    }

    SDL_Delay(16);  
  }
  
  SDL_DestroyWindow(window);

  goto reboot;
cleanup:
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
