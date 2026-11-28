#include "tiffCrop.hpp"
#include <cstddef>
#include <expected>
#include <gdal_geotransform.h>
#include <gdal_priv.h>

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

using UniqueSRS = std::unique_ptr<OGRSpatialReference, SRSDeleter>;
using UniqueCT  = std::unique_ptr<OGRCoordinateTransformation, CTDeleter>;
inline void inter_skipdelims(const char*& ptr, const char* end) {
  while (ptr < end && (*ptr == '[' || *ptr == ']' || *ptr == ' ' || *ptr == '/')) {
    ++ptr;
  }
};


// void tmp(){
//   const OGRSpatialReference * spref = b2.dataset->GetSpatialRef();
//   std::print("spacial ref: {},  EPGS: {} \n", spref->GetName(), spref->GetEPSGGeogCS());
//   //
//   //src being the input coordinates from website, WGS 84 (EPSG:4326) -> is why 
//   //
//   constexpr int WGS_84_EPGS_CODE = 4326;
//   OGRSpatialReference srcSRS;
//   srcSRS.importFromEPSG(WGS_84_EPGS_CODE);
//   srcSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Lon, Lat]
//
//
//   const OGRSpatialReference* rawSpref = b2.dataset->GetSpatialRef();
//   // clone to let us mess with it w/o worries ? ig seems good practice
//   OGRSpatialReference* dstSRS = rawSpref->Clone();
//   dstSRS->SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Easting, Northing]
//   OGRCoordinateTransformation* WGS_84_TO_GEOTIFF_CT = OGRCreateCoordinateTransformation(&srcSRS, dstSRS);
//   if (!WGS_84_TO_GEOTIFF_CT) {
//     std::print(stderr,"Transformation failed!\n");
//     OGRSpatialReference::DestroySpatialReference(dstSRS);
//     return 1;
//   }
//   //demo box data
//   std::vector<double> xEasting = { -76.666177, -76.666177, -76.611228, -76.611228, -76.666177 };
//   std::vector<double> yNorthing = {  39.270404,  39.298041,  39.298041,  39.270404,  39.270404 };
//
//   if (WGS_84_TO_GEOTIFF_CT->Transform(xEasting.size(), xEasting.data(), yNorthing.data())) {
//     for (size_t i = 0; i < xEasting.size(); ++i) {
//       std::print("Point {}: Easting = {:.2f} m, Northing = {:.2f} m\n", i, xEasting[i], yNorthing[i]);
//     }
//   }
//   // TODO review cleanup practices
//   // Clean up GDAL  
//   OCTDestroyCoordinateTransformation(WGS_84_TO_GEOTIFF_CT);
//   OGRSpatialReference::DestroySpatialReference(dstSRS);
//
// }


VecPair buildVecPair(std::string_view input){
  // [[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]
  std::array<double, 5> x{};
  std::array<double, 5> y{};
  const char* ptr = input.data();
  const char* end = input.data() + input.size();
  for (std::size_t i = 0; i < 5 && ptr < end; ++i) {
    inter_skipdelims(ptr, end);
    auto [p1, ec1] = std::from_chars(ptr, end, x[i], std::chars_format::fixed);
    ptr = p1;

    inter_skipdelims(ptr, end);
    auto [p2, ec2] = std::from_chars(ptr, end, y[i], std::chars_format::fixed);
    ptr = p2;
  }
  return VecPair{x, y};
}



// RUNS THE  TRNANSFORM! modifes passed one
std::expected<VecPair, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, VecPair& out) {
  if (!ct.Transform(out.first.size(), out.first.data(), out.second.data())) {
    return std::unexpected("GDAL coordinate transformation failed :<");
  }
  return out; 
}

// makes a copy here, cause mutates in place!
std::expected<VecPair, std::string_view> convertCoordinates(OGRCoordinateTransformation& ct, const VecPair& pair){
  VecPair out = pair; 
  return transformInPlace(ct, out);
}


//alt versions
std::expected<VecPair, std::string_view> convertCoordinates(OGRCoordinateTransformation& ct, std::span<const double, 5> x, std::span<const double, 5> y){
  VecPair out{
    .first  = {x[0], x[1], x[2], x[3], x[4]},
      .second = {y[0], y[1], y[2], y[3], y[4]}
  };
  return transformInPlace(ct, out);
}

std::expected<VecPair, std::string_view> convertCoordinates(OGRCoordinateTransformation& ct, std::span<const double, 10> xy){
  return convertCoordinates(ct, xy.first<5>(), xy.last<5>());
} 


// constexpr std::expected<VecPair, std::string_view> convertCoordinates(OGRCoordinateTransformation& ct, std::span<double, 5> x, std::span<double,5> y){ 
//   return convertCoordinates(ct, VecPair{
//     .first  = std::to_array<double>({x[0], x[1], x[2], x[3], x[4]}), 
//       .second = std::to_array<double>({y[0], y[1], y[2], y[3], y[4]})
//   });
// skips allocs?

// std::array<double, 5> first;
// std::array<double, 5> second;
// std::ranges::copy(x, first.begin());
// std::ranges::copy(y, second.begin());
// return VecPair{first, second};
// }

// OGRCoordinateTransformation* WGS_84_TO_GEOTIFF_CT = OGRCreateCoordinateTransformation(&srcSRS, dstSRS);
//
// }
