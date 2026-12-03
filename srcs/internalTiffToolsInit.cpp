#include "internalTiffToolsInit.hpp"
#include <cpl_conv.h>
#include <filesystem> 
#include <cstdio>

namespace tiffTools{ 

  namespace detail{
    void setCPLSetConfigOptions(){ 
      auto cfg = detail::activeConfig();
      CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", cfg.cookiefile.data()); 
      CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", cfg.cookiejar.data()); 
      CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");
      CPLSetConfigOption("GDAL_HTTP_UNSUB_REDIRECTION", "YES");
      CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
      CPLSetConfigOption("GDAL_DISABLE_READDIR_ON_OPEN","EMPTY_DIR");
      CPLSetConfigOption("CPL_VSIL_CURL_ALLOWED_EXTENSIONS", "tif");

      CPLSetConfigOption("GDAL_HTTP_MERGE_CONSECUTIVE_RANGES", "YES");
   
      if (const char* envToken = std::getenv("EARTHDATA_TOKEN"); envToken != nullptr && envToken[0] != '\0') {
        std::string authHeader = std::string("Authorization: Bearer ") + envToken;
        gdalConfigState().store(true, std::memory_order_release);
        CPLSetConfigOption("GDAL_HTTP_HEADERS", authHeader.c_str());
      } 
      
      else if (!cfg.keyFile.empty() && cfg.keyFile.find('\0') == std::string::npos) {
        std::error_code ec;
        std::filesystem::path p(cfg.keyFile);
        bool validFile = std::filesystem::exists(p, ec);
        if (!ec && validFile){

          gdalConfigState().store(true, std::memory_order_release);
          CPLSetConfigOption("GDAL_HTTP_HEADER_FILE", cfg.keyFile.data());
        }
      }
      // std::string token = "";
      // CPLSetConfigOption("GDAL_HTTP_HEADERS", token.c_str());
      // const char* headers = CPLGetConfigOption("GDAL_HTTP_HEADERS", nullptr);
      // const char* headers = CPLGetConfigOption("GDAL_HTTP_HEADER_FILE", nullptr);

      // if (headers != nullptr ) {
      //   std::print("headers: {}", headers);
      // }
      // if (headers != nullptr && strstr(headers, "X-API-Key") != nullptr) {
      // }
      
    }
  }

}
