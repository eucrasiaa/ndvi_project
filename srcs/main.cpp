#include "tiffTools.hpp"
#include "tiffCrop.hpp"

#include "tests.hpp"
#include <print>
int main (int argc, char *argv[]) {
  constexpr std::string_view demo("[[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]");
  tests::runAllTests();



  // std::unique_ptr<tiffBandGroup> a = std::make_unique<tiffBandGroup>();
  // auto b = a->at(HLS::Coastal_Aerosol);
  // auto a = tiffBandGroup();
  //
  // // for (const auto& b: a ){
  // //   b
  // // }
  // auto vp = buildVecPair(demo);
  //
  //
  // // std::vector<tiffBandGroup> v;
  // a(HLS::Blue)<<"1"<<"2"<<"3"<<HLS::NIR_Narrow<<"agee";
  // std::print("load demo: {}\n", a);
  // // if(argc > 1){
  // //   v=wFileUtils::buildDirData(argv[1]);
  // // }
  // // else{
  // //   v=wFileUtils::buildDirData();
  // // }
  // // for (const auto& el : v){
  // //   std::print("ent: {}\n", el);
  // // }
  //
  // std::print("\n\n\n");
  // std::print("input pair:{}",vp);
  //
  //
  //
  // // getCTFromDataset( );
  // // std::print("parsed: {}", vp);
  // // std::print("yea {}",a );
  return 0;
}
