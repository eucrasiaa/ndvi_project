#pragma once 
#include "tiffIO.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_main.h>
#include <span>


namespace tiffTools::SDL{
  enum class Mode: uint8_t {
    SINGLE = 1,
    RGB = 2,
  };
  template <typename T>
  void open(std::span<const Raster<T>> rasters, Mode mode);

  template <typename T>
  void open(const Raster<T>& raster, Mode mode);

  // namespace detail{
    constexpr int map_to_byte(int value, int max_val) noexcept;
    inline void ensureSDLInitalized() {
      static std::once_flag initFlag;
      std::call_once(initFlag, []() {
          printf("sdl triggered \n");
          SDL_SetMainReady();
          SDL_Init(SDL_INIT_VIDEO);
          }); 
    }
  // }//namespace detail

}//namespace tiffTools::SDL
