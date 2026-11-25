#include "tiffCrop.hpp"
#include <cstddef>
#include <gdal_geotransform.h>
#include <gdal_priv.h>
#include <charconv>

// extern "C" void process_polygon(const Coord* coords, size_t count) {
//   for (size_t i = 0; i < count; ++i) {
//     double lon = coords[i].lon;
//     double lat = coords[i].lat;
//   }
// }
inline void inter_skipdelims(const char*& ptr, const char* end) {
  while (ptr < end && (*ptr == '[' || *ptr == ']' || *ptr == ' ' || *ptr == '/')) {
    ++ptr;
  }
};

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

VecPair convertCoordinates(std::span<double, 10> xy){
  return convertCoordinates(xy.first<5>(), xy.last<5>());
} 


VecPair convertCoordinates(VecPair &pair){

}

VecPair convertCoordinates(std::span<double, 5> x, std::span<double,5> y){ 
  std::array<double, 5> first;
  std::array<double, 5> second;
  std::ranges::copy(x, first.begin());
  std::ranges::copy(y, second.begin());


  return VecPair{first, second};
}

// OGRCoordinateTransformation* WGS_84_TO_GEOTIFF_CT = OGRCreateCoordinateTransformation(&srcSRS, dstSRS);
//
// }
