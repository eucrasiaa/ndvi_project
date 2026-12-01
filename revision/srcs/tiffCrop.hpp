#pragma once
#include "VecPair.hpp"
#include <span>
#include <expected>
#include <gdal_dataset.h>
#include <format>
// #include 
namespace tiffTools{
struct Coord {
  double lon;
  double lat;
};


struct SRSDeleter {
  void operator()(OGRSpatialReference* p) const {
    if (p) OGRSpatialReference::DestroySpatialReference(p);
  }
};
struct CTDeleter {
  void operator()(OGRCoordinateTransformation* p) const {
    if (p) OGRCoordinateTransformation::DestroyCT(p);
  }
};

struct pixelWindow{
  int xOff; // minCol
  int yOff; // minRow
  int width; // maxCol - minCol
  int height; // maxRow - minRow
};

// generally you'll probably wanna interact with this? 
// areaOfInterest = USERS UNCONVERTED LONG/LAT! will convert here
std::expected<pixelWindow, std::string_view> computePixelWindow(const GDALDataset& ds, const VecPair& areaOfInterest);

// core in-place mutator! cause gdal does it in place, only run that when safe to actually in-place
// span<double>? can catch VecPair + DynVecPair all the same no copy overhead basically :)
std::expected<void, std::string_view> transformInPlace( OGRCoordinateTransformation& ct, std::span<double> x, std::span<double> y);
// lovely joy kind 
inline std::expected<void, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, VecPair& out){return transformInPlace(ct, out.first, out.second);}
inline std::expected<void, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, DynVecPair& out){return transformInPlace(ct, out.first, out.second);}
// std::expected<void, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, VecPair& out);

// all of these are the quick fixed length ones for vecpair, always prefered!
// PUBLIC MAIN ONE! give the user the default of keeping both. (does a copy!)
//
std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, const VecPair& pair); 

// alt publics 
std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double, 5> x, std::span<const double, 5> y);
std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double, 10> xy);

//all dynamics fall under here
std::expected<DynVecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double> x, std::span<const double> y);
// only interal? so 
// inline void inter_skipdelims(const char*& ptr, const char* end);

// always will be safe cause to even have a GDALDataset, we can trust in drivers having been already registered
// data sets are the HLS ones, which in this case will be destination! 
// treat the src as the passed in coordinates (unless otherwise?) 
// [[nodiscard]] std::unique_ptr<OGRCoordinateTransformation, CTDeleter> getCTFromDataset(GDALDataset& ds);
[[nodiscard]] std::expected<std::unique_ptr<OGRCoordinateTransformation, CTDeleter>, std::string_view> getCTFromDataset(const GDALDataset& ds);

// in case i need to worry abt C version?
[[nodiscard]] inline std::expected<std::unique_ptr<OGRCoordinateTransformation, CTDeleter>, std::string_view> getCTFromDataset(GDALDatasetH hDS) {
  if (!hDS) {
    return std::unexpected("Null dataset handle");
  }
  return getCTFromDataset(*GDALDataset::FromHandle(hDS));  
  // return getCTFromDataset(GDALDataset::FromHandle(hDS));
}

}

template<>
struct std::formatter<tiffTools::pixelWindow, char> {
  constexpr auto parse(std::format_parse_context& ctx) {return ctx.begin();}
  auto format(const tiffTools::pixelWindow& p, std::format_context& ctx) const {
    return std::format_to(ctx.out(), "pW: mC:{}, mR:{} \t winW:{}, winH:{}", p.xOff, p.yOff, p.height, p.width);
  }
};

