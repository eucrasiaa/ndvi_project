#pragma once 
#include "VecPair.hpp"
namespace detail{
  inline void skipdelims(const char*& ptr, const char* end) {
    while (ptr < end && (*ptr == '[' || *ptr == ']' || *ptr == ' ' || *ptr == '/')) {
      ++ptr;
    }
  };
}

inline VecPair buildVecPair(std::string_view input){ 
  // [[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]
  VecPair out{};
  const char* ptr = input.data();
  const char* end = input.data() + input.size();
  for (std::size_t i = 0; i < 5 && ptr < end; ++i) {
    detail::skipdelims(ptr, end);
    auto [p1, ec1] = std::from_chars(ptr, end, out.first[i], std::chars_format::fixed);
    if (ec1 != std::errc{}) break;
    ptr = p1;

    detail::skipdelims(ptr, end);
    auto [p2, ec2] = std::from_chars(ptr, end, out.second[i], std::chars_format::fixed);
    if (ec2 != std::errc{}) break;
    ptr = p2;
  }
  return out;
}

