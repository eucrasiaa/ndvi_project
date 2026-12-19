#pragma once 
#include <filesystem>
#include <gdal_priv.h>
#include <mutex>
#include <print>
#include <atomic>

//   constexpr std::string_view DEFAULT_CACHE = "./new_cache";
//   constexpr std::string_view DEFAULT_OUT_CACHE = "./out_cache";
//   constexpr std::string_view DEFAULT_KEY_FILE = "./.apikey.txt";
//   constexpr std::string_view DEFAULT_COOKIE_FILE = "netscape_cookies.txt";
//   constexpr std::string_view DEFAULT_COOKIE_JAR = "nasa_cookies.txt";
namespace tiffTools {
  struct tiffToolConfigs {
    std::string tiffCache = "./new_cache";
    std::string tiffOutCache = "./out_cache";
    std::string keyFile = "./.apikey.txt";
    std::string cookiefile = "netscape_cookies.txt";
    std::string cookiejar = "nasa_cookies.txt";
  };
  namespace detail {

    inline std::atomic<bool> &gdalConfigState() {
      static std::atomic<bool> configSet{false};
      return configSet;
    }
    inline bool isGDALConfigSet() {
      return gdalConfigState().load(std::memory_order_acquire);
    }

    // accessors
    inline std::mutex &configMutex() {
      static std::mutex m;
      return m;
    }

    inline std::shared_ptr<const tiffToolConfigs> &configSlot() {
      static std::shared_ptr<const tiffToolConfigs> ptr;
      return ptr;
    }

    void applyConfigToGDAL(const tiffToolConfigs &cfg);

    // only thing that should ever hit "GDALAlLRegister"
    inline void
    ensureInitialized(std::optional<tiffToolConfigs> opts = std::nullopt) {
      static std::once_flag once;
      auto capturedOpts = opts;
      std::call_once(once, [capturedOpts = std::move(capturedOpts)]() mutable {
        tiffToolConfigs snapshot;
        {
          std::lock_guard lock(configMutex());
          if(!configSlot()) {
            tiffToolConfigs cfg = capturedOpts.has_value()
                                      ? std::move(*capturedOpts)
                                      : tiffToolConfigs{};
            configSlot() =
                std::make_shared<const tiffToolConfigs>(std::move(cfg));
          }
          snapshot = *configSlot();
        }

        GDALAllRegister();
        applyConfigToGDAL(snapshot);
      });
    }
    // value copy for reading
    inline tiffToolConfigs configValue() {
      ensureInitialized();
      std::lock_guard lock(configMutex());
      return *configSlot();
    }
  } // namespace detail

  // only run as a config setup not a modifyable in loop plz
  inline void updateConfig(tiffToolConfigs newOpts) {
    detail::ensureInitialized(newOpts);
    tiffToolConfigs snapshot;
    {
      std::lock_guard lock(detail::configMutex());
      auto ptr = std::make_shared<const tiffToolConfigs>(std::move(newOpts));
      detail::configSlot() = ptr;
      snapshot = *ptr;
    }

    detail::applyConfigToGDAL(snapshot);
  }
} // namespace tiffTools
  // namespace detail{

// class RuntimeState {
//   // ONLY ALLOWED TO TOUCH THE CONFIG INIT  cause thread stuff lol
//   friend void init(const tiffToolConfigs&);
//   friend const tiffToolConfigs& config();
//
//   static tiffToolConfigs& rawConfig() {
//     static tiffToolConfigs cfg;
//     return cfg;
//   }
//
//   static void initializeOnce(const tiffToolConfigs& opts) {
//     static std::once_flag flag;
//     std::fputs("initOnce triggered\n", stderr);
//     std::call_once(flag, [&opts]() {
//       rawConfig() = opts;
//       GDALAllRegister();
//       detail::setCPLSetConfigOptions();
//     });
//   }
// };

// namespace detail {
//
//   inline tiffToolConfigs& activeMutableConfig() {
//     static tiffToolConfigs cfg;
//     return cfg;
//   }

// inline void initOnce() {
//   static std::once_flag initFlag;
//   std::call_once(initFlag, []() {
//       printf("init triggered \n");
//       GDALAllRegister();
//       // gdalInitState().store(true, std::memory_order_release);
//       // CPLSetConfigOption("GDAL_CACHEMAX", "512");
//       });
// }

// inline std::atomic<bool>& gdalInitState() {
//   static std::atomic<bool> initialized{false};
//   return initialized;
// }
// inline bool isGDALInitialized() {
//   return gdalInitState().load(std::memory_order_acquire);
// }
//
// inline bool ensureGDALInitialized_test() {
//   static std::once_flag initFlag;
//   bool didInit = false;
//   std::call_once(initFlag, [&didInit]() {
//       didInit = true; // only done once lol
//       GDALAllRegister();
//       });
//   return didInit;
// }
//
//
// inline void intGDAlInit(){
//   if(!isGDALInitialized()){init();}
// }

// inline void init(const tiffToolConfigs &opts = tiffToolConfigs{}) {
//   detail::initOnce(opts);
// }
//
// inline const tiffToolConfigs &config() {
//   detail::initOnce(tiffToolConfigs{});
//   return detail::mutableConfig();
// }
//
// } // namespace tiffTools
