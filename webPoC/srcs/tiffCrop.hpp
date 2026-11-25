#pragma once
#include <array>
#include <span>
// #include 
struct Coord {
    double lon;
    double lat;
};
struct VecPair {
    std::array<double, 5> first;
    std::array<double, 5> second;
};


VecPair convertCoordinates(std::span<double, 10> xy);
VecPair convertCoordinates(std::span<double, 5> x, std::span<double,5>y);
inline void inter_skipdelims(const char*& ptr, const char* end);
