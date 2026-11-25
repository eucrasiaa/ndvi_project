/* 


g++ $(sdl2-config --cflags) -std=c++23 -Iinclude -I/usr/include/gdal -lgdal -lSDL2 $(sdl2-config --libs) -o tiffInfo tiffInfo.cpp && ./tiffInfo

g++ $(sdl2-config --cflags) -std=c++23 -Iinclude -I/usr/include/gdal -lgdal -lSDL2 -o tiffInfo tiffInfo.cpp


g++ -std=c++23 -Iinclude -I/usr/include/gdal $(sdl2-config --cflags) tiffInfo.cpp -o tiffInfo -lSDL2 -lgdal $(sdl2-config --libs) && ./tiffInfo

*/
#define SDL_MAIN_HANDLED

#include <cstdint>
#include <gdal.h>
#include <gdal_dataset.h>
#include <gdal_fwd.h>
#include <gdal_priv.h>
#include <print>

#include <SDL2/SDL.h>
#include <SDL2/SDL_video.h>
#include <vector>

#include "../cpp/CacheRead.hpp"


auto datasetDeleter = [](GDALDatasetH hDS) {
  if (hDS != nullptr) {
    GDALClose(hDS);
  }
};

std::unique_ptr<void, decltype(datasetDeleter)> open(const char* fileName){
  return std::unique_ptr<void, decltype(datasetDeleter)> (GDALOpen(fileName, GA_ReadOnly), datasetDeleter);
}
// hDataset(
//     GDALOpen("input.tif", GA_ReadOnly),
//     datasetDeleter
//     );

const char* b2TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B02.tif";
const char* b3TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B03.tif";
const char* b4TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B04.tif";
const char* b8TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B08.tif";
const char* b8aTiffPath = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B8A.tif";
const char* b11TiffPath = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B11.tif";

template <typename T>
concept StringLike = std::convertible_to<T, std::string_view>;

//template <typename T, typename = std::enable_if_t<std::is_convertible_v<T, std::string_view>>>
class combo{
  public:
    GDALDatasetUniquePtr dataset;
    GDALRasterBand* band;
    int width, height;
    std::vector<std::int16_t> intVec;
    std::vector<float> floatVec;

    combo(const StringLike auto& filePath, unsigned int flags =GDAL_OF_RASTER | GDAL_OF_READONLY ){
      std::string_view sv = filePath;
      dataset= GDALDatasetUniquePtr(GDALDataset::Open(std::string(sv).c_str(), flags));
      if(dataset != nullptr && dataset->GetRasterCount() > 0){
        band = dataset->GetRasterBand(1);
      } 
      width = dataset->GetRasterXSize();
      height = dataset->GetRasterYSize();


    }

    ~combo(){
      dataset->Close();
    }

    bool buildFloat(){ return build(GDALDataType::GDT_Float32); }
    bool buildInt(){ return build(GDALDataType::GDT_Int16); }
    struct intpair{
      int a,b;
    };
    intpair halfScale(){
      if (height % 2 == 0 && width % 2 == 0) {
        return {width / 2, height / 2};
      }
      return {width / 2, height / 2};
    }
  private:
    bool build(GDALDataType type){

      void* buff; 
      if(type == GDALDataType::GDT_Float32){
        floatVec.resize(static_cast<size_t>(width) * height);
        buff = floatVec.data();
      }
      else{
        intVec.resize(static_cast<size_t>(width) * height);
        buff = intVec.data();
      }
      // static_cast<void*>(floatVec.data()) : intVec.data(), 
      CPLErr eErr = band->RasterIO(
          GF_Read,
          0, 0, width, height,
          // (type == GDALDataType::GDT_Float32) ? static_cast<void*>(floatVec.data()) : intVec.data(), 
          buff,
          width, height,                 // Buffer dimensions
          type,                    // Buffer data type (auto-converts from source type)
          0, 0                            // Pixel & line spacing (0 = tightly packed)
          );
      if (eErr != CE_None) return false;
      return true;
    }
};


constexpr int map_to_byte(int value, int max_val) noexcept {
    if (max_val <= 0) return 0;
    if( value == -9999) return 0;
    const std::int64_t v = std::clamp(value, 0, max_val);
    const std::int64_t m = max_val;
    return static_cast<int>((v * 255 + (m / 2)) / m);
}
int main (int argc, char *argv[]) {
  GDALAllRegister();
  SDL_SetMainReady(); 



  std::filesystem::path targetPath = std::filesystem::current_path(); 

  if (argc > 1) {
    std::error_code ec;
    std::filesystem::path candidate(argv[1]);
    if (std::filesystem::exists(candidate, ec) && !ec && std::filesystem::is_directory(candidate, ec)) {
      targetPath = candidate;
    }
  }
  std::print("using: {}", targetPath.c_str());
  std::map<std::string, SDataGroup> groupedData = buildDirData(targetPath);
 
  // std::print("path picked: {}\n", selected);

  // std::string pszRemoteURL_BASE(selected.b02Path);
  // std::string pszRemoteURL_BASE(argv[1]);
 

  // for (const auto& [name, structy] : groupedData) {
  //   std::print("!! {}: matched to {}\n", name, structy);
  // }


reboot:
  std::print("\n\n\n\n");
  size_t i = 0;
  for (const auto& [key, value] : groupedData) {
    std::cout << (i + 1) << ") Tile: "<< value.tile << " ->  Date: " << value.date << "\n";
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

  // if(argc<2){
  //   // fputs("needs argument",stderr);
  //
  //
  // }
 
  std::print("path picked: {}\n", selected);

  combo b2(selected.b02Path.c_str());
  combo b3(selected.b03Path.c_str());
  combo b4(selected.b04Path.c_str());
  // combo b2(b2TiffPath);
  // combo b3(b3TiffPath);
  // combo b4(b4TiffPath);
  b2.buildInt();
  b3.buildInt();
  b4.buildInt();


  double geoTransforms[6];
  bool bHasGeoTransform = (b2.dataset->GetGeoTransform(geoTransforms) == CE_None);
  std::print("{} top left-x  Long\n {} W-E resolution (px width)\n {} row res \n {} top-left y Lat\n {} col rot \n {} N-S resolution (px height)\n" ,geoTransforms[0], geoTransforms[1], geoTransforms[2], geoTransforms[3], geoTransforms[4], geoTransforms[5] );

  int b2max = std::ranges::max(b2.intVec);
  int b3max = std::ranges::max(b3.intVec);
  int b4max = std::ranges::max(b4.intVec);

  b2max/=2; b3max/=2; b4max/=2;
    
  SDL_Init(SDL_INIT_VIDEO);
  auto [w,h] = b2.halfScale();
  SDL_Window* window = SDL_CreateWindow("Streaming Texture", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w,h, 0);
  SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

  SDL_Texture* texture = SDL_CreateTexture( renderer, SDL_PIXELFORMAT_ARGB8888,
      SDL_TEXTUREACCESS_STREAMING, w, h );



  bool running = true;
  bool needsRedraw = true;
  SDL_Event event;
  int offset = 0;
  double zoom = 0.5;
  const double minZoom = 0.5;
  const double maxZoom = 8.0;

  std::vector<uint32_t> pixels(w * h, 0xFF000000); 
  int pitch = w * sizeof(uint32_t);
  int offsetX = 0;
  int offsetY = 0;


 auto clampCamera = [&]() {
        int visibleSrcW = static_cast<int>(w / zoom);
        int visibleSrcH = static_cast<int>(h / zoom);
        int maxOffsetX = std::max(0, b2.width - visibleSrcW);
        int maxOffsetY = std::max(0, b2.height - visibleSrcH);
        offsetX = std::clamp(offsetX, 0, maxOffsetX);
        offsetY = std::clamp(offsetY, 0, maxOffsetY);
    };
 auto applyZoom = [&](double factor) {
        double oldZoom = zoom;
        zoom = std::clamp(zoom * factor, minZoom, maxZoom);
        if (zoom == oldZoom) return;

        // Keep the center pixel of the screen stationary while zooming
        int centerSrcX = offsetX + static_cast<int>((w / 2.0) / oldZoom);
        int centerSrcY = offsetY + static_cast<int>((h / 2.0) / oldZoom);

        offsetX = centerSrcX - static_cast<int>((w / 2.0) / zoom);
        offsetY = centerSrcY - static_cast<int>((h / 2.0) / zoom);
        clampCamera();
    };
  const int panStep = 50;
  const int maxOffsetX = std::max(0, b2.width - w);
  const int maxOffsetY = std::max(0, b2.height - h);
  for (int y = 0; y < w; ++y) {
    for (int x = 0; x < h; ++x) {
      size_t srcIdx = (y * 2) * b2.width + (x * 2);
      //02 = blue
       //03 = green
      //04 = red

      uint8_t b =  map_to_byte(b2.intVec[srcIdx], b2max); //std::lerp(0, b2max, b2.intVec[srcIdx]);
      uint8_t g =  map_to_byte(b3.intVec[srcIdx], b3max); //std::lerp(0, b2max, b2.intVec[srcIdx]);
      uint8_t r =  map_to_byte(b4.intVec[srcIdx], b4max); //std::lerp(0, b2max, b2.intVec[srcIdx]);
      // uint8_t r = (x + offset) % 256;
      // uint8_t g = (y + offset) % 256;
      // uint8_t b = 128;
      pixels[y * w + x] = (255 << 24) | (r << 16) | (g << 8) | b;
    }
  }
  SDL_UpdateTexture(texture, nullptr, pixels.data(), pitch);
  SDL_RenderClear(renderer);
  SDL_RenderCopy(renderer, texture, nullptr, nullptr);
  SDL_RenderPresent(renderer);
 while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN) {
                // Scale pan step so arrow keys move ~10% of the visible screen regardless of zoom
                int panStepX = std::max(1, static_cast<int>((w / zoom) * 0.1));
                int panStepY = std::max(1, static_cast<int>((h / zoom) * 0.1));

                switch (event.key.keysym.sym) {
                    case SDLK_RIGHT: offsetX += panStepX; needsRedraw = true; break;
                    case SDLK_LEFT:  offsetX -= panStepX; needsRedraw = true; break;
                    case SDLK_DOWN:  offsetY += panStepY; needsRedraw = true; break;
                    case SDLK_UP:    offsetY -= panStepY; needsRedraw = true; break;

                    // Zoom In (+ or =) / Zoom Out (-) / Reset (0)
                    case SDLK_EQUALS:
                    case SDLK_KP_PLUS:  applyZoom(1.5); needsRedraw = true; break;
                    case SDLK_MINUS:
                    case SDLK_KP_MINUS: applyZoom(1.0 / 1.5); needsRedraw = true; break;
                    case SDLK_0:        zoom = 0.5; offsetX = 0; offsetY = 0; needsRedraw = true; break;

                    case SDLK_ESCAPE:   running = false; break;
                }
                clampCamera();
            }
        }

        if (needsRedraw) {
            // Update window title so you always know where you are looking
            std::string title = std::format(
                "TIFF Viewer | Zoom: {:.2f}x | Top-Left: ({}, {}) | Size: {}x{}",
                zoom, offsetX, offsetY, b2.width, b2.height
            );
            SDL_SetWindowTitle(window, title.c_str());

            for (int y = 0; y < h; ++y) {
                int srcY = std::min(b2.height - 1, offsetY + static_cast<int>(y / zoom));
                for (int x = 0; x < w; ++x) {
                    int srcX = std::min(b2.width - 1, offsetX + static_cast<int>(x / zoom));
                    size_t srcIdx = static_cast<size_t>(srcY) * b2.width + srcX;

                    uint8_t b = map_to_byte(b2.intVec[srcIdx], b2max);
                    uint8_t g = map_to_byte(b3.intVec[srcIdx], b3max);
                    uint8_t r = map_to_byte(b4.intVec[srcIdx], b4max);

                    pixels[y * w + x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
                }
            }

            SDL_UpdateTexture(texture, nullptr, pixels.data(), pitch);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
            needsRedraw = false;
        }

        SDL_Delay(16);
    }

  // while (running) {
  //   while (SDL_PollEvent(&event)) {
  //     if (event.type == SDL_QUIT) {
  //       running = false;
  //     } else if (event.type == SDL_KEYDOWN) {
  //       switch (event.key.keysym.sym) {
  //         case SDLK_RIGHT: offsetX += panStep; needsRedraw = true; break;
  //         case SDLK_LEFT:  offsetX -= panStep; needsRedraw = true; break;
  //         case SDLK_DOWN:  offsetY += panStep; needsRedraw = true; break;
  //         case SDLK_UP:    offsetY -= panStep; needsRedraw = true; break;
  //         case SDLK_ESCAPE: running = false; break;
  //       }
  //       offsetX = std::clamp(offsetX, 0, maxOffsetX);
  //       offsetY = std::clamp(offsetY, 0, maxOffsetY);
  //     }
  //   }
  //
  //   if (needsRedraw) {
  //     for (int y = 0; y < h; ++y) {
  //       for (int x = 0; x < w; ++x) {
  //         size_t srcIdx = static_cast<size_t>(y + offsetY) * b2.width + (x + offsetX);
  //         uint8_t b = map_to_byte(b2.intVec[srcIdx], b2max);
  //         uint8_t g = map_to_byte(b3.intVec[srcIdx], b3max);
  //         uint8_t r = map_to_byte(b4.intVec[srcIdx], b4max);
  //         pixels[y * w + x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
  //       }
  //     }
  //
  //     SDL_UpdateTexture(texture, nullptr, pixels.data(), pitch);
  //     SDL_RenderClear(renderer);
  //     SDL_RenderCopy(renderer, texture, nullptr, nullptr);
  //     SDL_RenderPresent(renderer);
  //     needsRedraw = false;
  //   }
  //
  //   SDL_Delay(16);
  // }
  // while (running) {
  //   while (SDL_PollEvent(&event)) {
  //     if (event.type == SDL_QUIT) running = false;
  //   }
  // }
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();

  return 0;
}


int writeToTif(){
  GDALDatasetUniquePtr gdalDataset(GDALDataset::Open(b2TiffPath, GDAL_OF_RASTER | GDAL_OF_READONLY));
  // auto gdalDataset = open(activeFile);

  int width = gdalDataset->GetRasterXSize();
  int height = gdalDataset->GetRasterXSize();
  int bands = gdalDataset->GetRasterCount();

  std::print("width: {}, height: {}, bands: {}\n", width, height, bands);
  auto bandH = gdalDataset->GetRasterBand(1);
  GDALDataType type = GDALGetRasterDataType(bandH);
  if(type == GDALDataType::GDT_Unknown){
    std::print("unknown type :( {}\n", static_cast<int>(type));
  }
  else if(type <= GDALDataType::GDT_Int64){
    std::print("int type! {}\n", static_cast<int>(type));
  }
  else{
    std::print("float type! {}\n", static_cast<int>(type));
  }
  int nBlockXSize, nBlockYSize;
  GDALGetBlockSize(bandH,&nBlockXSize, &nBlockYSize);
  std::print(" block size: {} x {}\n", nBlockXSize,nBlockYSize);

  // Err 	RasterIO (GDALRWFlag eRWFlag, int nXOff, int nYOff, int nXSize, int nYSize, void *pData, int nBufXSize, int nBufYSize, GDALDataType eBufType, GSpacing nPixelSpace, GSpacing nLineSpace, GDALRasterIOExtraArg *psExtraArg)
  //  	Read/write a region of image data for this band.
  //
  // template<class T >
  // CPLErr 	ReadRaster (T *pData, size_t nArrayEltCount=0, double dfXOff=0, double dfYOff=0, double dfXSize=0, double dfYSize=0, size_t nBufXSize=0, size_t nBufYSize=0, GDALRIOResampleAlg eResampleAlg=GRIORA_NearestNeighbour, GDALProgressFunc pfnProgress=nullptr, void *pProgressData=nullptr) const
  //  	Read a region of image data for this band.
  //
  // template<class T >
  // CPLErr 	ReadRaster (std::vector< T > &vData, double dfXOff=0, double dfYOff=0, double dfXSize=0, double dfYSize=0, size_t nBufXSize=0, size_t nBufYSize=0, GDALRIOResampleAlg eResampleAlg=GRIORA_NearestNeighbour, GDALProgressFunc pfnProgress=nullptr, void *pProgressData=nullptr) const
  //  	Read a region of image data for this band.

  std::vector<std::int16_t> dataAsInt;
  std::vector<float> dataAsFloat;

  double geoTransforms[6];
  bool bHasGeoTransform = (gdalDataset->GetGeoTransform(geoTransforms) == CE_None);
  std::print("{} top left-x  Long\n {} W-E resolution (px width)\n {} row res \n {} top-left y Lat\n {} col rot \n {} N-S resolution (px height)\n" ,geoTransforms[0], geoTransforms[1], geoTransforms[2], geoTransforms[3], geoTransforms[4], geoTransforms[5] );
  // gt[0] = Top-left X coordinate (Easting / Longitude)
  // gt[1] = W-E pixel resolution (pixel width)
  // gt[2] = Row rotation (typically 0)
  // gt[3] = Top-left Y coordinate (Northing / Latitude)
  // gt[4] = Column rotation (typically 0)
  // gt[5] = N-S pixel resolution (pixel height, usually negative)

  // const OGRSpatialReference* poSRS = gdalDataset->GetSpatialRef();
  GDALRasterBand* band2band = gdalDataset->GetRasterBand(1);
  std::vector<int16_t> band2Data(static_cast<size_t>(width) * height);

  //read
  CPLErr eErr = band2band->RasterIO(
      GF_Read,                        // Read mode
      0, 0, width, height,           // Window in file (xOff, yOff, xSize, ySize)
      band2Data.data(),                  // Destination buffer
      width, height ,                 // Buffer dimensions
      GDT_Int16,                    // Buffer data type (auto-converts from source type)
      0, 0                            // Pixel & line spacing (0 = tightly packed)
      );
  if (eErr != CE_None) return 1;




  GDALDriver* poDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
  // CPLStringList creationOptions;
  // creationOptions.SetNameValue("COMPRESS", "LZW");

  char** papszOptions = nullptr;
  papszOptions = CSLSetNameValue(papszOptions, "TILED", "YES");
  papszOptions = CSLSetNameValue(papszOptions, "COMPRESS", "LZW");
  // GDALDatasetUniquePtr copiedVer(
  //   poDriver->CreateCopy("output.tif", gdalDataset.get(), FALSE, papszOptions, nullptr, nullptr)
  // );
  // CHOP: poDriver->Create("output.tif", xsize, ysize, num_bands, GDT_Float32)
  // CSLDestroy(papszOptions);
  GDALDatasetUniquePtr copiedVer(
      poDriver->Create("output.tif", width, height, 3, GDT_Int16, papszOptions)
      );

  double adfGeoTransform[6];
  if (gdalDataset->GetGeoTransform(geoTransforms) == CE_None) {
    copiedVer->SetGeoTransform(geoTransforms);
  }
  copiedVer->SetProjection(gdalDataset->GetProjectionRef());



  GDALRasterBand* out2ndband = copiedVer->GetRasterBand(1);
  eErr = out2ndband->RasterIO(
      GF_Write,
      0, 0, width, height,
      band2Data.data(),
      width, height,
      GDT_Int16,
      0, 0
      );


  GDALDatasetUniquePtr gdalDataset_3(GDALDataset::Open(b3TiffPath,GDAL_OF_RASTER | GDAL_OF_READONLY));
  GDALRasterBand* band3band = gdalDataset_3->GetRasterBand(1);
  GDALDatasetUniquePtr gdalDataset_4(GDALDataset::Open(b4TiffPath,GDAL_OF_RASTER | GDAL_OF_READONLY));
  GDALRasterBand* band4band = gdalDataset_4->GetRasterBand(1);
  std::vector<int16_t> band3Data(static_cast<size_t>(width) * height);
  std::vector<int16_t> band4Data(static_cast<size_t>(width) * height);




  eErr = band3band->RasterIO(
      GF_Read,                        // Read mode
      0, 0, width, height,           // Window in file (xOff, yOff, xSize, ySize)
      band3Data.data(),                  // Destination buffer
      width, height ,                 // Buffer dimensions
      GDT_Int16,                    // Buffer data type (auto-converts from source type)
      0, 0                            // Pixel & line spacing (0 = tightly packed)
      );
  if (eErr != CE_None) return 1;
  eErr = band4band->RasterIO(
      GF_Read,                        // Read mode
      0, 0, width, height,           // Window in file (xOff, yOff, xSize, ySize)
      band4Data.data(),                  // Destination buffer
      width, height ,                 // Buffer dimensions
      GDT_Int16,                    // Buffer data type (auto-converts from source type)
      0, 0                            // Pixel & line spacing (0 = tightly packed)
      );
  if (eErr != CE_None) return 1;




  // copiedVer->AddBand(GDALDataType::GDT_Int16);
  GDALRasterBand* out3ndband = copiedVer->GetRasterBand(2);
  eErr = out3ndband->RasterIO(
      GF_Write,
      0, 0, width, height,
      band3Data.data(),
      width, height,
      GDT_Int16,
      0, 0
      );

  // copiedVer->AddBand(GDALDataType::GDT_Int16);
  GDALRasterBand* out4rdBand = copiedVer->GetRasterBand(3);
  eErr = out4rdBand->RasterIO(
      GF_Write,
      0, 0, width, height,
      band4Data.data(),
      width, height,
      GDT_Int16,
      0, 0
      );


  copiedVer.reset();

  return 0;
}
