#pragma once
#include <chrono>
#include <iostream>
#include <sstream>
// #include <chrono>
#include <filesystem>
// #include <iostream>
// #include <string_view>
// #include <ranges>
#include <map>


// namespace fs = std::filesystem;
const std::filesystem::path cacheDir = "./new_cache";


struct SDataGroup {
  std::string dateRaw;
  std::string tile;
  std::chrono::year_month_day date;
  std::filesystem::path b02Path; // blue
  std::filesystem::path b03Path; // green
  std::filesystem::path b04Path; // red
  std::filesystem::path b08Path; // NIR broad - NDWI
  std::filesystem::path b8APath; // NIR narrow - NDWI
  std::filesystem::path b11Path; // SWIR 1
  std::filesystem::path FmaskPath; // Fmask

  std::filesystem::path red(){return b04Path;};
  std::filesystem::path green(){return b03Path;};
  std::filesystem::path blue(){return b02Path;};
  std::filesystem::path NIR_broad(){return b08Path;};
  std::filesystem::path NIR_narrow(){return b8APath;};
  std::filesystem::path SWIR(){return b11Path;};
  std::filesystem::path FMASK(){return FmaskPath;};
  SDataGroup(const SDataGroup &) = default;
  SDataGroup(SDataGroup &&) = default;
  SDataGroup &operator=(const SDataGroup &) = default;
  SDataGroup &operator=(SDataGroup &&) = default;
  // std::filesystem::path& red, green, blue;
  SDataGroup() = default;
  SDataGroup(std::string dateFromFile): dateRaw(dateFromFile) {
    std::stringstream ss;
    ss << dateFromFile; 
    std::chrono::sys_days date;
    ss >> std::chrono::parse("%Y%j", date);
    if (ss.fail()) {
      std::cerr << "Failed to parse the date string.\n";
    }
    this->date = std::chrono::year_month_day{date};
    // std::chrono::year_month_day ymd{date};
    // this->date=ymd;
  } 
  //TODO tile not got!!
};
template <>
struct std::formatter<SDataGroup> {
  constexpr auto parse(std::format_parse_context& ctx) {
    return ctx.begin();
  }
  auto format(const SDataGroup& obj, std::format_context& ctx) const {
    return std::format_to(
        ctx.out(), 
        "Date: {} ({}), Tile: {}, B02: {}, B03: {}, B04: {}, B08: {}, B8A: {}, B11: {}, Fmask: {}", 
        obj.date,
        obj.dateRaw, 
        obj.tile, 
        obj.b02Path.string(), 
        obj.b03Path.string(), 
        obj.b04Path.string(),
        obj.b08Path.string(), 
        obj.b8APath.string(), 
        obj.b11Path.string(),
        obj.FmaskPath.string()
        );
  }
};


enum class BANDS: unsigned int{
  B00=0,
  B01, B02, B03, B04, B05, B06, B07, B08, B09, B10, B11, B12, B13, B14, FMASK,
  BLAST,
};

struct fileInfo{
  std::string date;
  std::string tile;
  std::string band;
};

std::optional<fileInfo> splitTitle(std::string_view title); 
// {
//
// #if defined(DEBUG) 
//   std::print("splitting - {}: \n",title);
// #endif
//   //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
//   auto tokens = title | std::views::split('.') | std::ranges::to<std::vector<std::string>>();
//   try{
//     return fileInfo {
//       .date = tokens[3],
//         .tile = tokens[2],
//         .band = tokens[6],
//     };
//   } catch (const std::exception& e) {
//     std::print(stderr, "error in title parsing, of {}", e.what());
//     return {};
//   }
//   // for (auto const token : tokens) {
//   //   auto s1 = std::ranges::to<std::string>(token);
//   //   std::print("{} - ", s1);
//   // }
//
//
// }



std::map<std::string, SDataGroup> buildDirData(std::filesystem::path cacheDirALT = cacheDir);
// std::map<std::string, SDataGroup> buildDirData();
// {
//   std::map<std::string, SDataGroup> toRetMap;
//   // std::print("path: {}", cacheDir.string());
//   // return toRetMap;
//   auto dirView = std::views::all(std::filesystem::recursive_directory_iterator(cacheDir));
//   try {
//     for (const std::filesystem::directory_entry& entry : dirView) {
//       if (!entry.is_regular_file() || (entry.path().extension() != ".tiff" && entry.path().extension() != ".tif") ) {
//         continue;
//       }
//       else if( entry.is_directory()){
//         continue;
//         //   dirView.push_back(entry);
//       }
//       if (entry.is_symlink()) continue;
//       std::filesystem::path workingPath = entry.path();
//       // std::string date_dir; 
//       std::string filename = workingPath.filename().string();
//       auto splitted = splitTitle(filename);
//       if(!splitted) continue;
//       //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
//       if (!toRetMap.contains(splitted->date)) { 
//         // toRetMap[splitted->date] = SDataGroup{ .dateRaw = splitted->date };
//         toRetMap[splitted->date] = SDataGroup(splitted->date);
//       }
//       if (filename.find("B02") != std::string::npos) {
//         toRetMap[splitted->date].b02Path = workingPath;
//       } 
//       else if (filename.find("B03") != std::string::npos) {
//         toRetMap[splitted->date].b03Path = workingPath;
//       }
//       else if (filename.find("B04") != std::string::npos) {
//         toRetMap[splitted->date].b04Path = workingPath;
//       }
//
//       else if (filename.find("B08") != std::string::npos) {
//         toRetMap[splitted->date].b08Path = workingPath;
//       }
//       else if (filename.find("B8A") != std::string::npos) {
//         toRetMap[splitted->date].b8APath = workingPath;
//       }
//       else if (filename.find("B11") != std::string::npos) {
//         toRetMap[splitted->date].b11Path = workingPath;
//       }
//       // if(entry.is_regular_file()) {
//       //   if(entry.path().extension() == ".tiff"){
//       //     tiffs.push_back(entry);
//       //   }
//       // }
//     }
//   } catch (const std::filesystem::filesystem_error& e) {
//     fputs("Major Filesystem walk error! ",stderr);
//     fputs(e.what(),stderr); 
//     fputs("\n",stderr);
//   }
//
//   std::vector<SDataGroup> datasets;
//   for (auto& [date, group] : toRetMap) {
//     datasets.push_back(group);
//   }
//
//   if (datasets.empty()) {
//     fputs("No TIFFs found.\n",stderr);
//     return toRetMap;
//   }
//
//
//   return toRetMap;
// }
