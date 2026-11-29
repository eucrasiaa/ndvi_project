#pragma once 
#include <concepts>
#include <string>
#include <chrono>
#include <filesystem>
#include <utility>
#include <iterator>
#include <ranges>

#define HLS_BAND(b_short, b_long, b_name) \
  b_short, b_long = b_short, b_name = b_short
enum class HLS : std::size_t {
  HLS_BAND(B01, Band_01, Coastal_Aerosol),
  HLS_BAND(B02, Band_02, Blue),
  HLS_BAND(B03, Band_03, Green),
  HLS_BAND(B04, Band_04, Red),
  HLS_BAND(B05, Band_05, Red_Edge_1),
  HLS_BAND(B06, Band_06, Red_Edge_2),
  HLS_BAND(B07, Band_07, Red_Edge_3),
  HLS_BAND(B08, Band_08, NIR_Broad),
  HLS_BAND(B8A, Band_8A, NIR_Narrow),
  HLS_BAND(B09, Band_09, Water_Vapor),
  HLS_BAND(B10, Band_10, Cirrus),
  HLS_BAND(B11, Band_11, SWIR_1),
  HLS_BAND(B12, Band_12, SWIR_2),
  HLS_BAND(Fmask, Band_Fmask, QA_Mask),
  COUNT
};
#undef HLS_BAND



// namespace internalidxlogic{
//   template <typename T>
//     concept arrIdx = std::unsigned_integral<T>;
// }





class tiffBandGroup {
  public:
    static constexpr std::size_t bandCount = std::to_underlying(HLS::COUNT);
    // date logic
    std::string dateRaw;
    std::string tile;
    std::chrono::year_month_day date{};

    tiffBandGroup() = default;
    // jesus ok so. really cool! not actually what i need ig lol
    //
    // template <typename Self>
      //this Self&& self   -> deducing self! basically. converts the invis this into a real this we can do ops on(?)
      // basically. i can write 4 overloads to the [] operator &, const&, &&, and const&& in one go!
      // nodiscard because it returns possibly the ref so. dont drop it, no except b/c it wont throw
      //  group[HLS::Red] = "path/to/B04.tif";
      // [[nodiscard]] constexpr auto&& operator[](this Self&& self, HLS band) noexcept{
        // forward used as part of the library auto&& where we dont know if its an l or r value incoming
        //paths_ is an array, std:: underlying where HLS is an underlying size_t initialized to the COUNT in the enum, so they match size
        // return std::forward_like<Self>(self).paths_[std::to_underlying(band)];
      // }
      [[nodiscard]] constexpr std::filesystem::path& operator[](HLS band) noexcept {
        return paths_[std::to_underlying(band)];
      }

      [[nodiscard]] constexpr const std::filesystem::path& operator[](HLS band) const noexcept {
        return paths_[std::to_underlying(band)];
      }


      [[nodiscard]] constexpr std::filesystem::path& at(HLS band) {
        return paths_.at(std::to_underlying(band));
      }

      [[nodiscard]] constexpr const std::filesystem::path& at(HLS band) const {
        return paths_.at(std::to_underlying(band));
      }

      [[nodiscard]] constexpr std::filesystem::path& at(std::size_t idx) {
        return paths_.at(idx);
      }

      [[nodiscard]] constexpr const std::filesystem::path& at(std::size_t idx) const {
        return paths_.at(idx);
      }
    // just let std::array do the bounds check logic and exept! 
    // template <typename Self>
    //   [[nodiscard]] constexpr auto&& at(this Self&& self, HLS band) {
    //     return std::forward<Self>(self).paths_.at(std::to_underlying(band));
    //   }
    // template <typename Self>
    //   [[nodiscard]] constexpr auto&& at(this Self&& self,std::size_t idx) {
    //     return std::forward<Self>(self).paths_.at(idx);
    //   }

    //    [[nodiscard]] const auto& name()        const noexcept { return (*this)[Enum]; }
#define SHORTHAND(name, Enum) \
    [[nodiscard]] const auto& name()        const noexcept { return (*this)[Enum]; }
    SHORTHAND(red, HLS::Red)
      SHORTHAND(green,HLS::Green)
      SHORTHAND(blue,HLS::Blue)
      SHORTHAND(nir_broad,HLS::NIR_Broad)
      SHORTHAND(nir_narrow,HLS::NIR_Narrow)
      SHORTHAND(swir1,HLS::SWIR_1)
      SHORTHAND(fmask,HLS::Fmask)
#undef SHORTHAND


      [[nodiscard]] bool hasBand(HLS band) const noexcept {
        return !(*this)[band].empty();
      }
    template <typename... Bands>
      [[nodiscard]] bool hasBands(Bands... bands) const noexcept {
        return (hasBand(bands) && ...);
      }

    // struct SlotProxy {
    //   tiffBandGroup& parent;
    //   std::size_t idx;
    //
    //   tiffBandGroup& operator<<(std::string_view val) && {
    //     parent.paths_.at(idx) = val;
    //     return parent; // group(0) << "a" (1) << "b"
    //   }
    // };
    
    // gimic builder:
    // obj(idx) << "path"
    // 
    // chainable, auto incs:
    //  obj(idx)<< "pathidx" << "pathidx+1" 
    //  obj(idx)<< "pathidx" << int idx2 << "pathidx2"
    //  can also skip ()
    //  obj<<#idx ...
    struct SlotProxy {
      tiffBandGroup& parent;
      std::size_t idx;

      // both of these critically use the && cause slotproxy should NOT exist outside of an rvalue temp thing
      // consider letting it silent fail?
      template <std::convertible_to<std::string_view> pathType>
      // seq
      SlotProxy operator<<(pathType val) && {
        parent.paths_.at(idx) = val; // let array handle the bounds lol
        return SlotProxy{parent, idx + 1};
      }

      //idx jump
      template <typename IndexType>
        requires std::unsigned_integral<IndexType> || std::is_enum_v<IndexType>
        SlotProxy operator<<(IndexType newIdx) && {
          return SlotProxy{parent, static_cast<std::size_t>(newIdx)};
        }
      // ig we can allow?
      template <typename IndexType>
        requires std::signed_integral<IndexType>
        SlotProxy operator<<(IndexType newIdx) && {
          return SlotProxy{parent, static_cast<std::size_t>(newIdx)};
        }
    };

    // these have the refquualifier of & to ban rvalue calls. 
    // i just dont wanna deal with hthis anymore i wanted a fun loader ugh
    template <std::unsigned_integral arrIdx>
      SlotProxy operator()(arrIdx idx) & {
        return SlotProxy{*this, static_cast<std::size_t>(idx)};
      }
    SlotProxy operator()(HLS band) & {
      return SlotProxy{*this, static_cast<std::size_t>(std::to_underlying(band))};
    }


    template <std::convertible_to<std::string_view> pathType>
      SlotProxy operator<<(pathType path) & {
        return SlotProxy{*this, 0u}<<path;
      }
    template <typename IndexType>
      requires std::is_integral_v<IndexType> || std::is_enum_v<IndexType>
      SlotProxy operator<<(IndexType idx) & {
        return SlotProxy{*this, static_cast<std::size_t>(idx)};
      }

    // //lval overload
    // template <std::unsigned_integral arrIdx>
    // tiffBandGroup& operator()(arrIdx idx) & {
    //   _INT_BUILDER_IDX = idx;
    //   return *this;
    // }
    // //rval overload
    // template <std::unsigned_integral arrIdx>  
    // tiffBandGroup operator()(arrIdx idx) && {
    //   _INT_BUILDER_IDX = idx;
    //   return std::move(*this);
    // }


    // Rvalue chaining on a temporary
    // auto res1 = Accumulator{}(10)(20)(30);
    // std::cout << "Temp Total: " << res1.total << ", Count: " << res1.count << '\n'; // 60, 3
    //
    // // Lvalue mutation and chaining
    // Accumulator acc;
    // acc(5)(15);
    // std::cout << "Lvalue Total: " << acc.total << ", Count: " << acc.count << '\n'; // 20, 2

    // tiffBandGroup operator<<(const std::unsigned_integral auto& rhs) const{
    //
    // }
    // template <std::unsigned_integral arrIdx> 
    // tiffBandGroup operator,(const arrIdx& rhs) const {
    //
    // }
    // '<,'>s/\v^(\s+)&\s.+\& ([^(]+).+\[(.*)\].*$/\1SHORTHAND(\2,\3)
    //'<,'>s/.\+& \([^(]*\)().\+\[\(.*\)\].*$/SHORTHAND(\1,\2)
    auto begin(this auto&& self) { return self.paths_.begin(); }
    auto end(this auto&& self)   { return self.paths_.end(); }
    auto cbegin() const { return paths_.cbegin(); }
    auto cend()   const { return paths_.cend(); }
    // oops was rval possibly before
    auto reversed(this auto& self) {
      return self.paths_ | std::views::reverse;
    }



  private:
    std::array<std::filesystem::path, bandCount> paths_{};
    // size_t _INT_BUILDER_IDX = 0;
    /*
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
    // tiffBandGroup(const tiffBandGroup &) = default;
    // tiffBandGroup(tiffBandGroup &&) = default;
    // tiffBandGroup &operator=(const tiffBandGroup &) = default;
    // tiffBandGroup &operator=(tiffBandGroup &&) = default;
    // // std::filesystem::path& red, green, blue;
    // tiffBandGroup() = default;
    tiffBandGroup(std::string dateFromFile): dateRaw(dateFromFile) {
    std::stringstream ss;
    ss << dateFromFile; 
    std::chrono::sys_days date;
    ss >> std::chrono::parse("%Y%j", date);
    if (ss.fail()) {
    fputs("Failed to parse the date string.\n",stderr);
    }
    this->date = std::chrono::year_month_day{date};
    // std::chrono::year_month_day ymd{date};
    // this->date=ymd;
    } 
    //TODO tile not got!!
    */
};
template<>
struct std::formatter<tiffBandGroup> {

  constexpr auto parse(std::format_parse_context& ctx) {
    auto it = ctx.begin();
    // if (it == ctx.end())
    //   return it;
    // if (*it == '0'){ 
    //   parseFormat = howToPrint::ONLY_FIRST;
    //   ++it;
    // }
    // else if (*it == '1'){
    //   parseFormat = howToPrint::ONLY_SECOND;
    //   ++it;
    // }
    // if (it != ctx.end() && *it != '}')
    //   throw std::format_error("Invalid format args for VecPair.");
    return it;
  }
  auto format(const tiffBandGroup& obj, std::format_context& ctx) const {
    return std::format_to( ctx.out(), 
        "Date: {} ({}), Tile: {}, B02: {}, B03: {}, B04: {}, B08: {}, B8A: {}, B11: {}, Fmask: {}", 
        obj.date,
        obj.dateRaw, 
        obj.tile, 
        obj[HLS::B02].string(),
        obj[HLS::B03].string(),
        obj[HLS::B04].string(),
        obj[HLS::B08].string(),
        obj[HLS::B8A].string(),
        obj[HLS::B11].string(),
        obj[HLS::Fmask].string()
        );
  }
};
template <>
struct std::formatter<std::unique_ptr<tiffBandGroup>> : std::formatter<tiffBandGroup> {
  auto format(const std::unique_ptr<tiffBandGroup>& ptr, auto& ctx) const {
    if (!ptr) {
      return std::format_to(ctx.out(), "nullptr");
    }
    return std::formatter<tiffBandGroup>::format(*ptr, ctx);
  }
};





// std::map<std::string, SDataGroup> buildDirData(std::filesystem::path cacheDirALT){
//   std::map<std::string, SDataGroup> toRetMap;
//   // std::print("path: {}", cacheDir.string());
//   // return toRetMap;
//   auto dirView = std::views::all(std::filesystem::recursive_directory_iterator(cacheDirALT));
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
//
//         toRetMap[splitted->date].tile = splitted->tile;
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
//       else if (filename.find("Fmask") != std::string::npos) {
//         toRetMap[splitted->date].FmaskPath = workingPath;
//       }
//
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

