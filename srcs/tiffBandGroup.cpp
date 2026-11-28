#include "tiffBandGroup.hpp"
#include <ranges>


// [[nodiscard]] constexpr auto&& tiffBandGroup::operator[](this Self&& self, HLS band) noexcept {
//   // forward used as part of the library auto&& where we dont know if its an l or r value incoming
//   // paths_ is an array, std:: underlying where HLS is an underlying size_t initialized to the COUNT in the enum, so they match size
//   return std::forward<Self>(self).paths_[std::to_underlying(band)];
// }

[[nodiscard]] bool tiffBandGroup::hasBand(HLS band) const noexcept {
  return !(*this)[band].empty();
}
template <typename... Bands>
[[nodiscard]] bool tiffBandGroup::hasBands(Bands... bands) const noexcept {
  return (has_band(bands) && ...);
}



std::vector<tiffBandGroup> buildDirData(std::filesystem::path cacheDirALT){
  
}


namespace wFileUtils{
std::optional<fileInfo> int_splitTitle(std::string_view title){
#if defined(DEBUG) 
    std::print("splitting - {}: \n",title);
#endif
    //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
    std::string filename = std::filesystem::path(title).filename().string(); 
    auto tokens = filename | std::views::split('.') | std::ranges::to<std::vector<std::string>>();
    if (tokens.size() != 8 || tokens[0] != "HLS") {
      return std::nullopt;
    }
    try{
#if defined(DEBUG)
      for (auto [idx, tok] : std::views::enumerate(tokens)) {
        std::print("{}: {}\n", idx, tok);
      } 
#endif
      return fileInfo {
        .date = tokens[3],
        .tile = tokens[2],
        .band = tokens[6],
      };
    } catch (const std::exception& e) {
#if defined(DEBUG) 
      std::print(stderr, "error in title parsing, of {}", e.what());
#endif
      return {};
    }
    // for (auto const token : tokens) {
    //   auto s1 = std::ranges::to<std::string>(token);
    //   std::print("{} - ", s1);
    // }
  }
}
