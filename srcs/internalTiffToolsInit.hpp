#pragma once 
#include <filesystem>
#include <gdal_priv.h>
#include <mutex>
#include <print>
#include <atomic>

namespace tiffTools{

  namespace detail{
    constexpr std::string_view DEFAULT_CACHE = "./new_cache";
    constexpr std::string_view DEFAULT_OUT_CACHE = "./out_cache";

    constexpr std::string_view DEFAULT_KEY_FILE = "./.apikey.txt";

    constexpr std::string_view DEFAULT_COOKIE_FILE = "netscape_cookies.txt";
    constexpr std::string_view DEFAULT_COOKIE_JAR = "netscape_cookies.txt";
  }

  struct tiffToolConfigs{
    std::string tiffCache;
    std::string tiffOutCache;
    std::string keyFile;
    std::string cookiefile;
    std::string cookiejar;
    tiffToolConfigs(){
      tiffCache    =detail::DEFAULT_CACHE;
      tiffOutCache =detail::DEFAULT_OUT_CACHE;
      keyFile = detail::DEFAULT_KEY_FILE;
      cookiefile   =detail::DEFAULT_COOKIE_FILE;
      cookiejar    =detail::DEFAULT_COOKIE_JAR;
    }
  };

  // struct configOptions {
  //   std::filesystem::path cacheDirectory = detail::DEFAULT_CACHE;
  //   std::filesystem::path writeOutDirectory = detail::DEFAULT_OUT_CACHE;
  // };
  namespace detail {

    void setCPLSetConfigOptions();

    inline std::atomic<bool>& gdalInitState() {
      static std::atomic<bool> initialized{false};
      return initialized;
    }

    inline std::atomic<bool>& gdalConfigState() {
      static std::atomic<bool> configSet{false};
      return configSet;
    }


    inline bool isGDALInitialized() {
      return gdalInitState().load(std::memory_order_acquire);
    }

    inline bool isGDALConfigSet() {
      return gdalConfigState().load(std::memory_order_acquire);
    }

    inline tiffToolConfigs& activeConfig() {
      static tiffToolConfigs cfg;
      return cfg;
    }




    inline void ensureGDALInitialized() {
      static std::once_flag initFlag;
      std::call_once(initFlag, []() {
          printf("init triggered \n");
          GDALAllRegister();
          gdalInitState().store(true, std::memory_order_release);
          // CPLSetConfigOption("GDAL_CACHEMAX", "512");
          });
    }

    inline bool ensureGDALInitialized_test() {
      static std::once_flag initFlag;
      bool didInit = false;
      std::call_once(initFlag, [&didInit]() {
          didInit = true; // only done once lol
          GDALAllRegister();
          });
      return didInit;
    }
  } // namespace detail

} // namespace tiffTools
