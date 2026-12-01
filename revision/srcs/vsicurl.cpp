#include "vsicurl.hpp"
#include <filesystem>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>
#include <print>
#include <gdal.h>
#include <gdal_dataset.h>
#include <gdal_frmts.h>
#include "internalTiffToolsInit.hpp"

namespace fs = std::filesystem;

#define LOGGING
//  /vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T18SUJ.2026194T154809.v2.0/HLS.S30.T18SUJ.2026194T154809.v2.0.
// 

// auto dirView = std::views::all(std::filesystem::recursive_directory_iterator(cacheDirALT));

bool quickCheckURL(const char* url) noexcept {
    return url != nullptr && std::strncmp(url, VSICURLEXPECTEDPREFIX.data(), VSICURLEXPECTEDPREFIX.size()) == 0;
}
bool quickCheckURL(std::string_view url) noexcept {
    return url.starts_with(VSICURLEXPECTEDPREFIX);
}

// bool needDownload(){ 
// }


bool vsiCurlAtomic(const tiffQueueEnt& job, size_t workerID) {
  VSILFILE* vsiFileIn = VSIFOpenL(job.vsiURL.c_str(), "rb");
  if (!vsiFileIn) {
    std::print(stderr, "[BAD!!! - open] error on open of {}: {}\n", job.vsiURL, CPLGetLastErrorMsg());
    return false;
  }
  fs::path tempFile = job.localFile;
  tempFile += ".tmp." + std::to_string(getpid()) + "." + std::to_string(workerID);
  VSILFILE* vsiFileOut = VSIFOpenL(tempFile.string().c_str(), "wb");


  if (!vsiFileOut) {
    VSIFCloseL(vsiFileIn);
    return false;
  }
  //256kb
  constexpr size_t buffSize = 256 * 1024; 
  std::vector<char> buffer(buffSize);
  bool noIssuses = true;

  while (true) {
    size_t bytesRead = VSIFReadL(buffer.data(), 1, buffSize, vsiFileIn);
    if (bytesRead > 0) {
      if (VSIFWriteL(buffer.data(), 1, bytesRead, vsiFileOut) != bytesRead) {
        noIssuses = false;
        break;
      }
    }
    if (bytesRead < buffSize) {
      if (VSIFErrorL(vsiFileIn)) noIssuses = false;
      break;
    }
  }

  VSIFCloseL(vsiFileOut);
  VSIFCloseL(vsiFileIn);

  std::error_code ec;
  if (noIssuses) {
    fs::rename(tempFile, job.localFile, ec);
    if (ec) {
      fs::remove(tempFile, ec);
      return false;
    }
    return true;
  }

  fs::remove(tempFile, ec);
  return false;
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    fputs("invalid usage! try: ./tiffDownload <vsicurl_base_url_1> [url_2 ...]\n", stderr);
    return 1;
  }
  // GDALRegister_GTiff();
  GDALAllRegister();
// CPLSetConfigOption("CPL_CURL_VERBOSE", "YES");
  CPLSetConfigOption("GDAL_HTTP_COOKIEFILE", "netscape_cookies.txt"); 
  CPLSetConfigOption("GDAL_HTTP_COOKIEJAR", "nasa_cookies.txt"); 
  CPLSetConfigOption("GDAL_HTTP_NETRC", "YES");
  CPLSetConfigOption("GDAL_HTTP_UNSUB_REDIRECTION", "YES");
  CPLSetConfigOption("GDAL_HTTP_UNSUPPORTED_PROTOCOL", "ALLOW");
  // std::string_view sv = filePath;
  // if (const char* envToken = std::getenv("EARTHDATA_TOKEN")) {
  //       std::string authHeader = std::string("Authorization: Bearer ") + envToken;
  //       CPLSetConfigOption("GDAL_HTTP_HEADERS", authHeader.c_str());
  // }
  // std::string token = "Authorization: Bearer eyJ0eXAiOiJKV1QiLCJvcmlnaW4iOiJFYXJ0aGRhdGEgTG9naW4iLCJzaWciOiJlZGxqd3RwdWJrZXlfb3BzIiwiYWxnIjoiUlMyNTYifQ.eyJ0eXBlIjoiVXNlciIsInVpZCI6InNlbnQyaGFybW9uaXpldW1iY3Byb2oiLCJzdWIiOiJzZW50Mmhhcm1vbml6ZXVtYmNwcm9qIiwiZXhwIjoxNzk3Nzk0ODQ0LCJpYXQiOjE3OTI2MTA4NDQsImlzcyI6Imh0dHBzOi8vdXJzLmVhcnRoZGF0YS5uYXNhLmdvdiIsImlkZW50aXR5X3Byb3ZpZGVyIjoiZWRsX29wcyIsImFjciI6ImVkbCIsImFzc3VyYW5jZV9sZXZlbCI6M30.Dn_LEJGLdQy-WFbyVXSH3vcVnUTyxYuhEA3p3PRlx0s4tiSDDEmkVyn6CmFI-pTChlaWrZ2BJRzyJHhiql1ra9t6uybcGHyN3SFp8QtLPPDaMh0Ntx6Ye9-wbVMYTvK871XLTnlPem9pqPSXow8labjVdBygk9QtvQj895cKKuHZH9RwYS7q8lv7dUj79lxKB6dCnn6aFRHMXhYsDeE4Pva8y4LGAoUvGhefy-15Eh9MbAvzZzu8muvqOm1uh6lwAvzJHSJce-BzFRjlr_88ibvZ2kmXHbH1J5UY4KEZwshyps15BoztRk-DPXCAVIy8s49gaMGTvjqZHtcAgpD62Q";
  // CPLSetConfigOption("GDAL_HTTP_HEADERS", token.c_str());

  CPLSetConfigOption("GDAL_HTTP_HEADER_FILE", "./.apikey.txt");

  std::error_code ec;
  fs::create_directories(VSICURL_MAIN_DEFAULT_CACHE, ec);
  std::vector<tiffQueueEnt> queue;

  // build queue with all the stringmanip stuff 
  for (int i = 1; i < argc; ++i) {
    // if(quickCheckURL(argv[i])){
    //   fputs("error in passed argument? \n",stderr);
    //   fputs(argv[i],stderr);
    //   continue;
    // }
    std::string baseURL(argv[i]);
    size_t lastSlash = baseURL.find_last_of('/');
    std::string baseName = (lastSlash == std::string::npos) ? baseURL : baseURL.substr(lastSlash + 1); // fallback safely if path is weird ig? no / = just filename fwiw
    for (const auto& suffix : BAND_SUFFIXES) {
      std::string filename = baseName;
      filename += suffix;
      filename += ".tif";
      fs::path localFile = fs::path(VSICURL_MAIN_DEFAULT_CACHE) / (filename);
      if (fs::exists(localFile, ec) && fs::file_size(localFile, ec) > 0) {
        continue;
      }

      std::string vsiUrlFull = baseURL;
      vsiUrlFull += suffix;
      vsiUrlFull += ".tif";
      queue.push_back({vsiUrlFull, localFile});
    }
  }
  if (queue.empty()) {
    std::print("all requested tiffs cached! no work done\n");
    return 0; // all exist in cache so early break
  }
#if defined(LOGGING) 
  std::print(stderr, "built a queue of {}", queue.size()); 
#endif

  constexpr size_t kMaxThreads = 8;
  const size_t numThreads = std::min(kMaxThreads, queue.size());
  std::atomic<size_t> nextIdx{0};
  std::atomic<int> failures{0};
  std::vector<std::thread> workers;
  workers.reserve(numThreads);
  for (size_t t = 0; t < numThreads; ++t) {
    workers.emplace_back([&, t]() {
      while (true) {
        size_t idx = nextIdx.fetch_add(1, std::memory_order_relaxed);
        if (idx >= queue.size()) break;
        if (!vsiCurlAtomic(queue[idx], t)) {
        failures.fetch_add(1, std::memory_order_relaxed);
        }
        }
      });
  }

  for (auto& w : workers) {
    w.join();
  }

  return failures.load() > 0 ? 1 : 0;
  // GDALDatasetUniquePtr dataset= GDALDatasetUniquePtr(GDALDataset::Open(std::string(sv).c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY ));



}

// void cacheBuild(const std::filesystem::path& cachePath = DEFAULT_CACHE){
//   for (const auto& entry : std::filesystem::recursive_directory_iterator(cachePath)) {
//     if (entry.is_regular_file()) {
//
//    }
//   }
//   std::error_code ec;
//   if (fs::exists(localFile, ec) && fs::file_size(localFile, ec) > 0) {
//     continue; // Already cached and valid—skip GDALOpenEx completely
//   }
// }


// int executeVSICURL(std::string_view vsicurlurl){
//   VSIFOpenL(vsicurlurl.data(), "rb");
// }
//
// void a(){
//   bool isRemote=false;
//   std::string pszRemoteURL_BASE(argv[1]);
//   fs::path cacheDir = "./new_cache";
//   fs::create_directories(cacheDir);                              
//   // B08 NIR broad: NDWI 
//   // B8A NIR narrow: NDWI
//   // B11 SWIR 1: NDWI 
//   //
//   std::vector<std::string> bandSuffixes = {"B04", "B03", "B02", "B08", "B8A", "B11", "Fmask"};
//   for (size_t b = 0; b < bandSuffixes.size(); ++b) {
//     std::string suffix = bandSuffixes[b];
//     std::string remoteURL = pszRemoteURL_BASE + suffix + ".tif";
//     size_t lastSlash = pszRemoteURL_BASE.find_last_of('/');
//     std::string baseName = pszRemoteURL_BASE.substr(lastSlash + 1);
//     std::string cacheFileName = baseName + suffix + ".tif";
//
//     fs::path localFile = cacheDir / cacheFileName;
//
//     std::string activeFilename;
//     bool isRemote = false;
//
//     if (fs::exists(localFile)) {
//
// #if defined(LOGGING)
//       std::print("Using cached band {}: {}\n", suffix, localFile.string());
// #endif 
//       activeFilename = localFile.string();
//     } else {
//
// // #if defined(LOGGING)
//       std::print("Downloading band {} via vsicurl...\n", suffix);
// // #endif
//       activeFilename = remoteURL;
//       isRemote = true;
//     }
// }
//
