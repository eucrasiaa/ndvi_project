#include "CacheRead.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <ranges>
#include <map>

// #define DEBUG
#if defined(DEBUG) 
#include <print>
#endif

std::optional<fileInfo> splitTitle(std::string_view title){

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


std::map<std::string, SDataGroup> buildDirData(std::filesystem::path cacheDirALT){
  std::map<std::string, SDataGroup> toRetMap;
  // std::print("path: {}", cacheDir.string());
  // return toRetMap;
  auto dirView = std::views::all(std::filesystem::recursive_directory_iterator(cacheDirALT));
  try {
    for (const std::filesystem::directory_entry& entry : dirView) {
      if (!entry.is_regular_file() || (entry.path().extension() != ".tiff" && entry.path().extension() != ".tif") ) {
        continue;
      }
      else if( entry.is_directory()){
        continue;
        //   dirView.push_back(entry);
      }
      if (entry.is_symlink()) continue;
      std::filesystem::path workingPath = entry.path();
      // std::string date_dir; 
      std::string filename = workingPath.filename().string();
      auto splitted = splitTitle(filename);
      if(!splitted) continue;
      //HLS.S30.T18STJ.2026111T155711.v2.0.B02.tif
      if (!toRetMap.contains(splitted->date)) { 
        // toRetMap[splitted->date] = SDataGroup{ .dateRaw = splitted->date };
        toRetMap[splitted->date] = SDataGroup(splitted->date);

        toRetMap[splitted->date].tile = splitted->tile;
      }
      if (filename.find("B02") != std::string::npos) {
        toRetMap[splitted->date].b02Path = workingPath;
      } 
      else if (filename.find("B03") != std::string::npos) {
        toRetMap[splitted->date].b03Path = workingPath;
      }
      else if (filename.find("B04") != std::string::npos) {
        toRetMap[splitted->date].b04Path = workingPath;
      }

      else if (filename.find("B08") != std::string::npos) {
        toRetMap[splitted->date].b08Path = workingPath;
      }
      else if (filename.find("B8A") != std::string::npos) {
        toRetMap[splitted->date].b8APath = workingPath;
      }
      else if (filename.find("B11") != std::string::npos) {
        toRetMap[splitted->date].b11Path = workingPath;
      }
      else if (filename.find("Fmask") != std::string::npos) {
        toRetMap[splitted->date].FmaskPath = workingPath;
      }

      // if(entry.is_regular_file()) {
      //   if(entry.path().extension() == ".tiff"){
      //     tiffs.push_back(entry);
      //   }
      // }
    }
  } catch (const std::filesystem::filesystem_error& e) {
    fputs("Major Filesystem walk error! ",stderr);
    fputs(e.what(),stderr); 
    fputs("\n",stderr);
  }

  std::vector<SDataGroup> datasets;
  for (auto& [date, group] : toRetMap) {
    datasets.push_back(group);
  }

  if (datasets.empty()) {
    fputs("No TIFFs found.\n",stderr);
    return toRetMap;
  }


  return toRetMap;
}
