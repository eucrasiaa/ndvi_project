#pragma once
#include <concepts>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <utility>
template <typename F>
struct NamedTest {
  std::string_view name;
  F func;
};

namespace tests{


  //make sure bounds catches actually. yk. bounds catch ?
  template <std::invocable Fn>
  bool throwsOutOfRangeProperly(Fn&& fn) {
    try {
      std::forward<Fn>(fn)();
      return false; 
    } catch (const std::out_of_range&) {
      return true; 
    } catch (...) {
      return false;
    }
  }
  template <typename... Tests>
  requires (std::predicate<decltype(Tests::func)> && ...)
    bool helper_runTests(Tests... tests) {
      bool allPassed = true;
      auto run_one = [](const auto& t) {
        const bool passed = t.func();
        if (passed) {
          std::fprintf(stdout, "[PASSED] %.*s\n",
                       static_cast<int>(t.name.size()), t.name.data());
        } else {
          std::fprintf(stderr, "[FAILED] %.*s\n",
                       static_cast<int>(t.name.size()), t.name.data());
        }
        return passed;
      };

      ((allPassed = run_one(tests) && allPassed), ...);
      return allPassed;
    }

  bool tryToMultiRegister();
  // bool ensureAltLoadIsValid();
  bool allGroupConstructorsWorkRightLValRVal();
  bool groupCorrectBoundsFailures();
  bool groupEnumsAliasesAllSync();
  bool slotProxyActuallyWorks();
  bool slotProxyProperErrors();
  bool testHasBands_andVariadic();

#define TEST_CASE(fn) NamedTest{#fn, fn}

  bool normalizedDiffUsesNirFirst();
  bool clipsAndWritesNdviGeoTiff();
  bool readsGoSceneManifest();

  inline bool runAllTests(){
    return helper_runTests(
        TEST_CASE(tryToMultiRegister),
        TEST_CASE(allGroupConstructorsWorkRightLValRVal),
        TEST_CASE(groupCorrectBoundsFailures),
        TEST_CASE(groupEnumsAliasesAllSync),
        TEST_CASE(slotProxyActuallyWorks),
        TEST_CASE(slotProxyProperErrors),
        TEST_CASE(testHasBands_andVariadic),
        TEST_CASE(normalizedDiffUsesNirFirst),
        TEST_CASE(clipsAndWritesNdviGeoTiff),
        TEST_CASE(readsGoSceneManifest)
        // TEST_CASE()
        );
  }
} // namespace end 
// int main (int argc, char *argv[]) {
//
//
//   constexpr std::string_view demo("[[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]");
//   // std::unique_ptr<tiffBandGroup> a = std::make_unique<tiffBandGroup>();
//   // auto b = a->at(HLS::Coastal_Aerosol);
//   auto a = tiffBandGroup();
//
//   // for (const auto& b: a ){
//   //   b
//   // }
//   auto vp = buildVecPair(demo);
//
//
//   // std::vector<tiffBandGroup> v;
//   a(HLS::Blue)<<"1"<<"2"<<"3"<<HLS::NIR_Narrow<<"agee";
//   std::print("load demo: {}\n", a);
//   // if(argc > 1){
//   //   v=wFileUtils::buildDirData(argv[1]);
//   // }
//   // else{
//   //   v=wFileUtils::buildDirData();
//   // }
//   // for (const auto& el : v){
//   //   std::print("ent: {}\n", el);
//   // }
//
//   std::print("\n\n\n");
//   std::print("input pair:{}",vp);
//
//
//
//   // getCTFromDataset( );
//   // std::print("parsed: {}", vp);
//   // std::print("yea {}",a );
//   return 0;
// }
