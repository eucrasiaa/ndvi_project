#pragma once 
#include "internalTiffToolsInit.hpp"
#include "VecPair.hpp"
#include "tiffBandUtils.hpp"
#include "tiffBandGroup.hpp" 
#include "VecPairUtils.hpp"
#include "tiffFileUtils.hpp"

#include <print>

namespace tiffTools {
  inline void init() {
    detail::ensureGDALInitialized();
  }


  inline void init(const configOptions& opts = {}) { 
    detail::activeConfig()=opts;
    detail::ensureGDALInitialized();
    std::print(" config: {} and {}", detail::activeConfig().cacheDirectory.string(), detail::activeConfig().writeOutDirectory.string());
  }
}
