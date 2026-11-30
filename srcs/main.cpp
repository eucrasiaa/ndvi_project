#include "VecPairUtils.hpp"
#include "tiffTools.hpp"
#include "tiffIO.hpp"
#include "tests.hpp"
#include <print>


int main (int argc, char *argv[]) {
  constexpr std::string_view demo("[[-76.666177 39.270404] [-76.666177 39.298041] [-76.611228 39.298041] [-76.611228 39.270404] [-76.666177 39.270404]]");



  // std::vector<double> xEasting = { -76.666177, -76.666177, -76.611228, -76.611228, -76.666177 };
  // std::vector<double> yNorthing = {  39.270404,  39.298041,  39.298041,  39.270404,  39.270404 };

  std::string exTiff02 = "./new_cache/HLS.S30.T18SUJ.2026154T160701.v2.0.B02.tif";
  std::string exTiff03 = "./new_cache/HLS.S30.T18SUJ.2026154T160701.v2.0.B03.tif";
  std::string exTiff04 = "./new_cache/HLS.S30.T18SUJ.2026154T160701.v2.0.B04.tif";
  
  
  auto vecpair = buildVecPair(demo); 
  auto band = readWindow<int16_t>("/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/HLS.S30.T18SUJ.2019091T154819.v2.0/HLS.S30.T18SUJ.2019091T154819.v2.0.B04.tif", vecpair );
  if(!band) std::print(stderr, "FAILURE: {}\n", band.error());
  std::print("GOD PLEASE {}", band.value());
  // tiffTools::init();
  // std::vector<tiffBandGroup> v = wFileUtils::buildDirData();
  // if(v[1].hasBand(HLS::Red)){
  //   std::print("band: {}\n",v[1][HLS::Red]);
  //   GDALRasterBand* band;
  //
  //   GDALDataset* opendata = GDALDataset::Open(v[1][HLS::Red].c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY);
  //   auto g = tiffTools::computePixelWindow(*opendata, vecpair);
  // }
  //   int width, height;
  //   std::vector<std::int16_t> intVec;
  //   std::vector<float> floatVec;
  //   if(opendata != nullptr && opendata->GetRasterCount() > 0){
  //     band = opendata->GetRasterBand(1);
  //   } 
  //   width = opendata->GetRasterXSize();
  //   height = opendata->GetRasterYSize();
  //   auto uptr = getCTFromDataset(opendata);
  //   opendata->Release();
  //   std::print("initial: {}\n", vecpair);
    // auto exptd = transformInPlace(*(uptr->get()), vecpair);
  //   std::print("converted: {}\n", vecpair);
  // }
  
  // OGRSpatialReference dstSRS(*rawDstSRS);
  // dstSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Easting, Northing] 
  //
  // // src being the input coordinates from website, WGS 84 (EPSG:4326) -> is why 
  // constexpr int WGS_84_EPGS_CODE = 4326;
  // //ew yea. dont bother heaping it
  // // UniqueSRS srcSRS(static_cast<OGRSpatialReference*>(OSRNewSpatialReference(nullptr)));
  // // errorcheck
  // OGRSpatialReference srcSRS;
  // if (srcSRS.importFromEPSG(WGS_84_EPGS_CODE) != OGRERR_NONE) {
  //   return std::unexpected("Failed to import EPSG:4326 (check PROJ_DATA/PROJ_LIB path)");
  // }
  // srcSRS.importFromEPSG(WGS_84_EPGS_CODE);
  // stacks go outta scope but still return the uniqueprt for safety :)
  // srcSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Lon, Lat]
  // UniqueCT ct(OGRCreateCoordinateTransformation(&srcSRS, &dstSRS));
  // getCTFromDataset(const GDALDataset &ds)   
  tests::runAllTests();



  // a(HLS::Blue)<<"1"<<"2"<<"3"<<HLS::NIR_Narrow<<"agee";
  // std::print("load demo: {}\n", a);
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
