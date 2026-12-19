#include "tests.hpp"
#include "tiffTools.hpp"
#include "tiffCrop.hpp"
#include <cassert>
#include <print>
#include <latch>
#include <thread>


namespace tests{
  // bool tryToMultiRegister() {
  //   constexpr int numThreads = 10;
  //   constexpr int perThread = 10;
  //   std::latch start_gate(numThreads);
  //   std::atomic<int> initCount{0};
  //   std::vector<std::jthread> threads;
  //   threads.reserve(numThreads);
  //   for (int i = 0; i < numThreads; ++i) {
  //     threads.emplace_back([&]() {
  //       start_gate.arrive_and_wait();
  //       for (int j = 0; j < perThread; ++j) {
  //         if (tiffTools::detail::ensureGDALInitialized_test()) {
  //           initCount.fetch_add(1, std::memory_order_relaxed);
  //         }
  //       }
  //     });
  //   }
  //
  //   threads.clear();
  //   assert(initCount.load() == 1); 
  //   return true;
  // }

  // bool ensureAltLoadIsValid(){
  //
  // }

  bool allGroupConstructorsWorkRightLValRVal() {
    tiffBandGroup grp;
    const tiffBandGroup& cgrp = grp;
    // [] , at (), const
    static_assert(std::is_same_v<decltype(tiffBandGroup{}[HLS::Red]), std::string&>);
    static_assert(std::is_same_v<decltype(tiffBandGroup{}.at(HLS::Red)), std::string&>);
    static_assert(std::is_same_v<decltype(tiffBandGroup{}.at(0)), std::string&>);
    static_assert(std::is_same_v<decltype(std::declval<const tiffBandGroup>()[HLS::Red]), const std::string&>);
    static_assert(std::is_same_v<decltype(std::declval<const tiffBandGroup>().at(HLS::Red)), const std::string&>);
    grp[HLS::Red] = "red.tif";
    return cgrp.at(HLS::Red) == "red.tif" && cgrp.red() == "red.tif";
  }

  bool groupCorrectBoundsFailures(){
    tiffBandGroup grp;
    bool threwCount  = throwsOutOfRangeProperly([&] { (void)grp.at(HLS::COUNT); });
    bool threwMassiveOoB = throwsOutOfRangeProperly([&] { (void)grp.at(static_cast<HLS>(999)); });
    return threwCount && threwMassiveOoB;
  }



  bool groupEnumsAliasesAllSync() {
    tiffBandGroup grp;
    grp[HLS::B04] = "path/B04.tif";
    return grp[HLS::Band_04] == "path/B04.tif" && grp[HLS::Red] == "path/B04.tif" && grp.red() == "path/B04.tif";
  }

bool slotProxyActuallyWorks() {
    tiffBandGroup grp;
    // 1,2,3,4,8 
    // trust that first string is just insta at 0
    grp<<"b01.tif" << "b02.tif" << "b03.tif";

    //() band jump, uint jump
    grp(HLS::Red) << "b04.tif" << 7u << "b08.tif";
    // <<band jump, int jump
    grp<<HLS::Fmask << "fmask.tif" << 10 << "b10.tif";
    return grp[HLS::B01] == "b01.tif" &&
           grp[HLS::B02] == "b02.tif" &&
           grp[HLS::B03] == "b03.tif" &&
           grp[HLS::Red] == "b04.tif" &&
           grp[HLS::B08] == "b08.tif" &&
           grp[HLS::Fmask] == "fmask.tif" &&
           grp.at(10) == "b10.tif";
}

// slot proxy setup breaks correctly on stupid shit
bool slotProxyProperErrors() {
    tiffBandGroup grp;

    bool threwOnChainOverflow = throwsOutOfRangeProperly([&] { grp(HLS::Fmask) << "fmask.tif" << "overflow.tif"; });

    bool threwonBadjump = throwsOutOfRangeProperly([&] { grp(99u) << "bad.tif"; });

    bool threwonBadJumpAlt = throwsOutOfRangeProperly([&] { grp<<99 << "bad.tif"; });
    return threwOnChainOverflow && threwonBadjump && threwonBadJumpAlt;
}

// has bands, variadic too
bool testHasBands_andVariadic() {
    tiffBandGroup grp;
    if (grp.hasBand(HLS::Red)) return false;
    grp[HLS::Red]   = "r.tif";
    grp[HLS::Green] = "g.tif";
    grp[HLS::Blue]  = "b.tif";
    return grp.hasBands(HLS::Red, HLS::Green, HLS::Blue) && !grp.hasBands(HLS::Red, HLS::SWIR_1);
}


}//namespace
