#pragma once
#include <concepts>
#include <filesystem>
#include <array>
#include <string_view>

template <typename T>
concept stringLike = std::convertible_to<T,std::string_view>;
constexpr std::string_view VSICURLEXPECTEDPREFIX = "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov";

constexpr std::array<std::string_view, 7> BAND_SUFFIXES = {
    "B04", "B03", "B02", "B08", "B8A", "B11", "Fmask"
};
constexpr std::string_view VSICURL_MAIN_DEFAULT_CACHE = "./new_cache";

bool quickCheckURL(const char* url) noexcept;
bool quickCheckURL(std::string_view url) noexcept;
struct tiffQueueEnt{
  std::string vsiURL;
  std::filesystem::path localFile;
};

bool vsiCurlAtomic(const tiffQueueEnt& job, size_t workerID);
