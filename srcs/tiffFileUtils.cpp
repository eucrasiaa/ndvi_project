#include "tiffFileUtils.hpp"
#include <cstddef>
#include <ranges>
#include <map>
#include <print>
// [[nodiscard]] constexpr auto&& tiffBandGroup::operator[](this Self&& self, HLS band) noexcept {
//   // forward used as part of the library auto&& where we dont know if its an l or r value incoming
//   // paths_ is an array, std:: underlying where HLS is an underlying size_t initialized to the COUNT in the enum, so they match size
//   return std::forward<Self>(self).paths_[std::to_underlying(band)];
// }





      // const std::filesystem::path& cacheDirALT= tiffTools::detail::activeMutableConfig().tiffCache);
namespace tiffTools::fileUtils{
  std::vector<tiffBandGroup> buildDirData(std::optional<std::filesystem::path> cacheDir){
    const auto& cfg = detail::configValue(); // Guarantees GDAL & config are initialized first?
    std::filesystem::path targetDir = cacheDir.value_or(cfg.tiffCache);
    
    std::map<std::string, tiffBandGroup> groupMap;
    try {
      for (const auto& entry : std::filesystem::recursive_directory_iterator(targetDir)) {
        if (!entry.is_regular_file() || entry.is_symlink()) continue;

        const auto& ext = entry.path().extension();
        if (ext != ".tif" && ext != ".tiff") continue;

        auto splitted = int_splitTitle(entry.path().filename().string());
        if (!splitted) continue;

        auto band = parseHLSBand(splitted->band);
        if (!band) continue;

        // is new? insert
        auto [it, inserted] = groupMap.try_emplace(splitted->date);
        if (inserted) {
          it->second.dateRaw = splitted->date;
          it->second.tile = std::move(splitted->tile);
          // Parse YYYYDDD (2026111T155711" -> first 7 chars)
          std::istringstream ss{it->second.dateRaw.substr(0, 7)};
          std::chrono::sys_days parsedDays;
          if (ss >> std::chrono::parse("%Y%j", parsedDays)) {
            it->second.date = std::chrono::year_month_day{parsedDays};
          }
        }
        it->second[*band] = entry.path();
      }
    } catch (const std::filesystem::filesystem_error& e) {
      std::print(stderr, "Major Filesystem walk error! {}", e.what());
    }
    if (groupMap.empty()) {
      std::print(stderr, "No TIFFs found.");
      return {};
    }
    // move to vec lvalue rvalue
    std::vector<tiffBandGroup> datasets;
    datasets.reserve(groupMap.size());
    for (auto& [date, group] : groupMap) {
      datasets.push_back(std::move(group));
    }

    return datasets;
  }


  std::optional<fileInfo> int_splitTitleADV(std::string_view title){

#if defined(DEBUG_EXTENDED) 
    std::print("splitting  for band- {}: \n",title);
#endif
    const auto pos = title.rfind("HLS.");
    if (pos == std::string_view::npos) {
      return std::nullopt;
    }
    std::string_view filename = title.substr(pos);
    auto tokens = filename | std::views::split('.') | std::ranges::to<std::vector<std::string>>();
    // HLS, [1]: S30, [2]: T18STJ, [3]: 2026111T155711, [4]: v2, [5]: 0, [6]: B##, [7] tif
    if (tokens.size() != 8 || tokens[0] != "HLS") {
      return std::nullopt;
    }
    try{
      return fileInfo {
        .date = tokens[3],
          .tile = tokens[2],
          .band = tokens[6],
          .bandEnum = parseHLSBand(tokens[2])
      };  
    } catch (const std::exception& e) {
      std::print(stderr, "error in title parsing, of {}", e.what());
      return std::nullopt;
    }

  }

  std::optional<fileInfo> int_splitTitle(std::string_view title){
#if defined(DEBUG_EXTENDED) 
    std::print("splitting - {}: \n",title);
#endif
    //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
    std::string filename = std::filesystem::path(title).filename().string(); 
    auto tokens = filename | std::views::split('.') | std::ranges::to<std::vector<std::string>>();
    if (tokens.size() != 8 || tokens[0] != "HLS") {
      return std::nullopt;
    }
    try{
#if defined(DEBUG_EXTENDED)
      for (auto [idx, tok] : std::views::enumerate(tokens)) {
        std::print("{}: {}\n", idx, tok);
      } 
#endif
      return fileInfo {
        .date = tokens[3],
          .tile = tokens[2],
          .band = tokens[6],
          .bandEnum = parseHLSBand(tokens[2])
      };  
    } catch (const std::exception& e) {
#if defined(DEBUG_EXTENDED) 
      std::print(stderr, "error in title parsing, of {}", e.what());
#endif
      return std::nullopt;
    }
    // for (auto const token : tokens) {
    //   auto s1 = std::ranges::to<std::string>(token);
    //   std::print("{} - ", s1);
    // }
  }
}
