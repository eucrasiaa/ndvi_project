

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
#include <iostream>
#include <filesystem>
namespace fs = std::filesystem;
#include <ranges>
#include <vector>
#include <map>

int main (int argc, char *argv[]) {
  GDALAllRegister();


  CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "netscape_cookies.txt"); 
  CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "nasa_cookies_jar.txt"); 

  CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");
  CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");

  // CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
  // CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "cookies.txt");
  // CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "cookies.txt");
  // CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");

  bool isRemote=false;

  std::string pszRemoteURL = "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T30UXD.2022026T111331.v2.0/HLS.S30.T30UXD.2022026T111331.v2.0.B03.tif";
  std::string_view pszRemoteURL_v(pszRemoteURL);

  auto fNameres = pszRemoteURL_v.rfind("/");

  std::string_view fileName;
  if (fNameres != std::string_view::npos  && fNameres+1 < pszRemoteURL_v.size()) {
    fileName = pszRemoteURL_v.substr(fNameres+1, pszRemoteURL_v.size());
    std::print("{}", fileName); 
  }

  fs::path cacheDir = "./d_cache";
  fs::path localFile = cacheDir / "HLS.S30.T30UXD.2022026T111331.v2.0.B03.tif";

  std::string pszFilename;
  if (fs::exists(localFile)) {
    std::cout <<"\nuse cached " << localFile.string() << std::endl;
    pszFilename = localFile.string();
  } else {
    std::cout << " vsicurl it " << std::endl;
    pszFilename = pszRemoteURL;
    isRemote=true;
  }


  CPLSetConfigOption("GDAL_HTTP_HEADERS", "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhcnRoZGF0YS5uYXNhLmdvdiIsImlkZW50aXR5X3Byb3ZpZGVyIjoiZWRsX29wcyIsImFjciI6ImVkbCIsImFzc3VyYW5jZV9sZXZlbCI6M30.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q");

  GDALDatasetH hDS = GDALOpenEx(pszFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
  fprintf(stderr, "GDALOpenEx failed: %s\n", CPLGetLastErrorMsg());


  if (hDS == NULL) {
    std::cerr << "Failed to open dataset." << std::endl;
    return 1;
  }


  if (isRemote){
    fs::create_directories(cacheDir);
    GDALDriverH hDriver = GDALGetDriverByName("GTiff");
    if (hDriver != NULL) {
      GDALDatasetH hLocalDS = GDALCreateCopy(hDriver, localFile.string().c_str(), hDS, FALSE, NULL, NULL, NULL);
      if (hLocalDS != NULL) {
        GDALClose(hLocalDS);
        std::cout << "written." << std::endl;
      }
    }

  }

  GDALDataset* poDS = (GDALDataset*) hDS;
  GDALRasterBand* poBand = poDS->GetRasterBand(1);

  // Get geotransform to convert map coordinates to pixel/line offsets
  double adfGeoTransform[6];
  if (poDS->GetGeoTransform(adfGeoTransform) != CE_None) {
    std::cerr << "Failed to get GeoTransform" << std::endl;
    GDALClose(hDS);
    return 1;
  }

  // [[-76.665833 39.274657] [-76.665833 39.301893] [-76.628399 39.301893] [-76.628399 39.274657] [-76.665833 39.274657]]
  // Format: MinX, MaxX, MinY, MaxY based on your 4 points
  double minX = 450000.0, maxX = 455000.0;
  double minY = 5100000.0, maxY = 5105000.0;

  // Convert Map Coordinates to Pixel Space
  // Formula for standard north-up images:
  // X_pixel = (X_map - X_origin) / PixelWidth
  // Y_line  = (Y_map - Y_origin) / PixelHeight (typically negative value)
  int nXOff = static_cast<int>((minX - adfGeoTransform[0]) / adfGeoTransform[1]);
  int nYOff = static_cast<int>((maxY - adfGeoTransform[3]) / adfGeoTransform[5]); 
  int nXSize = static_cast<int>((maxX - minX) / adfGeoTransform[1]);
  int nYSize = static_cast<int>((minY - maxY) / adfGeoTransform[5]); // results in positive size

  nXOff = std::max(0, std::min(nXOff, poDS->GetRasterXSize()));
  nYOff = std::max(0, std::min(nYOff, poDS->GetRasterYSize()));
  nXSize = std::min(nXSize, poDS->GetRasterXSize() - nXOff);
  nYSize = std::min(nYSize, poDS->GetRasterYSize() - nYOff);

  std::vector<float> scanlineBuffer(nXSize * nYSize);

CPLErr err = poBand->RasterIO( GF_Read, nXOff, nYOff, nXSize, nYSize, scanlineBuffer.data(), nXSize, nYSize, 
    GDT_Float32, 
    0, 0
);

  if (err == CE_None) {
    std::cout << "Successfully read " << nXSize << "x" << nYSize << " window from NASA Cloud asset!" << std::endl;
  }

  CPLFree(pafScanline);
  GDALClose(hDS);
  return 0;
}
