
```sh
make -j2 revis
make -j2 ndvi-worker
make test
```

Run the website from the repository root with `make go`, then open
`http://localhost:8080`. Draw a rectangle, choose a date range, and select
**Analyze rectangle**. The Makefile uses `go` from your `PATH` by default. If
needed, choose another Go executable with `make GO=go.exe go` or
`make GO=/path/to/go go`. Protected granules require `EARTHDATA_TOKEN` in the
Go server's environment or a local `.apikey.txt`. Never commit credentials.
The website selects the lowest-cloud scene per tile each month. A scene with
no valid pixels after cloud and quality masking is reported without NDVI output;
this is not necessarily a date-range problem.

### PowerShell

When using `.apikey.txt` and clearing stale process-local overrides, stop the
server with **Ctrl+C**, then run these commands in PowerShell before starting it:

```powershell
Remove-Item Env:EARTHDATA_TOKEN -ErrorAction SilentlyContinue
Remove-Item Env:NDVI_WORKER_PATH -ErrorAction SilentlyContinue
make go
```

These commands affect only the current PowerShell session. If using the
`EARTHDATA_TOKEN` environment variable for authentication, do not remove it.
To select a specific Go executable from PowerShell, for example:
`make GO='C:/path/to/go.exe' go`.

## Legacy C++ project notes

The notes below describe the raster library and standalone demo, not a separate
website workflow.

main -> testing stuff 
REVISION:

`make -j$(nproc) dbg=y revis`
- or `dbg=n / no arg` for turning off (some) debug prints 
- need to finish that lol 

builds the cpp demo (main.cpp)

`make go` runs the integrated Go webserver

`make` `o_vsdicurl` `o_tiffinfo`, `o_tiffinfo` 
for the old setup binaries if needed?


BASIC USE:

OPTIONAL: set custom config?
- will auto set config once safely if not called. rerun init to update config if needed

tiffTools::init( Config )
defaults:
cache-> "./new_cache"; 
write-> "./out_cache"; (not used)
apikey->"./.apikey.txt"; (or passed as a Env var of `EARTHDATA_TOKEN`)
- api optional, only if attempting to access non cached files 
cookie file -> "netscape_cookies.txt" 
cookie jar -> "nasa_cookies.txt";

struct tiffToolConfigs{
    std::string tiffCache;
    std::string tiffOutCache;
    std::string keyFile;
    std::string cookiefile;
    std::string cookiejar; 
}


given a geoJSON (as const val, argc, etc. just make a string_view of it)
`"[[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]"` 
build an areaOfInterest ! 

`VecPair areaOfInterest = buildVecPair('STRING OF COORDS');`

open a tiff file:
- format of "/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/...(rest)"
    - ...BAND.tif (specific band)
    - ...v2. (no band selected)

std::expected<Raster<T>, std::string> readWindow(std::string_view uri, const VecPair& areaOfInterest,(OPT: HLS band))
will return a "Raster" object of that requested band!

all the processing or viewing ones take in that raster :)


future:
GDALWarp:
- trusting that we wont need it for demo... just pick within a tile god please.

vsiCurlAtomic?  
- 10+ dates x 5-7 bands  = tons of GBS, just std::jthread like readWindow prolly lol 
- explore cache later

writeback logic: 
- might be worth to drop a multiband crop just for ref? but for now i just write a ndvi,ndwi.tif



### tiffProcess.cpp hpp 
`Raster<float> normalizedDiff(Raster a, Raster b, Raster fmask = null)`
    generic wrapper for normalized diff, eg : ndiff(NIR,R) = NDVI, ndiff(B8A, B11) or whatevrr for = NDWI
  
`std::optional<Raster<T>> computeDiff(const Raster<T>& first, const Raster<T>& second, const Rest&... rest)`
- just does a subtraction 


### VecPair.hpp + VecPairUtils.hpp:
2@5 float arrays basically 
core functions:
- used to describe a geometric box of coordinates (5 points is standard for geotiff boxes, to show closure(?))
- functionality of loading from a string (format output by website)
    - outputs as GeoJSON `[longitude, latitude]`
- used in the tiffCrop logic for describing box
also now supports variable arrays via  
struct DynVecPair { std::vector<double> first; std::vector<double> second; };


### tiffCrop.hpp+tiffCrop.cpp
utilities revolving around coordiate transforms 
core functions:
- input dataset tiff, GeoJSON as vecpair and returns a transformed vecPair matching the box to the projection of dataset
    - only needs `OGRCoordinateTransformation` so:
        - takes file path, dataset (GDALDataset, GDALDatasetUniquePtr, GDALDatasetH (?)), or OGRSpatialReference 
        - all can be mapped down, makes it easy
- vecPair and a dataset/band and crop it down (chosen output format... ew) 


computePixelWindow -> reads in a dataset + geoJSON,  returns a pixelWindow that can crop down an open band!!! 
- used by tiffIO
 

`std::expected<void, std::string_view> transformInPlace( OGRCoordinateTransformation& ct, std::span<double> x, std::span<double> y);`
`[[nodiscard]] std::expected<std::unique_ptr<OGRCoordinateTransformation, CTDeleter>, std::string_view> getCTFromDataset(const GDALDataset& ds);`

#### future thoughts
will likely house band cut + writeback here? or maybe file utils for writeback and transforms here


### tiffBandUtils.hpp
mostly a bitwise util for working with the FMask band (which is a bitpacked uint8_t)
  enum class FMask::bits : uint8_t{
    Cirrus         = 1u << 0, 
    Cloud          = 1u << 1, 
    AdjCloudShadow = 1u << 2, 
    CloudShadow    = 1u << 3, 
    SnowIce        = 1u << 4, 
    Water          = 1u << 5, 
    AOTLevel       = 3u << 6, 
  };
a isMasked(uint8_t) util

### tiffIO.cpp/hpp 
hopefully all GDALDataset opening closing is contained to here?
- read window


### tiffBandGroup.hpp  + tiffFileUtils
tools for loading cached tiffs into nicer structures to work with!
#### band enums:
#define HLS_BAND(b_short, b_long, b_name) \
  b_short, b_long = b_short, b_name = b_short
enum class HLS : std::size_t {
  B01, Band_01 = B01, Coastal_Aerosol = B01,
  HLS_BAND(B02, Band_02, Blue),
  HLS_BAND(B03, Band_03, Green),
  HLS_BAND(B04, Band_04, Red),
  HLS_BAND(B05, Band_05, Red_Edge_1),
  HLS_BAND(B06, Band_06, Red_Edge_2),
  HLS_BAND(B07, Band_07, Red_Edge_3),
  HLS_BAND(B08, Band_08, NIR_Broad),
  HLS_BAND(B8A, Band_8A, NIR_Narrow),
  HLS_BAND(B09, Band_09, Water_Vapor),
  HLS_BAND(B10, Band_10, Cirrus),
  HLS_BAND(B11, Band_11, SWIR_1),
  HLS_BAND(B12, Band_12, SWIR_2),
  HLS_BAND(Fmask, Band_Fmask, QA_Mask),
  COUNT
#### class tiffBandGroup() documentation - love! 
a band group defines a grouping of HLS bands from a given date + tile 
tiffBandGroup:
Members-public:
- bandCount -> const # of band count for array logic (from HLS_BAND::COUNT)
- std::string dateRaw = the unformatted string in the file path name `2026069T155101`
- std::string tile = MGRS Tile ID: `T18SUJ` ->  maybe consider splitting to UTM ZONE [0-1], Lat band [2]  and Inner tile designation [3-4]
    - only for tile stitching logic later on, helps identify when i need to reproject vs safe stitch? 
- std::chrono::year_month_day date = parsed date

Accessors:
operator[](HLS band) : accessor to a std::filesystem::path ! Smart reference, matches request type 
at(HSL band) : additional functional accessor, behaves same as operator[]

Direct readonly getter shorthands also available:
`[[nodiscard]] const auto& name()        const noexcept { return (*this)[Enum]; }`
.red()	=== `paths[HLS::Red]`
.green() === `paths[HLS::Green]`
.blue() === `paths[HLS::Blue]`
.nir_broad() === `paths[HLS::NIR_Broad]`
.nir_narrow() === `paths[HLS::NIR_Narrow]`
.swir1() === `paths[HLS::SWIR_1]`
.fmask() === `paths[HLS::Fmask]`


additional validators:
bool hasBand(HLS)  - checks if a band exists in this group 
 
variadic version available with: 
bool hasBands(HLS...) ! 

Loading methods:
custom stream-style assigment! 
1. (optional) select first band  (defaults to HLS::B01):
    - group(idx), group(HLS band), group<<idx, group<<HLS::band 
2. pass the path to band -
    - group<<idx<<"./cache/B01.tif"; 

chainable, allows swapping index on the fly:
examples:
```c
tiffBandGroup grp;
grp<<"B01"<<"B02"<<"B03"<<"B04"<<HLS::NIR_Narrow<<"BNIR_NAR.tif";
grp(HLS::B8A)<<"Band8A.tif";
```

internally, we just store this:
std::array<std::filesystem::path, bandCount> paths_{};


### tiffTools.hpp
generic library entrance point with includes:
does hold wrappers around init i havent really designed fully yet beyond no config init
  inline void init() {
    detail::ensureGDALInitialized();
  }
  inline void init(const configOptions& opts = {}) { 
    detail::activeConfig()=opts;
    detail::ensureGDALInitialized();
    std::print(" config: {} and {}", detail::activeConfig().cacheDirectory.string(), detail::activeConfig().writeOutDirectory.string());
  }

### tiffFileUtils.cpp/hpp
 
 right now only serves to be the interface with std::filesystem to iterate thru a tifffile cache and build a whole vec of tiffBandGroups
ex:
  std::vector<tiffBandGroup> buildDirData(const std::filesystem::path& cacheDirALT) {
    std::map<std::string, tiffBandGroup> groupMap;
    try {
      for (const auto& entry : std::filesystem::recursive_directory_iterator(cacheDirALT)) {
        if (!entry.is_regular_file() || entry.is_symlink()) continue;

holdover from old single file version



### vsicurl.hpp/cpp 
currently a standalone main() file, that takes in any number of args of form 
"/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T18SUJ.2026194T154809.v2.0/HLS.S30.T18SUJ.2026194T154809.v2.0.", and uses the GDAL library to vsicurl with my api key and stuff 

downlaods bands:
constexpr std::array<std::string_view, 7> BAND_SUFFIXES = {
    "B04", "B03", "B02", "B08", "B8A", "B11", "Fmask"
};
writes to ./new_cache 

all very hardcoded, likely good idea to break this into a more reusable library
currently is threaded and takes in a queue, directly tied to my go web server but i likely wanna break it up, ex:
```c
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
```
