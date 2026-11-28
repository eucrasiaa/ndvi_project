#include "tiffCrop.hpp"
#include <print>
#include "tiffBandGroup.hpp"
int main (int argc, char *argv[]) {

  
  constexpr std::string_view demo("[[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]");
  std::unique_ptr<tiffBandGroup> a = std::make_unique<tiffBandGroup>();

  auto b = a[HLS::Coastal_Aerosol];
  auto vp = buildVecPair(demo);
  std::print("parsed: {}", vp);
  return 0;
}
