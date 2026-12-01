#pragma once
#include <cstdint>
#include <utility>

 

namespace tiffTools::mask{

  enum class bits : uint8_t{
    Cirrus         = 1u << 0, Ci    = Cirrus,         // 0 
    Cloud          = 1u << 1, Cl    = Cloud,          // 1
    AdjCloudShadow = 1u << 2, AdjCS = AdjCloudShadow, // 2
    CloudShadow    = 1u << 3, ClS   = CloudShadow,    // 3
    SnowIce        = 1u << 4, SnI   = SnowIce,        // 4
    Water          = 1u << 5, W     = Water,          // 5
    AOTLevel       = 3u << 6, AOT   = AOTLevel        // 6-7
  };
  constexpr bits operator|(bits a, bits b) noexcept {
    return static_cast<bits>(std::to_underlying(a) |std::to_underlying(b));
  }
  constexpr bits operator&(bits a, bits b) noexcept {
    return static_cast<bits>(std::to_underlying(a) & std::to_underlying(b));
  }
  constexpr bits operator~(bits a) noexcept {
    return static_cast<bits>(~std::to_underlying(a));
  }
  constexpr uint8_t getAOTLevel(uint8_t mask) noexcept {
    return (mask & static_cast<uint8_t>(bits::AOTLevel)) >> 6;
  }

  inline bool isMasked(uint8_t fmask){
    return (fmask & std::to_underlying(bits::Cloud | bits::AdjCloudShadow | bits::CloudShadow | bits::Cirrus)); 
  }

}//namespace
