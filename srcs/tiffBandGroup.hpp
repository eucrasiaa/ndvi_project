#pragma once 
#include <concepts>
#include <string>
#include <chrono>
#include <filesystem>
#include <utility>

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
 
namespace internalidxlogic{
template <typename T>
concept arrIdx = std::unsigned_integral<T>;
}


class tiffBandGroup {
  public:
    static constexpr std::size_t bandCount = std::to_underlying(HLS::COUNT);
    // date logic
    std::string dateRaw;
    std::string tile;
    std::chrono::year_month_day date{};
    
    tiffBandGroup() = default;
    // jesus ok so.
    //
    template <typename Self>
    //this Self&& self   -> deducing self! basically. converts the invis this into a real this we can do ops on(?)
    // basically. i can write 4 overloads to the [] operator &, const&, &&, and const&& in one go!
    // nodiscard because it returns possibly the ref so. dont drop it, no except b/c it wont throw
    //
    [[nodiscard]] constexpr auto&& operator[](this Self&& self, HLS band) noexcept {
      // forward used as part of the library auto&& where we dont know if its an l or r value incoming
      // paths_ is an array, std:: underlying where HLS is an underlying size_t initialized to the COUNT in the enum, so they match size
      return std::forward<Self>(self).paths_[std::to_underlying(band)];
    }
    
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
      return (has_band(bands) && ...);
    }
    

    // 1. Lvalue overload: mutates in-place and returns lvalue reference
    tiffBandGroup& operator()(arrIdx val) & {
      total += val;
      count++;
      return *this;
    }
    // 2. Rvalue overload: mutates temporary and returns by value (moved)
    tiffBandGroup operator()(arrIdx val) && {
      total += val;
      count++;
      return std::move(*this);
    }


    // Rvalue chaining on a temporary
    // auto res1 = Accumulator{}(10)(20)(30);
    // std::cout << "Temp Total: " << res1.total << ", Count: " << res1.count << '\n'; // 60, 3
    //
    // // Lvalue mutation and chaining
    // Accumulator acc;
    // acc(5)(15);
    // std::cout << "Lvalue Total: " << acc.total << ", Count: " << acc.count << '\n'; // 20, 2
}
    // tiffBandGroup operator<<(const std::unsigned_integral auto& rhs) const{
    //
    // }
    // template <std::unsigned_integral arrIdx> 
    // tiffBandGroup operator,(const arrIdx& rhs) const {
    //
    // }
// '<,'>s/\v^(\s+)&\s.+\& ([^(]+).+\[(.*)\].*$/\1SHORTHAND(\2,\3)
//'<,'>s/.\+& \([^(]*\)().\+\[\(.*\)\].*$/SHORTHAND(\1,\2)

  private:
    std::array<std::filesystem::path, bandCount> paths_{};
    size_t _INT_BUILDER_IDX = 0;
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

