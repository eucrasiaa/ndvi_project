#include <iostream>
#include <filesystem>
#include <ranges>
#include <vector>
#include <map>
namespace fs = std::filesystem;


struct SDataGroup {
  std::string date;
  fs::path b04Path;
  fs::path b08Path;
  fs::path colorPath;
};

int maian() {
  fs::path root_path = ".";
  auto dirView = std::views::all(fs::recursive_directory_iterator(root_path));

  // std::vector<fs::directory_entry> tiffs;

  std::map<std::string, SDataGroup> groupedData;
  try {
    for (const fs::directory_entry& entry : dirView) {
      if (!entry.is_regular_file() || entry.path().extension() != ".tiff") {
        continue;
      }
      fs::path workingPath = entry.path();
      std::string date_dir = workingPath.parent_path().filename().string();
      std::string filename = workingPath.filename().string();


      if (!groupedData.contains(date_dir)) { 
        groupedData[date_dir] = SDataGroup{ .date = date_dir };
      }
      if (filename.find("B04") != std::string::npos) {
        groupedData[date_dir].b04Path = workingPath;
      } 
      else if (filename.find("B08") != std::string::npos) {
        groupedData[date_dir].b08Path = workingPath;
      }
      else if (filename.find("True_color") != std::string::npos) {
        groupedData[date_dir].colorPath = workingPath;
      }

      // if(entry.is_regular_file()) {
      //   if(entry.path().extension() == ".tiff"){
      //     tiffs.push_back(entry);
      //   }
      // }
    }
  } catch (const fs::filesystem_error& e) {
    fputs("Major Filesystem walk error! ",stderr);
    fputs(e.what(),stderr); 
    fputs("\n",stderr);
  }
  
   std::vector<SDataGroup> datasets;
    for (auto& [date, group] : groupedData) {
        datasets.push_back(group);
    }

    if (datasets.empty()) {
        fputs("No TIFFs found.\n",stderr);
        return 0;
    }

  for (size_t i = 0; i < datasets.size(); ++i) {
    std::cout << (i + 1) << ") Date: " << datasets[i].date << "\n";
  }

  int choice = 0;
  std::cout << "\nPick a num (1-" << datasets.size() << "): ";
  if (std::cin >> choice && choice >= 1 && choice <= static_cast<int>(datasets.size())) {
    const auto& selected = datasets[choice - 1];
  } else {
    fputs("\nInvalid choice. Exiting application.\n",stderr);
  }
  // std::cout << " currentl loaded Dataset";
  // for (const auto& [date, group] : groupedData) {
  //   std::cout << "Date: " << date << "\n";
  //
  //   if (!group.b04Path.empty()) {
  //     std::cout << "  -> B04P" << group.b04Path.filename().string() << "\n";
  //   }
  //   if (!group.b08Path.empty()) {
  //     std::cout << "  -> B08P" << group.b08Path.filename().string() << "\n";
  //   }
  // }

  // for (const auto& entry : tiffs) {
  //   std::cout << "TIFF files " << entry.path().string() << "\n";
  // }
}
