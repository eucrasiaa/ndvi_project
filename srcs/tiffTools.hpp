#pragma once 
#include "internalTiffToolsInit.hpp"
#include "VecPair.hpp"
#include "tiffBandUtils.hpp"
#include "tiffBandGroup.hpp" 
#include "VecPairUtils.hpp"
#include "tiffFileUtils.hpp"

#include <print>

#include "wtool/wPrintTool.hpp"

namespace tiffTools {

#if defined(DEBUG) || !defined(NDEBUG)
  inline constexpr bool isDbg = true;
#else
  inline constexpr bool isDbg = false;
#endif


  //PIUIBLIC ENTRANCE 1
  inline void init() { detail::ensureInitialized(std::nullopt); }
  // PUBLIC ENTERANCE 2
  inline void init(tiffToolConfigs opts) {
    detail::ensureInitialized(std::move(opts));
  }

  // inline void init(const tiffToolConfigs& opts = tiffToolConfigs()) { 
  //   // detail::activeMutableConfig()=opts;
  //   // detail::initOnce();
  //   // detail::setCPLSetConfigOptions();
  // inline void init(tiffToolConfigs opts) {
  //   detail::ensureInitialized(std::move(opts));
  // }
  //   std::print(" config: {} and {}\n", detail::configValue().tiffCache, detail::configValue().tiffOutCache);
  // }
}
