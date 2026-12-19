#include <SDL2/SDL.h>
#include <SDL2/SDL_video.h>
#include <type_traits>
#include "SDLView.hpp"
namespace tiffTools::SDL{
  constexpr float GRADIENT_BAR = 0.5f;

  SDL_Color GetRedToGreenColor(float t) {
    if (!(t > 0.0f)) return {255, 0, 0, 255};
    if (t >= 1.0f) return {0, 255, 0, 255};
    Uint8 r = 255;
    Uint8 g = 255;

    if (t < GRADIENT_BAR) {
      g = static_cast<Uint8>((t / GRADIENT_BAR) * 255.0f + 0.5f);
    } else {
      const float factor = (t - GRADIENT_BAR) / (1.0f - GRADIENT_BAR);
      r = static_cast<Uint8>((1.0f - factor) * 255.0f + 0.5f);
    }

    return {r, g, 0, 255};
  }

  // namespace detail{
    constexpr int map_to_byte(int value, int max_val) noexcept {
      if (max_val <= 0) return 0;
      if( value == -9999) return 0;
      const std::int64_t v = std::clamp(value, 0, max_val);
      const std::int64_t m = max_val;
      return static_cast<int>((v * 255 + (m / 2)) / m);
    }
  // }//namespace detail


  //im gonna just pray
  template <typename T>
    void open(std::span<const Raster<T>> rasters, Mode mode){
      if (rasters.empty()) {
        std::print(stderr,"no rasters passed size?\n");
        return;
      }

      const std::size_t expected = [&]() -> std::size_t {
        switch (mode) {
          case Mode::SINGLE: return 1;
          case Mode::RGB:    return 3;
        }
        std::unreachable();
      }();

      const auto status = rasters.size() <=> expected;
      if (status == std::strong_ordering::less) {
        std::println(stderr, "Error!! expected at least {} rasters: got {}", expected, rasters.size());
        return;
      }
      if (status == std::strong_ordering::greater) {
        std::println(stderr, "Warning!! expected {} rasters, got {}: continuuing..", expected, rasters.size());
      }
      ensureSDLInitalized();
      int width = rasters[0].width;
      int height = rasters[0].height; 

      if(width>1000 && height>1000){
        std::print(stderr,"no scaling implemented :<  too big sorry \n");
        return;
      } 
      constexpr int TARGET_MAX_DIM = 1000;
      double scale = static_cast<double>(TARGET_MAX_DIM) / std::max(width, height);
      scale = std::max(1.0, scale); 
      int winWidth  = static_cast<int>(width * scale);
      int winHeight = static_cast<int>(height * scale);
      

      bool allSameSize = std::ranges::all_of(rasters, [width, height](const auto& r) {
          return r.width == width && r.height == height;
          });
      if(!allSameSize){
        std::print(stderr,"passed rasters dont all have same size?\n");
        return;
      }

      SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
      SDL_Window* window = SDL_CreateWindow("Streaming Texture", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,winWidth, winHeight,0);// SDL_WINDOW_RESIZABLE);
      SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
      SDL_Texture* texture = SDL_CreateTexture( renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height );
      std::vector<uint32_t> pixels(width * height, 0xFF000000); 

      switch(mode){

        case Mode::SINGLE:
          {
            T maxVal = T{0};
            if constexpr (!std::is_floating_point_v<T>) {
              maxVal = std::ranges::max(rasters[0].data);
            }
            for (int y = 0; y < height; ++y) {
              for (int x = 0; x < width; ++x) {
                size_t srcIdx = static_cast<size_t>(y) * width + x;
                const T val = rasters[0].data[srcIdx];
                uint32_t calcPx = 0xFF000000; 

                if constexpr (std::is_floating_point_v<T>) {
                  if (val > T{-9998}) {
                    // static_cast<float>(val) -> [0.0, 1.0] range   red== <0 
                    // static_cast<float>(val) + 1.0f) * 0.5f  -> [-1.0, 1.0] range
                    const float normalized = static_cast<float>(val);
                    const SDL_Color c = GetRedToGreenColor(normalized);
                    calcPx = (255u << 24) | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b);
                  }
                } else {
                  const uint8_t gray = map_to_byte(val, static_cast<int>(maxVal));
                  calcPx = (255u << 24) | (uint32_t(gray) << 16) | (uint32_t(gray) << 8) | uint32_t(gray);
                }
                pixels[y * width + x] = calcPx;
              }
            }
          }
          break;
        case Mode::RGB:
          {
            auto to_byte = [](T val, T minV, T maxV) -> uint8_t {
              T nodata = std::numeric_limits<T>::lowest();
              if (val == T{nodata} || maxV <= minV) return 0;
              double norm = (static_cast<double>(val) - static_cast<double>(minV)) /
                (static_cast<double>(maxV) - static_cast<double>(minV));
              return static_cast<uint8_t>(std::clamp(norm * 255.0 + 0.5, 0.0, 255.0));
            };

            auto [rMin, rMax] = std::ranges::minmax(rasters[0].data);
            auto [gMin, gMax] = std::ranges::minmax(rasters[1].data);
            auto [bMin, bMax] = std::ranges::minmax(rasters[2].data);

            std::println("RGB ranges -> R:[{}, {}] G:[{}, {}] B:[{}, {}]", rMin, rMax, gMin, gMax, bMin, bMax);

            for (int y = 0; y < height; ++y) {
              for (int x = 0; x < width; ++x) {
                size_t srcIdx = static_cast<size_t>(y) * width + x;
                uint32_t r = to_byte(rasters[0].data[srcIdx], rMin, rMax);
                uint32_t g = to_byte(rasters[1].data[srcIdx], gMin, gMax);
                uint32_t b = to_byte(rasters[2].data[srcIdx], bMin, bMax);
                pixels[y * width + x] = (255u << 24) | (r << 16) | (g << 8) | b;
              }
            }
          }
          break;
          // {
          //   int rMax = std::ranges::max(rasters[0].data);
          //   int gMax = std::ranges::max(rasters[1].data);
          //   int bMax = std::ranges::max(rasters[2].data);
          //   for (int y = 0; y < height; ++y) {
          //     for (int x = 0; x < width; ++x) {
          //       size_t srcIdx = static_cast<size_t>(y) * width + x;
          //       // expect passed in R -> G -> B
          //       uint8_t b =  map_to_byte( rasters[2].data[srcIdx], bMax);
          //       uint8_t g =  map_to_byte( rasters[1].data[srcIdx], gMax);
          //       uint8_t r =  map_to_byte( rasters[0].data[srcIdx], rMax);
          //       // uint8_t g =  map_to_byte(b3.intVec[srcIdx], b3max);
          //       // uint8_t r =  map_to_byte(b4.intVec[srcIdx], b4max);
          //       pixels[y * width + x] = (255 << 24) | (r << 16) | (g << 8) | b;
          //     }
          //   }
          // }
          // break;
      }//switch end
 
      int pitch = width * sizeof(uint32_t);
      SDL_Event event;
      bool running = true;
      SDL_UpdateTexture(texture, nullptr, pixels.data(), pitch);
      SDL_RenderClear(renderer);
      SDL_RenderCopy(renderer, texture, nullptr, nullptr);
      SDL_RenderPresent(renderer);
      while (running) {
        while (SDL_PollEvent(&event)) {
          if (event.type == SDL_QUIT) {
            running = false;
          } 
        }
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr); 
        SDL_RenderPresent(renderer);
        // SDL_Delay(16);
        SDL_Delay(16);
      }



      SDL_DestroyTexture(texture);
      SDL_DestroyRenderer(renderer);
      SDL_DestroyWindow(window);
      SDL_Quit();

    }


  template <typename T>
  void open(const Raster<T>& raster, Mode mode) {
    open(std::span<const Raster<T>>{&raster, 1}, mode);
  }

  template void open<short>(std::span<const Raster<short>>, Mode);
  template void open<short>(const Raster<short>&, Mode);

  template void open<uint8_t>(std::span<const Raster<uint8_t>>, Mode);
  template void open<uint8_t>(const Raster<uint8_t>&, Mode);

  template void open<uint16_t>(std::span<const Raster<uint16_t>>, Mode);
  template void open<uint16_t>(const Raster<uint16_t>&, Mode);

  template void open<int>(std::span<const Raster<int>>, Mode);
  template void open<int>(const Raster<int>&, Mode);

  template void open<float>(std::span<const Raster<float>>, Mode);
  template void open<float>(const Raster<float>&, Mode);

}

