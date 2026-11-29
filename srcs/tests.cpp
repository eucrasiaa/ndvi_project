#include "tests.hpp"
#include "tiffTools.hpp"
#include "tiffCrop.hpp"
#include <cassert>
#include <print>
#include <latch>
#include <thread>


namespace tests{
  bool tryToMultiRegister() {
    constexpr int numThreads = 10;
    constexpr int perThread = 10;
    std::latch start_gate(numThreads);
    std::atomic<int> initCount{0};
    std::vector<std::jthread> threads;
    threads.reserve(numThreads);
    for (int i = 0; i < numThreads; ++i) {
      threads.emplace_back([&]() {
        start_gate.arrive_and_wait();
        for (int j = 0; j < perThread; ++j) {
          if (tiffTools::detail::ensureGDALInitialized_test()) {
            initCount.fetch_add(1, std::memory_order_relaxed);
          }
        }
      });
    }

    threads.clear();
    assert(initCount.load() == 1); 
    return true;
  }

  bool ensureAltLoadIsValid(){

  }

}//namespace
