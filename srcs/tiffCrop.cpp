#include "tiffCrop.hpp"
#include "tiffTools.hpp"
#include "wtool/wPrintTool.hpp"
// #include <expected>
#include <functional>
#include <gdal.h>
#include <gdal_fwd.h>
#include <gdal_geotransform.h>
#include <gdal_priv.h>
#include <memory>
#include <algorithm>


using UniqueSRS = std::unique_ptr<OGRSpatialReference, tiffTools::SRSDeleter>;
using UniqueCT  = std::unique_ptr<OGRCoordinateTransformation, tiffTools::CTDeleter>;
// #include "wtool/wPrintTool.hpp"




namespace tiffTools{

  // get CoordianteTransform from dataset   (ct = utm zone mapping info )
  // transform input long->lat  vecpair to coordinates inside the dataset  (CTVecPair)
  // (done with that coordiante transform, area of interest) 
  //   geotransform double[6] mapping of points n pixel scaling to the geo dat (pixel info)
  // get GetGeoTransform from dataset 
  //  invert the GeoTransform  ( normally its px -> latlong,  i want latlong->pixel?) or inv basiclaly 
  //  apply geotranform to CTVecPair -> output holdsGeoTransformed
  //
  //
  // holdsGeoTransformed = scale of lat long stuff inside the band! 
  // do the minmax stuff to build  how the indexing into the band as a vector would map out to our goal square 
  // // THAST WHAT WE RETURN!!
  std::expected<pixelWindow, std::string_view> computePixelWindow(const GDALDataset& ds, const VecPair& areaOfInterest){

    #ifdef DEBUG_EXTENDED
    if constexpr (isDbg){
      term::println_color(term::fg::YELLOW, "[DBG] computePixelWindow: Input:\n {:m}\n", areaOfInterest);
    }
    #endif

    //one day...
    // auto outVecs = getCTFromDataset(ds).and_then(
    //     [&areaOfInterest](auto&& ctExptd)-> std::expected<VecPair, std::string_view>{
    //     // if (!ctExptd) { return std::unexpected("dataset lacks spatial reference (incompPixWin)"); }
    //     return transform(*ctExptd, areaOfInterest).and_then(
    //       [](auto&& vecPairExptd)-> std::expected<VecPair, std::string_view>{
    //       // if (!vecPairExptd) {return std::unexpected(vecPairExptd.error()); }
    //       if constexpr (isDbg){
    //         term::println_color(term::fg::YELLOW, "[DBG] computePixelWindow: PostConv:\n {:m}\n", vecPairExptd);
    //       }
    //       return vecPairExptd;
    //       });
    //   });
    VecPair transfemdVecPair;
    {
      auto dsCoordTransfem = getCTFromDataset(ds);
      //validate
      if (!dsCoordTransfem) {return std::unexpected(dsCoordTransfem.error()); };
      auto exptVecPair = transform(**dsCoordTransfem, areaOfInterest);
      // validate 
      if (!exptVecPair) {return std::unexpected(exptVecPair.error()); }
      if constexpr (isDbg){term::println_color(term::fg::YELLOW, "[DBG] computePixelWindow: PostConv:\n {:m}\n", *exptVecPair);}
      transfemdVecPair = std::move(exptVecPair.value());
    }
    // if (!outVecPair) { 
    //   return std::unexpected(outVecPair.error());
    // }
    // coordTransfem->DestroyCT();
   
    
    VecPair AoIConverted;
    {
      //invert is to convert (Easting, Northing) -> (Col, Row)
      // normally GeoTransform is px -> geo, we wanna invert to get geo->px!
      // double invGeoTransforms[6];
      GDALGeoTransform invGeoTransform;
      // double geoTransforms[6];
      GDALGeoTransform dsGeoTranform;
      if (ds.GetGeoTransform(dsGeoTranform) != CE_None) {
        return std::unexpected("Dataset lacks valid geotransform!");
      }
      if constexpr(isDbg){ term::println_color(term::fg::YELLOW, "[DBG] GEOTRANSFORM: {}",dsGeoTranform.ToString());}
        // term::println_color(term::fg::YELLOW, "[DBG] GEOTRANSFORM: {} top left-x  Long\n {} W-E resolution (px width)\n {} row res \n {} top-left y Lat\n {} col rot \n {} N-S resolution (px height)\n" ,geoTransforms[0], geoTransforms[1], geoTransforms[2], geoTransforms[3], geoTransforms[4], geoTransforms[5] );
      
      // if (!GDALInvGeoTransform(geoTransforms, invGeoTransforms)) {
      if(!dsGeoTranform.GetInverse(invGeoTransform)){
        return std::unexpected("GeoTransform is not invertible!!");
      }

      // // geoJson ->(in place)-> projected vertexes -> NOW pixel coordinates  
      // std::vector<double> cols(xEasting.size());
      // std::vector<double> rows(yNorthing.size());
      //  apply over web input coordinates ?
      for (size_t i = 0; i < transfemdVecPair.first.size(); ++i) {
        std::tie(AoIConverted.first[i], AoIConverted.second[i]) = invGeoTransform.Apply(transfemdVecPair.first[i], transfemdVecPair.second[i]);
        // GDALApplyGeoTransform(invGeoTransforms, transfemdVecPair.first[i], transfemdVecPair.second[i], &holdsGeoTransformed.first[i], &holdsGeoTransformed.second[i]);
        // std::print("Point {}: Col = {:.2f}, Row = {:.2f}\n", i, holdsGeoTransformed.first[i], holdsGeoTransformed.second[i]);
      }
    }    



    #ifdef DEBUG_EXTENDED
    if constexpr (isDbg){
      term::println_color(term::fg::YELLOW, "[DBG] computePixelWindow: AoIConverted:\n {:m}\n", AoIConverted);
    }
#endif
    int rasterXSize = ds.GetRasterXSize();
    int rasterYSize = ds.GetRasterYSize();


    auto [rawMinCol, rawMaxCol] = std::ranges::minmax(AoIConverted.first);
    auto [rawMinRow, rawMaxRow] = std::ranges::minmax(AoIConverted.second);
    // auto [rawMinCol, rawMaxCol] = std::ranges::minmax(outVecPair->first);
    // auto [rawMinRow, rawMaxRow] = std::ranges::minmax(outVecPair->second);

    int minCol = std::clamp(static_cast<int>(std::floor(rawMinCol)), 0, rasterXSize);
    int maxCol = std::clamp(static_cast<int>(std::ceil(rawMaxCol)),  0, rasterXSize);
    int minRow = std::clamp(static_cast<int>(std::floor(rawMinRow)), 0, rasterYSize);
    int maxRow = std::clamp(static_cast<int>(std::ceil(rawMaxRow)),  0, rasterYSize);

    int windowWidth  = maxCol - minCol;
    int windowHeight = maxRow - minRow;


    #ifdef DEBUG_EXTENDED
    if constexpr (isDbg){
      term::println_color( term::fg::YELLOW,
          "[DBG] computePixelWindow:\n"
          "  rasterSize: {} x {}\n"
          "  rawCol: [{:.2f}, {:.2f}], rawRow: [{:.2f}, {:.2f}]\n"
          "  clampedCol: [{}, {}], clampedRow: [{}, {}]\n"
          "  window: {} x {}",
          rasterXSize, rasterYSize, rawMinCol, rawMaxCol, rawMinRow, rawMaxRow, minCol, maxCol, minRow, maxRow, windowWidth, windowHeight);

    }
    #endif
    if (windowWidth <= 0 || windowHeight <= 0) {
      return std::unexpected("Area Of Interest does not overlap tile");
    }
    if constexpr (isDbg){
      term::println_color(term::fg::YELLOW, "[DBG] computePixelWindow: window::\n {}\n",pixelWindow{.xOff = minCol, .yOff = minRow, .width = windowWidth, .height = windowHeight});
    }
    // G


    return pixelWindow{
      .xOff = minCol,
        .yOff = minRow, 
        .width = windowWidth,
        .height = windowHeight,
    };

  }

  [[nodiscard]] std::expected<UniqueCT, std::string_view> getCTFromDataset(const GDALDataset& ds){
    const OGRSpatialReference* rawDstSRS = ds.GetSpatialRef();
    if (!rawDstSRS) {
      return std::unexpected("dataset lacks spacial spatial reference");
    }
    // SWAPPED FROM CLONE!! :clone to let us mess with it w/o worries ? ig seems good practice
    // const OGRSpatialReference* rawSpref = b2.dataset->GetSpatialRef();
    // cause i can just copy construct heap allocate?
    OGRSpatialReference dstSRS(*rawDstSRS);
    dstSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Easting, Northing] 

    // src being the input coordinates from website, WGS 84 (EPSG:4326) -> is why 
    constexpr int WGS_84_EPGS_CODE = 4326;
    //ew yea. dont bother heaping it
    // UniqueSRS srcSRS(static_cast<OGRSpatialReference*>(OSRNewSpatialReference(nullptr)));
    // errorcheck
    OGRSpatialReference srcSRS;
    if (srcSRS.importFromEPSG(WGS_84_EPGS_CODE) != OGRERR_NONE) {
      return std::unexpected("Failed to import EPSG:4326 (check PROJ_DATA/PROJ_LIB path)");
    }
    // srcSRS.importFromEPSG(WGS_84_EPGS_CODE);
    // stacks go outta scope but still return the uniqueprt for safety :)
    srcSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Lon, Lat]
    UniqueCT ct(OGRCreateCoordinateTransformation(&srcSRS, &dstSRS));
    if (!ct) {
      return std::unexpected("Failed to create coordinate transformation");
    }
    return ct;
    // return UniqueCT(OGRCreateCoordinateTransformation(srcSRS.get(), dstSRS.get()));
    // return UniqueCT(OGRCreateCoordinateTransformation(srcSRS, &dstSRS));
  }



  // void tmp(){
  //   const OGRSpatialReference * spref = b2.dataset->GetSpatialRef();
  //   std::print("spacial ref: {},  EPGS: {} \n", spref->GetName(), spref->GetEPSGGeogCS());
  //   //
  //   //src being the input coordinates from website, WGS 84 (EPSG:4326) -> is why 
  //   //
  //   constexpr int WGS_84_EPGS_CODE = 4326;
  //   OGRSpatialReference srcSRS;
  //   srcSRS.importFromEPSG(WGS_84_EPGS_CODE);
  //   srcSRS.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Lon, Lat]
  //
  //
  //   const OGRSpatialReference* rawSpref = b2.dataset->GetSpatialRef();
  //   // clone to let us mess with it w/o worries ? ig seems good practice
  //   OGRSpatialReference* dstSRS = rawSpref->Clone();
  //   dstSRS->SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER); // -> ensures [Easting, Northing]
  //   OGRCoordinateTransformation* WGS_84_TO_GEOTIFF_CT = OGRCreateCoordinateTransformation(&srcSRS, dstSRS);
  //   if (!WGS_84_TO_GEOTIFF_CT) {
  //     std::print(stderr,"Transformation failed!\n");
  //     OGRSpatialReference::DestroySpatialReference(dstSRS);
  //     return 1;
  //   }
  //   //demo box data
  //   std::vector<double> xEasting = { -76.666177, -76.666177, -76.611228, -76.611228, -76.666177 };
  //   std::vector<double> yNorthing = {  39.270404,  39.298041,  39.298041,  39.270404,  39.270404 };
  //
  //   if (WGS_84_TO_GEOTIFF_CT->Transform(xEasting.size(), xEasting.data(), yNorthing.data())) {
  //     for (size_t i = 0; i < xEasting.size(); ++i) {
  //       std::print("Point {}: Easting = {:.2f} m, Northing = {:.2f} m\n", i, xEasting[i], yNorthing[i]);
  //     }
  //   }
  //   // TODO review cleanup practices
  //   // Clean up GDAL  
  //   OCTDestroyCoordinateTransformation(WGS_84_TO_GEOTIFF_CT);
  //   OGRSpatialReference::DestroySpatialReference(dstSRS);
  //
  // }



  // RUNS THE  TRNANSFORM! modifes passed one
  std::expected<void, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, std::span<double> x, std::span<double> y){
    if (x.size() != y.size()) {
      return std::unexpected("Coordinate X and Y spans must have the same length");
    }
    if (!ct.Transform(static_cast<int>(x.size()), x.data(), y.data())) {
      return std::unexpected("GDAL coordinate transformation failed :<");
    }
    return {};
  }
  // inlined
  // std::expected<void, std::string_view> transformInPlace(OGRCoordinateTransformation& ct, VecPair& out) {
  //   if (!ct.Transform(out.first.size(), out.first.data(), out.second.data())) {
  //     return std::unexpected("GDAL coordinate transformation failed :<");
  //   }
  //   return {};//  no need to return, its modified in place 
  // }

  // makes a copy here, cause mutates in place!
  std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, const VecPair& pair){
    VecPair copy = pair; 
    // auto voidExpected = transformInPlace(ct, copy);
    // pass along error if recieved,  due to diff expected struct!
    return transformInPlace(ct, copy).transform([&copy]() { return std::move(copy); }); 
  }

  //alt versions
  std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double, 5> x, std::span<const double, 5> y){
    // VecPair out{
    //   .first  = {x[0], x[1], x[2], x[3], x[4]},
    //     .second = {y[0], y[1], y[2], y[3], y[4]}
    // };
    // return transformInPlace(ct, out);
    return transform(ct, VecPair{
        .first  = {x[0], x[1], x[2], x[3], x[4]},
        .second = {y[0], y[1], y[2], y[3], y[4]}
        });
  }

  std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double, 10> xy){
    // return transform(ct, xy.first<5>(), xy.last<5>());
    return transform(ct, xy.first<5>(), xy.last<5>()); // -> to the double span -> to vecpair -> no all moves tho so. cheep
  } 



  std::expected<DynVecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<const double> x, std::span<const double> y){
    if (x.size() != y.size()) {
      return std::unexpected("Coordinate X and Y spans must have the same length");
    }
    DynVecPair out{
      .first  = {x.begin(), x.end()},
        .second = {y.begin(), y.end()}
    };
    return transformInPlace(ct, out).transform([&out]() { return std::move(out); });
  }

  // constexpr std::expected<VecPair, std::string_view> transform(OGRCoordinateTransformation& ct, std::span<double, 5> x, std::span<double,5> y){ 
  //   return transform(ct, VecPair{
  //     .first  = std::to_array<double>({x[0], x[1], x[2], x[3], x[4]}), 
  //       .second = std::to_array<double>({y[0], y[1], y[2], y[3], y[4]})
  //   });
  // skips allocs?

  // std::array<double, 5> first;
  // std::array<double, 5> second;
  // std::ranges::copy(x, first.begin());
  // std::ranges::copy(y, second.begin());
  // return VecPair{first, second};
  // }

  // OGRCoordinateTransformation* WGS_84_TO_GEOTIFF_CT = OGRCreateCoordinateTransformation(&srcSRS, dstSRS);
  //
  // }
}
