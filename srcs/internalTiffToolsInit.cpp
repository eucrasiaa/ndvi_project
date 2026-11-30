#include "internalTiffToolsInit.hpp"
#include <cpl_conv.h>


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
      const char* token_env = std::getenv("EARTHDATA_TOKEN");
      if (token_env != nullptr) {
        std::string token(token_env);
      }
      // std::string_view sv = filePath;
      if (const char* envToken = std::getenv("EARTHDATA_TOKEN"); envToken != nullptr && envToken[0] != '\0') {
        std::string authHeader = std::string("Authorization: Bearer ") + envToken;
        std::print("passed token verity lol {}", authHeader);
        // CPLSetConfigOption("GDAL_HTTP_HEADERS", authHeader.c_str());
      }
      std::string token = "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhcnRoZGF0YS5uYXNhLmdvdiIsImlkZW50aXR5X3Byb3ZpZGVyIjoiZWRsX29wcyIsImFjciI6ImVkbCIsImFzc3VyYW5jZV9sZXZlbCI6M30.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q";
      CPLSetConfigOption("GDAL_HTTP_HEADERS", token.c_str());
    }
  }

}
