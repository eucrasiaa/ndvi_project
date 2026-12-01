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

  inline void init(const tiffToolConfigs& opts = tiffToolConfigs()) { 
    detail::activeConfig()=opts;
    detail::ensureGDALInitialized();
    detail::setCPLSetConfigOptions();
    std::print(" config: {} and {}\n", detail::activeConfig().tiffCache, detail::activeConfig().tiffOutCache);
  }
}
