/* 
g++ $(sdl2-config --cflags) -std=c++23 -Iinclude -I/usr/include/gdal -lgdal -o tiffInfo tiffInfo.cpp
*/

#include <cstdint>
#include <gdal.h>
#include <gdal_dataset.h>
#include <gdal_fwd.h>
#include <gdal_priv.h>
#include <print>

#include <SDL2/SDL.h>
#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_video.h>
#include <vector>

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

int main (int argc, char *argv[]) {
  GDALAllRegister();

  const char* b2TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B02.tif";
  const char* b3TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B03.tif";
  const char* b4TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B04.tif";
  const char* b8TiffPath  = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B08.tif";
  const char* b8aTiffPath = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B8A.tif";
  const char* b11TiffPath = "../new_cache/HLS.S30.T18SUJ.2026227T155819.v2.0.B11.tif";
  CPLErrorReset();
  // sGDALDataset b4Dataset(static_cast<GDALDataset*>(GDALOpen(b4TiffPath, GA_ReadOnly)));
  // sGDALDataset b8Dataset(static_cast<GDALDataset*>(GDALOpen(b8TiffPath, GA_ReadOnly)));
  // GDALDataset hDS = GDALOpenEx(activeFile, GDAL_OF_RASTER, NULL, NULL, NULL);
  // GDALDataset* dataset = (GDALDataset*) hDS;
  auto activeFile = b2TiffPath;

  GDALDatasetUniquePtr gdalDataset(GDALDataset::Open(b2TiffPath));
  // auto gdalDataset = open(activeFile);
  gdalDataset->GetRasterXSize();

  int width = GDALGetRasterXSize(gdalDataset.get());
  int height = GDALGetRasterYSize(gdalDataset.get());
  int bands = GDALGetRasterCount(gdalDataset.get());

  std::print("width: {}, height: {}, bands: {}\n", width, height, bands);
  GDALRasterBandH bandH = GDALGetRasterBand(gdalDataset.get(), 1);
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

  GDALDriverH hDriver = GDALGetDriverByName("GTiff");
  CPLStringList creationOptions;
  creationOptions.SetNameValue("COMPRESS", "LZW");

  GDALDatasetH hDstDataset = GDALCreateCopy(
      hDriver,
      "output.tif",
      gdalDataset.get(), // Use GDALDataset::ToHandle(gdalDataset.get()) if bridging from C++
      FALSE,       // bStrict: FALSE allows minor format adjustments
      creationOptions.List(),
      nullptr,     // Optional progress callback
      nullptr      // Optional progress callback user data
      );
  

  // auto gdalDataset2 = open(b3TiffPath);
  auto gdalDataset3 = open(b3TiffPath);
  auto gdalDataset4 = open(b4TiffPath);

  auto closeDataset = [](GDALDatasetH hDS) { if (hDS) GDALClose(hDS); };
  std::unique_ptr<void, decltype(closeDataset)> dstDatasetGuard(hDstDataset, closeDataset);
  // GDALDatasetH* dataset = 
  //   driver->Create(
  //       "output.tif",
  //       width,
  //       height,
  //       bands,
  //       GDT_Float32,
  //       nullptr 
  //   );
  //  double geoTransform[6] = { -180.0, 0.1, 0.0, 90.0, 0.0, -0.1 };
  //   dataset->SetGeoTransform(geoTransform);
  //
  //   OGRSpatialReference srs;
  //   srs.SetWellKnownGeogCS("WGS84");
  //   char* wkt = nullptr;
  //   srs.exportToWkt(&wkt);
  //   dataset->SetProjection(wkt);
  //   CPLFree(wkt);
  //
  //   // 6. Prepare buffer and write pixel data to Band 1
  //   std::vector<float> buffer(width * height, 42.0f);
  //   GDALRasterBand* band = dataset->GetRasterBand(1);
  //   band->SetNoDataValue(-9999.0);
  //
  //   CPLErr err = band->RasterIO(
  //       GF_Write,           // Write mode
  //       0, 0,               // X, Y offset
  //       width, height,      // X, Y size in file
  //       buffer.data(),      // Pointer to memory buffer
  //       width, height,      // Buffer X, Y size
  //       GDT_Float32,        // Buffer data type
  //       0, 0                // Pixel/line spacing (0 = tightly packed)
  //   );

  return 0;
}
