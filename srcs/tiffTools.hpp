#pragma once 
#include "internalTiffToolsInit.hpp"
#include "VecPair.hpp"
#include "tiffBandUtils.hpp"
#include "tiffBandGroup.hpp" 
#include "VecPairUtils.hpp"
#include "tiffFileUtils.hpp"

#include <print>

namespace tiffTools {
  inline void init(const tiffToolConfigs& opts = tiffToolConfigs()) { 
    detail::activeConfig()=opts;
    detail::ensureGDALInitialized();
    detail::setCPLSetConfigOptions();
    std::print(" config: {} and {}", detail::activeConfig().tiffCache, detail::activeConfig().tiffOutCache);
  }
}
