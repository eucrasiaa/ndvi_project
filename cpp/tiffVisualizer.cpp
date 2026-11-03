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
#include <SDL2/SDL.h>
#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_video.h>
#include <format>
#include <optional>
#include <sstream>
#include <chrono>

#include "CacheRead.hpp"
#include "NDVI_NDWI.hpp"


enum ViewModeOptions{
  Color, NDVI, NDWI
};
ViewModeOptions viewMode = Color;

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


float GRADIANT_BAR = 0.5f;

std::vector<SDL_Color> bufRGB;
std::vector<float> bufNDVI;
std::vector<float> bufNDWI;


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
  
  // Clear the screen surface
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      pixels[x + (y * pitch)] = SDL_MapRGB(screenSurface->format, 0, 0, 0);
    }
  }


  for (int y = 0; y < height * scale; ++y) {
    for (int x = 0; x < width * scale; ++x) {
      int srcX = x / scale;
      int srcY = y / scale;
      
      int viewIdx = srcX + (srcY * width);

      int masterX = srcX;
      int masterY = srcY;
      int masterIdx = masterY * max_x + masterX;

      SDL_Color c = {0, 0, 0, 255}; 
      float rawVal = 0.0f;

      bool outOfBounds = (masterX < 0 || masterX >= max_x || masterY < 0 || masterY >= max_y);

      switch (viewMode){
      case Color:
        c = bufRGB[viewIdx];
        break;
        
      case NDVI:
        if (outOfBounds) {
          c = SDL_Color{0, 0, 0, 255};
        } else {
          rawVal = bufNDVI[masterIdx]; // FIXED: Uses masterIdx instead of viewIdx
          if (std::isnan(rawVal)) {
            c = SDL_Color{0, 0, 0, 255}; 
          } else {
            float t = (rawVal + 1.0f) / 2.0f;
            c = GetRedToGreenColor(t, GRADIANT_BAR);
          }
        }
        break;
        
      case NDWI:
        if (outOfBounds) {
          c = SDL_Color{0, 0, 0, 255};
        } else {
          rawVal = bufNDWI[masterIdx]; // FIXED: Uses masterIdx instead of viewIdx
          if (std::isnan(rawVal)) {
            c = SDL_Color{0, 0, 0, 255};
          } else {
            float t = (rawVal + 1.0f) / 2.0f;
            c = GetRedToGreenColor(t, GRADIANT_BAR);
          }
        }
        break;
      }

      pixels[x + (y * pitch)] = SDL_MapRGB(screenSurface->format, c.r, c.g, c.b);
    }
  }

  if (SDL_MUSTLOCK(screenSurface)) {
    SDL_UnlockSurface(screenSurface);
  }
  SDL_UpdateWindowSurface(window);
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
  
  // std::vector<std::vector<int16_t>> bandBuffers(3);
  
  std::vector<std::vector<int16_t>> bandBuffers = calcRGB(selected, width, height, max_x, max_y);
  // for (const auto& pathy : paths){
  bufNDVI = calcNDVI(selected);
  bufNDWI = calcNDWI(selected); 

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
  
      float scalar = 0.05f;
      if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
        quit = true;
      }
      else if (e.type == SDL_KEYDOWN) {

        SDL_Scancode scancode = e.key.keysym.scancode;
        Uint16 mod = e.key.keysym.mod;
        bool isShift = (mod & KMOD_SHIFT) != 0;
        bool isCtrl = (mod & KMOD_CTRL) != 0;
        if(isShift && isCtrl) scalar = 0.001f;
        else if(isShift) scalar = 0.01f;
        else if(isCtrl) scalar = 0.1f; 
        switch (e.key.keysym.sym) {
          case SDLK_LEFT:
            if(viewMode == Color){
              currentXOff = std::max(0, currentXOff - panSpeed);
            }
            else{
              GRADIANT_BAR = std::max(GRADIANT_BAR-scalar,0.0f); 
            }
            needsUpdate = true;
            break;
          case SDLK_RIGHT:
            if(viewMode == Color){
              currentXOff = std::min(max_x - width, currentXOff + panSpeed);
            }
            else{
              GRADIANT_BAR = std::min(GRADIANT_BAR+scalar,1.0f); 

            }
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

          case SDLK_q:
            viewMode = Color; 
            needsUpdate = true;
            break;

          case SDLK_w:
            viewMode = NDVI; 
            needsUpdate = true;
            break;

          case SDLK_e:
            viewMode = NDWI; 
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
