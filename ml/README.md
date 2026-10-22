# ML: seasonal-pattern clustering for HLS time series

Turns a stack of cloud-masked NDVI/NDWI GeoTIFF windows (NASA HLS) into "zones" of
pixels with similar seasonal behavior, plus per-zone start / peak / end of season.

```
python -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
python -m unittest discover -s tests -v            # 10 tests, ~3 s, no network
python phenology_ml.py --synthetic --out out_demo  # full demo, no data needed
```

Outputs in the `--out` folder:
`zone_summary.csv`, `report.json` (metrics, stability, per-zone
double-logistic fits) and, for real data, `zones.tif` (georeferenced zone IDs).
Example figures from the synthetic run are in `docs/`.

## Real HLS data

1. Make a text file of granule bases (see `examples/urls.example.txt`). Use ONE
   MGRS tile and ONE year per run. Granule search (CMR / `earthaccess`) is done by the
   web/Go side, which passes date range + bbox.
2. Authenticate to NASA Earthdata (free account), **never in source code**:
   - `~/.netrc`:  `machine urs.earthdata.nasa.gov login <user> password <pass>`  (`chmod 600`), and/or
   - `export EARTHDATA_TOKEN=<token from urs.earthdata.nasa.gov -> Generate Token>`
3. Run, with the bbox as `MINLON MINLAT MAXLON MAXLAT`:

```
python phenology_ml.py --urls urls.txt --year 2022 \
    --bbox -76.718186 39.249106 -76.701128 39.267683 --out out_real
```

Only the bbox window of each file is downloaded. Granules that fail to open are
skipped with a message. If every granule fails, the first error is shown
(401/403 = authentication, 404 = wrong URL).

## What the pipeline does
NDVI = (NIR-Red)/(NIR+Red); NDWI = (NIR-SWIR)/(NIR+SWIR) -> mask with Fmask (cloud, cirrus,
adjacent, shadow, snow, high aerosol) -> interpolate to a 5-day grid -> Savitzky-Golay
smoothing -> phenometrics (50%-of-amplitude threshold) -> two feature sets (curve shape via
PCA; phenometrics) -> k-means, k by silhouette -> 3x3 majority filter -> zone summary.

## Known limits
- One season per run; multi-year change uses `trend()` on per-year zone metrics (not wired to the CLI yet).
- Peak date is unreliable on flat-topped curves; prefer start/end of season.
- Cluster IDs are arbitrary between runs.
- No real ground truth yet (USA-NPN / NEON planned). Validated only on synthetic zones.
- The rasterio/NASA path is covered by a stub test only; run it once on a small bbox before relying on it.
