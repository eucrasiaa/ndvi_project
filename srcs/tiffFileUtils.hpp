#pragma once 
#include "internalTiffToolsInit.hpp"
#include "tiffBandGroup.hpp"
namespace tiffTools::fileUtils{ 
  // const std::filesystem::path cacheDir = "./new_cache";
  struct fileInfo{
    std::string date;
    std::string tile;
    std::string band;
    std::optional<HLS> bandEnum; 
  };
  std::optional<fileInfo> int_splitTitle(std::string_view title);

  std::optional<fileInfo> int_splitTitleADV(std::string_view title);
  constexpr std::optional<HLS> parseHLSBand(std::string_view bandStr) noexcept {
    using enum HLS;
    if (bandStr == "B01")   return B01;
    if (bandStr == "B02")   return B02;
    if (bandStr == "B03")   return B03;
    if (bandStr == "B04")   return B04;
    if (bandStr == "B05")   return B05;
    if (bandStr == "B06")   return B06;
    if (bandStr == "B07")   return B07;
    if (bandStr == "B08")   return B08;
    if (bandStr == "B8A")   return B8A;
    if (bandStr == "B09")   return B09;
    if (bandStr == "B10")   return B10;
    if (bandStr == "B11")   return B11;
    if (bandStr == "B12")   return B12;
    if (bandStr == "Fmask") return Fmask;
    return std::nullopt;
  }

  constexpr std::string_view toString(HLS band) noexcept {
    using enum HLS;
    switch (band) {
      case B01: return "B01";
      case B02: return "B02";
      case B03: return "B03";
      case B04: return "B04";
      case B05: return "B05";
      case B06: return "B06";
      case B07: return "B07";
      case B08: return "B08";
      case B8A: return "B8A";
      case B09: return "B09";
      case B10: return "B10";
      case B11: return "B11";
      case B12: return "B12";
      case Fmask: return "Fmask";
      default: return "ERR!!!!!";
    }
  }
  std::vector<tiffBandGroup> buildDirData(const std::filesystem::path& cacheDirALT= tiffTools::detail::activeConfig().tiffCache);

} // namespace
