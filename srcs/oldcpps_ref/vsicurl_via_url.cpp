//clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal vsicurl_via_url.cpp -o vsdiurl -lgdal -lSDL2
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
#include <cstdlib>
namespace fs = std::filesystem;


#define DEBUG 

// #define LOGGING

int main (int argc, char *argv[]) {
  if(argc<2){
    fputs("needs argument",stderr);
    return -1;
  }

  std::print("\t!@!@!@ ARGV: {}\n", argv[1]);
  GDALAllRegister();
  CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "netscape_cookies.txt"); 
  CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "nasa_cookies.txt"); 
  CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");
  CPLSetConfigOption("GDAL_HTTP_UNSUB_REDIRECTION", "YES");
  CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
  std::string token = "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhcnRoZGF0YS5uYXNhLmdvdiIsImlkZW50aXR5X3Byb3ZpZGVyIjoiZWRsX29wcyIsImFjciI6ImVkbCIsImFzc3VyYW5jZV9sZXZlbCI6M30.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q";
  CPLSetConfigOption("GDAL_HTTP_HEADERS", token.c_str());
  CPLSetConfigOption("GDAL_HTTP_HEADER_FILE", "./.apikey.txt");
  bool isRemote=false;
  std::string pszRemoteURL_BASE(argv[1]);
  fs::path cacheDir = "./new_cache";
  fs::create_directories(cacheDir);                              
  // B08 NIR broad: NDWI 
  // B8A NIR narrow: NDWI
  // B11 SWIR 1: NDWI 
  //
  std::vector<std::string> bandSuffixes = {"B04", "B03", "B02", "B08", "B8A", "B11", "Fmask"};
  for (size_t b = 0; b < bandSuffixes.size(); ++b) {
    std::string suffix = bandSuffixes[b];
    std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
    size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
    std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
    std::string cacheFileName = baseName + suffix + ".tif";
    
    fs::path localFile = cacheDir / cacheFileName;

    std::string activeFilename;
    bool isRemote = false;

    if (fs::exists(localFile)) {

#if defined(LOGGING)
      std::print("Using cached band {}: {}\n", suffix, localFile.string());
#endif 
      activeFilename = localFile.string();
    } else {

// #if defined(LOGGING)
      std::print("Downloading band {} via vsicurl...\n", suffix);
// #endif
      activeFilename = remoteURL;
      isRemote = true;
    }

    CPLErrorReset();
     
    // std::print("\n!!Debug  VSICURL got : {} \n\n\n", remoteURL);
    GDALDatasetH hDS = GDALOpenEx(activeFilename.c_str(), GDAL_OF_RASTER, NULL, NULL, NULL);
    if (hDS == NULL) {
      std::print(stderr, "GDALOpenEx failed for {}: {}\n", suffix, CPLGetLastErrorMsg()); 
      return 1;
    }
    if (isRemote) {
      GDALDriverH hDriver = GDALGetDriverByName("GTiff");
      if (hDriver != NULL) {
        GDALDatasetH hLocalDS = GDALCreateCopy(hDriver, localFile.string().c_str(), hDS, FALSE, NULL, NULL, NULL);
        if (hLocalDS != NULL) {
          GDALClose(hLocalDS);
#if defined(LOGGING)
          std::print("Cached {} successfully.\n", suffix);
#endif
        }
      }
    }
    GDALClose(hDS);
    VSICurlClearCache();
  }
  }
