#pragma once
#include <array> 
#include <format>
#include <vector>
struct VecPair {
  std::array<double, 5> first;
  std::array<double, 5> second;
};
struct DynVecPair {
  std::vector<double> first;
  std::vector<double> second;
};

template<>
struct std::formatter<VecPair, char> {
  enum class howToPrint{
    BOTH,
    ONLY_FIRST,
    ONLY_SECOND
  };
  howToPrint parseFormat = howToPrint::BOTH;
  constexpr auto parse(std::format_parse_context& ctx) {
    auto it = ctx.begin();
    if (it == ctx.end())
      return it;
    if (*it == '0'){ 
      parseFormat = howToPrint::ONLY_FIRST;
      ++it;
    }
    else if (*it == '1'){
      parseFormat = howToPrint::ONLY_SECOND;
      ++it;
    }
    if (it != ctx.end() && *it != '}')
      throw std::format_error("Invalid format args for VecPair.");
    return it;
  }
  template<class FmtContext>
    auto format(const VecPair& pair, FmtContext& ctx) const {
      switch (parseFormat) {
        case howToPrint::ONLY_FIRST:
          return std::format_to(ctx.out(), "{}", pair.first);
        case howToPrint::ONLY_SECOND:
          return std::format_to(ctx.out(), "{}", pair.second);
        case howToPrint::BOTH:
        default:
          return std::format_to(ctx.out(), "({}, {})", pair.first, pair.second);
      }
    }

};
