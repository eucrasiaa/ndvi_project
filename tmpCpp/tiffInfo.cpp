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
  
  // double adfGeoTransform[6];
  // bool bHasGeoTransform = (gdalDataset->GetGeoTransform(adfGeoTransform) == CE_None);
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
if (gdalDataset->GetGeoTransform(adfGeoTransform) == CE_None) {
    copiedVer->SetGeoTransform(adfGeoTransform);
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



  // auto gdalDataset2 = open(b3TiffPath);
  // auto closeDataset = [](GDALDatasetH hDS) { if (hDS) GDALClose(hDS); };
  // std::unique_ptr<void, decltype(closeDataset)> dstDatasetGuard(hDstDataset, closeDataset);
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
