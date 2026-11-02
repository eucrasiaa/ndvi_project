import numpy as np
from osgeo import gdal
from sklearn.cluster import KMeans
import sys

def run_ml_segmentation(input_tiff_path, output_tiff_path, clusters=4):
    print(f"Loading matrix array from: {input_tiff_path}")
    
    # 1. Open your generated analytical data asset
    ds = gdal.Open(input_tiff_path, gdal.GA_ReadOnly)
    band = ds.GetRasterBand(1)
    matrix = band.ReadAsArray()
    
    # Clean up empty/no-data values (NaNs) so they don't break the model
    mask = np.isnan(matrix) | (matrix == -9999)
    valid_data = matrix[~mask].reshape(-1, 1)
    
    print(f"Executing KMeans Unsupervised Clustering Model across {clusters} target classes...")
    # 2. Fit your machine learning classifier model
    kmeans = KMeans(n_clusters=clusters, random_state=42, n_init=10)
    labels = kmeans.fit_predict(valid_data)
    
    # Reconstruct your flat output array back into your original image shape
    output_matrix = np.zeros(matrix.shape, dtype=np.int16)
    output_matrix[~mask] = labels + 1 # Assign group classes (1, 2, 3, 4)
    output_matrix[mask] = 0           # Zero out background data
    
    print(f"Writing segmented classifications into analytical raster map: {output_tiff_path}")
    # 3. Save the machine learning output as an indexed GIS file
    driver = gdal.GetDriverByName("GTiff")
    out_ds = driver.Create(output_tiff_path, ds.RasterXSize, ds.RasterYSize, 1, gdal.GDT_Int16)
    out_ds.SetGeoTransform(ds.GetGeoTransform())
    out_ds.SetSpatialRef(ds.GetSpatialRef())
    
    out_band = out_ds.GetRasterBand(1)
    out_band.WriteArray(output_matrix)
    out_band.SetNoDataValue(0)
    
    out_band.FlushCache()
    del out_ds, ds
    print("Machine learning calculation complete.")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python ml_classify.py <input.tif> <output.tif>")
        sys.exit(1)
    run_ml_segmentation(sys.argv[1], sys.argv[2])
