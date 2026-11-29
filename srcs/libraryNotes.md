

main -> testing stuff 

### VecPair.hpp + VecPairUtils.hpp:
2@5 float arrays basically 
core functions:
- used to describe a geometric box of coordinates (5 points is standard for geotiff boxes, to show closure(?))
- functionality of loading from a string (format output by website)
    - outputs as GeoJSON `[longitude, latitude]`
- used in the tiffCrop logic for describing box
also now supports variable arrays via  
struct DynVecPair { std::vector<double> first; std::vector<double> second; };


### tiffCrop.hpp+tiffCrop.cpp
utilities revolving around coordiate transforms 
core functions:
- input dataset tiff, GeoJSON as vecpair and returns a transformed vecPair matching the box to the projection of dataset
    - only needs `OGRCoordinateTransformation` so:
        - takes file path, dataset (GDALDataset, GDALDatasetUniquePtr, GDALDatasetH (?)), or OGRSpatialReference 
        - all can be mapped down, makes it easy
- vecPair and a dataset/band and crop it down (chosen output format... ew) 

`std::expected<void, std::string_view> transformInPlace( OGRCoordinateTransformation& ct, std::span<double> x, std::span<double> y);`
`[[nodiscard]] std::expected<std::unique_ptr<OGRCoordinateTransformation, CTDeleter>, std::string_view> getCTFromDataset(const GDALDataset& ds);`

#### future thoughts
will likely house band cut + writeback here? or maybe file utils for writeback and transforms here


### tiffBandUtils.hpp
mostly a bitwise util for working with the FMask band (which is a bitpacked uint8_t)
  enum class FMask::bits : uint8_t{
    Cirrus         = 1u << 0, 
    Cloud          = 1u << 1, 
    AdjCloudShadow = 1u << 2, 
    CloudShadow    = 1u << 3, 
    SnowIce        = 1u << 4, 
    Water          = 1u << 5, 
    AOTLevel       = 3u << 6, 
  };


### tiffBandGroup.hpp  + tiffFileUtils
tools for loading cached tiffs into nicer structures to work with!
#### band enums:
#define HLS_BAND(b_short, b_long, b_name) \
  b_short, b_long = b_short, b_name = b_short
enum class HLS : std::size_t {
  B01, Band_01 = B01, Coastal_Aerosol = B01,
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
#### class tiffBandGroup() documentation - love! 
a band group defines a grouping of HLS bands from a given date + tile 
tiffBandGroup:
Members-public:
- bandCount -> const # of band count for array logic (from HLS_BAND::COUNT)
- std::string dateRaw = the unformatted string in the file path name `2026069T155101`
- std::string tile = MGRS Tile ID: `T18SUJ` ->  maybe consider splitting to UTM ZONE [0-1], Lat band [2]  and Inner tile designation [3-4]
    - only for tile stitching logic later on, helps identify when i need to reproject vs safe stitch? 
- std::chrono::year_month_day date = parsed date

Accessors:
operator[](HLS band) : accessor to a std::filesystem::path ! Smart reference, matches request type 
at(HSL band) : additional functional accessor, behaves same as operator[]

Direct readonly getter shorthands also available:
`[[nodiscard]] const auto& name()        const noexcept { return (*this)[Enum]; }`
.red()	=== `paths[HLS::Red]`
.green() === `paths[HLS::Green]`
.blue() === `paths[HLS::Blue]`
.nir_broad() === `paths[HLS::NIR_Broad]`
.nir_narrow() === `paths[HLS::NIR_Narrow]`
.swir1() === `paths[HLS::SWIR_1]`
.fmask() === `paths[HLS::Fmask]`


additional validators:
bool hasBand(HLS)  - checks if a band exists in this group 
 
variadic version available with: 
bool hasBands(HLS...) ! 

Loading methods:
custom stream-style assigment! 
1. select (initial) index via operator()  
`operator(uint/ HLS)`
2. load via operator<< 


// struct SlotProxy {
    //   tiffBandGroup& parent;
    //   std::size_t idx;
    //
    //   tiffBandGroup& operator<<(std::string_view val) && {
    //     parent.paths_.at(idx) = val;
    //     return parent; // group(0) << "a" (1) << "b"
    //   }
    // };
    struct SlotProxy {
      tiffBandGroup& parent;
      std::size_t idx;
      // seq
      SlotProxy operator<<(std::string_view val) && {
        parent.paths_[idx] = val;
        return SlotProxy{parent, idx + 1};
      }

      //idx jump
      template <typename IndexType>
        requires std::unsigned_integral<IndexType> || std::is_enum_v<IndexType>
        SlotProxy operator<<(IndexType newIdx) && {
          return SlotProxy{parent, static_cast<std::size_t>(newIdx)};
        }
    };

    template <std::unsigned_integral arrIdx>
      SlotProxy operator()(arrIdx idx) & {
        return SlotProxy{*this, static_cast<std::size_t>(idx)};
      }
    SlotProxy operator()(HLS band) & {
      return SlotProxy{*this, static_cast<std::size_t>(std::to_underlying(band))};
    }


    template <std::convertible_to<std::string_view> pathType>
      tiffBandGroup& operator()(pathType path) & {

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

  private:
    std::array<std::filesystem::path, bandCount> paths_{};
