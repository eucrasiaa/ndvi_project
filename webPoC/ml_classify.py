import numpy as np
from osgeo import gdal
import sys
import os

# Try to import scikit-learn, fall back to a lightweight NumPy equivalent if missing
try:
    from sklearn.cluster import KMeans
    HAS_SKLEARN = True
except ImportError:
    HAS_SKLEARN = False

def run_ml_segmentation(input_tiff_path, output_tiff_path, clusters=4):
    print(f"Opening data source raster: {input_tiff_path}")
    
    if not os.path.exists(input_tiff_path):
        print(f"Error: Input file {input_tiff_path} does not exist yet. Ensure C++ step runs first.")
        sys.exit(1)
        
    ds = gdal.Open(input_tiff_path, gdal.GA_ReadOnly)
    band = ds.GetRasterBand(1)
    matrix = band.ReadAsArray()
    
    # Handle empty, NaN, or default no-data values safely
    mask = np.isnan(matrix) | (matrix == -9999) | (matrix == 0)
    valid_data = matrix[~mask].reshape(-1, 1)
    
    if len(valid_data) == 0:
        print("Warning: No valid pixel data found in the raster layer to cluster.")
        sys.exit(0)
        
    output_matrix = np.zeros(matrix.shape, dtype=np.int16)
    
    if HAS_SKLEARN:
        print(f"Executing Sklearn KMeans Clustering Unsupervised ML Model ({clusters} zones)...")
        kmeans = KMeans(n_clusters=clusters, random_state=42, n_init=10)
        labels = kmeans.fit_predict(valid_data)
        output_matrix[~mask] = labels + 1
    else:
        print("Sklearn not found in UCRT64 path. Falling back to native mathematical Quantile Quantization...")
        # Fallback math calculation if scikit-learn isn't installed in your MSYS2 environment yet
        quantiles = np.percentile(valid_data, np.linspace(0, 100, clusters + 1))
        labels = np.digitize(valid_data.ravel(), quantiles[1:-1])
        output_matrix[~mask] = labels + 1

    output_matrix[mask] = 0
    
    print(f"Writing machine learning class segmentation map to: {output_tiff_path}")
    driver = gdal.GetDriverByName("GTiff")
    out_ds = driver.Create(output_tiff_path, ds.RasterXSize, ds.RasterYSize, 1, gdal.GDT_Int16)
    
    # Preserve original coordinates mapping projections
    out_ds.SetGeoTransform(ds.GetGeoTransform())
    out_ds.SetSpatialRef(ds.GetSpatialRef())
    
    out_band = out_ds.GetRasterBand(1)
    out_band.WriteArray(output_matrix)
    out_band.SetNoDataValue(0)
    
    out_band.FlushCache()
    del out_ds, ds
    print("Machine learning cluster loop successfully completed!")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python ml_classify.py <input.tif> <output.tif>")
        sys.exit(1)
    run_ml_segmentation(sys.argv[1], sys.argv[2])
