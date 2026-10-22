#!/usr/bin/env python3
"""
phenology_ml.py - ML service prototype for Satellite Land Surface Phenology.

Pipeline (one growing season / one year per run):
  1. Read HLS granules (windowed to a lon/lat bbox) -> NDVI + NDWI stacks (T, H, W),
     cloud-masked with Fmask
  2. Per-pixel time series: regularize onto a fixed grid, then Savitzky-Golay smooth
  3. Phenometrics: start / peak / end of season, amplitude, season integral
  4. Features: (a) z-normalized curve shape (NDVI + weighted NDWI) -> PCA
               (b) phenometrics + NDWI summary
  5. Cluster with k-means, pick k by silhouette; check stability across seeds
  6. Spatial majority filter -> zone map
  7. Per-zone summary + double-logistic fit to each zone's mean curve
  8. Multi-year trend helper (Theil-Sen slope + Kendall tau / Mann-Kendall)

Run without any data to see it work end to end:
    python phenology_ml.py --synthetic --out out_demo/

Run on real HLS data (one granule base URL/path per line, see examples/urls.example.txt):
    python phenology_ml.py --urls urls.txt --bbox -76.718186 39.249106 -76.701128 39.267683 \\
                           --year 2022 --out out_real/
Authentication for NASA's servers is read from ~/.netrc or the EARTHDATA_TOKEN
environment variable. Never put a token in the source code. See README.md.

Dependencies: numpy scipy scikit-learn matplotlib
Optional:     rasterio (real data + GeoTIFF output), tslearn (DTW comparison)
"""
from __future__ import annotations

import argparse
import csv
import json
import os
import re
import tempfile
from dataclasses import dataclass, asdict
from pathlib import Path

import numpy as np
from scipy.ndimage import uniform_filter
from scipy.optimize import curve_fit
from scipy.signal import savgol_filter
from scipy.stats import kendalltau, theilslopes
from sklearn.cluster import KMeans, MiniBatchKMeans
from sklearn.decomposition import PCA
from sklearn.metrics import (adjusted_rand_score, davies_bouldin_score,
                             silhouette_score)
from sklearn.preprocessing import StandardScaler

_trapz = getattr(np, "trapezoid", None) or np.trapz


# --------------------------------------------------------------------------- #
# Config
# --------------------------------------------------------------------------- #
@dataclass
class Config:
    step_days: int = 5            # regular time grid spacing
    min_valid_obs: int = 8        # pixels with fewer clear observations are dropped
    savgol_window: int = 7        # in grid steps (odd)
    savgol_poly: int = 2
    amp_threshold: float = 0.5    # fraction of amplitude that defines SOS / EOS
    min_amplitude: float = 0.10   # below this a pixel has no clear season
    ndwi_weight: float = 0.5      # weight of NDWI curve in the shape features
    pca_components: int = 5
    k_min: int = 2
    k_max: int = 8
    seeds: tuple = (0, 1, 2, 3, 4)
    spatial_filter_size: int = 3  # majority-filter window (pixels)
    silhouette_sample: int = 5000
    pixel_area_ha: float = 0.09   # 30 m HLS pixel = 900 m^2 = 0.09 ha
    primary: str = "shape"        # "shape" or "metrics": which clustering is the zone map


# --------------------------------------------------------------------------- #
# 1. Data loading + indices
# --------------------------------------------------------------------------- #
def nd(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """Normalized difference (a - b) / (a + b), NaN where undefined."""
    with np.errstate(divide="ignore", invalid="ignore"):
        out = (a - b) / (a + b)
    out[~np.isfinite(out)] = np.nan
    return out.astype(np.float32)


def compute_indices(red, nir, green, swir):
    """
    NDVI = (NIR - Red) / (NIR + Red)
    NDWI = (NIR - SWIR) / (NIR + SWIR)   (Gao 1996, vegetation water content)
    Open-water NDWI (McFeeters) would be (Green - NIR) / (Green + NIR).
    """
    return nd(nir, red), nd(nir, swir)


def fmask_bad(fmask: np.ndarray, mask_snow=True, mask_high_aerosol=True) -> np.ndarray:
    """
    HLS v2 Fmask bits: 0 cirrus, 1 cloud, 2 adjacent to cloud/shadow,
    3 cloud shadow, 4 snow/ice, 5 water, 6-7 aerosol level (3 = high).
    Returns True where the observation should NOT be used.
    """
    f = fmask.astype(np.uint8)
    bad = (f & 0b00001111) != 0
    if mask_snow:
        bad |= (f & 0b00010000) != 0
    if mask_high_aerosol:
        bad |= ((f >> 6) & 3) == 3
    return bad


HLS_BANDS = {
    # sensor : {role: band name in the file name}
    "S30": {"red": "B04", "nir": "B8A", "green": "B03", "swir": "B11"},  # Sentinel-2
    "L30": {"red": "B04", "nir": "B05", "green": "B03", "swir": "B06"},  # Landsat 8/9
}
_GRANULE = re.compile(r"HLS\.(S30|L30)\.(T\w{5})\.(\d{4})(\d{3})T\d{6}\.v2\.0")


def parse_granule(base: str):
    """'.../HLS.S30.T18STJ.2022153T155831.v2.0' -> ('S30', 'T18STJ', 2022, 153 [day of year])."""
    m = _GRANULE.search(base)
    if not m:
        raise ValueError(f"not an HLS v2.0 granule id: {base!r}")
    sensor, tile, year, doy = m.groups()
    return sensor, tile, int(year), int(doy)


def band_paths(base: str, sensor: str) -> dict:
    """
    Granule base (with or without trailing '.', with or without /vsicurl/) -> file
    path per role. Remote https URLs get the /vsicurl/ prefix added automatically.
    """
    base = base.strip().rstrip(".")
    if base.startswith("http"):
        base = "/vsicurl/" + base
    paths = {role: f"{base}.{name}.tif" for role, name in HLS_BANDS[sensor].items()}
    paths["fmask"] = f"{base}.Fmask.tif"
    return paths


def read_url_list(path: str) -> list:
    """One granule base per line; blank lines and # comments are ignored."""
    with open(path) as f:
        return [ln.strip() for ln in f if ln.strip() and not ln.lstrip().startswith("#")]


def earthdata_options() -> dict:
    """
    GDAL settings for NASA Earthdata. Credentials come from ~/.netrc (machine
    urs.earthdata.nasa.gov) and/or the EARTHDATA_TOKEN environment variable.
    CPL_VSIL_CURL_USE_HEAD=NO: NASA redirects to pre-signed storage URLs that only
    accept GET, so GDAL must not probe files with HEAD requests.
    """
    cookies = os.path.join(tempfile.gettempdir(), "hls_cookies.txt")
    opts = {"GDAL_HTTP_COOKIEFILE": cookies, "GDAL_HTTP_COOKIEJAR": cookies,
            "GDAL_HTTP_NETRC": "YES", "GDAL_DISABLE_READDIR_ON_OPEN": "EMPTY_DIR",
            "CPL_VSIL_CURL_ALLOWED_EXTENSIONS": ".tif",
            "CPL_VSIL_CURL_USE_HEAD": "NO"}
    token = os.environ.get("EARTHDATA_TOKEN")
    if token:
        opts["GDAL_HTTP_HEADERS"] = f"Authorization: Bearer {token}"
    return opts


def earthdata_env():
    import rasterio
    return rasterio.Env(**earthdata_options())


def load_hls_stack(bases, bbox=None, year=None):
    """
    bases : list of HLS granule bases (same MGRS tile, e.g. T18STJ)
    bbox  : (min_lon, min_lat, max_lon, max_lat) in WGS84. Only this window is read,
            which is what makes /vsicurl/ practical. None = whole 3660x3660 tile (slow).
    year  : keep only granules from this year (the pipeline models one season per run)

    HLS reflectance: int16, scale 0.0001, fill -9999. All granules of one tile share
    the same 30 m grid, so one pixel window works for every date and both sensors.

    Returns ndvi (T,H,W), ndwi (T,H,W), days (T,) = day of year - 1, rasterio profile.
    """
    import rasterio
    from rasterio.warp import transform_bounds
    from rasterio.windows import Window, from_bounds

    granules = sorted((y, doy, sensor, tile, b)
                      for b in bases for sensor, tile, y, doy in [parse_granule(b)]
                      if year is None or y == year)
    if not granules:
        raise ValueError("no granules left after filtering")
    if len({g[3] for g in granules}) > 1:
        raise ValueError(f"granules span several tiles: {sorted({g[3] for g in granules})}")
    if len({g[0] for g in granules}) > 1:
        raise ValueError("granules span several years; pass year= (one season per run)")

    ndvi, ndwi, days, errors = [], [], [], []
    window = profile = shape = None
    with earthdata_env():
        for y, doy, sensor, tile, base in granules:
            try:
                arrs = {}
                for role, path in band_paths(base, sensor).items():
                    with rasterio.open(path) as src:
                        if window is None and bbox is not None:
                            left, bottom, right, top = transform_bounds("EPSG:4326", src.crs, *bbox)
                            w = from_bounds(left, bottom, right, top, transform=src.transform)
                            window = Window(int(np.floor(w.col_off)), int(np.floor(w.row_off)),
                                            int(np.ceil(w.width)), int(np.ceil(w.height))
                                            ).intersection(Window(0, 0, src.width, src.height))
                        if profile is None:
                            profile = src.profile.copy()
                            if window is not None:
                                profile.update(width=int(window.width), height=int(window.height),
                                               transform=src.window_transform(window))
                        arrs[role] = src.read(1, window=window)
                if shape is None:
                    shape = arrs["red"].shape
                if any(a.shape != shape for a in arrs.values()):
                    raise ValueError(f"band shapes differ from {shape}")
                refl = {}
                for role in ("red", "nir", "green", "swir"):
                    a = arrs[role].astype(np.float32)
                    a[arrs[role] == -9999] = np.nan
                    refl[role] = a * 0.0001
                v, wtr = compute_indices(**refl)
                bad = fmask_bad(arrs["fmask"])
                v[bad] = np.nan
                wtr[bad] = np.nan
                ndvi.append(v)
                ndwi.append(wtr)
                days.append(doy - 1)
            except Exception as e:  # keep going; one bad granule should not kill the run
                errors.append(f"{base}: {e}")
                print(f"  skipped {base.rsplit('/', 1)[-1]}: {e}")
                if not ndvi and len(errors) >= 3:      # nothing works: stop, don't spam
                    break
    if not ndvi:
        raise RuntimeError("could not read any granule. First error: " + errors[0])
    print(f"read {len(ndvi)} of {len(granules)} granules")
    return np.stack(ndvi), np.stack(ndwi), np.array(days, float), profile


# --------------------------------------------------------------------------- #
# Synthetic data (demo + sanity check with known ground truth)
# --------------------------------------------------------------------------- #
def dlogistic(t, vmin, vmax, s, ms, a, ma):
    """Double logistic (Elmore et al.): green-up at s (rate ms), senescence at a (rate ma)."""
    return vmin + (vmax - vmin) * (1 / (1 + np.exp(-ms * (t - s)))
                                   + 1 / (1 + np.exp(ma * (t - a))) - 1)


def make_synthetic(h=80, w=80, seed=0):
    """3 zones with different seasonal timing, noisy, ~40% of dates cloudy."""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w]
    truth = np.zeros((h, w), int)                       # 0: background
    truth[:, w // 2:] = 1                               # 1: right half, later green-up
    truth[((yy - h * 0.35) ** 2 + (xx - w * 0.25) ** 2) < (h * 0.2) ** 2] = 2  # 2: early, long season
    params = {  # vmin, vmax, start, rate, end, rate
        0: (0.25, 0.80, 120, 0.12, 280, 0.10),
        1: (0.20, 0.70, 160, 0.10, 260, 0.12),
        2: (0.30, 0.85, 85, 0.10, 310, 0.08),
    }
    days = np.sort(rng.choice(np.arange(0, 365), 120, replace=False)).astype(float)
    ndvi = np.empty((len(days), h, w), np.float32)
    for z, p in params.items():
        m = truth == z
        n = m.sum()
        jit = rng.normal(0, 4, n)                       # per-pixel timing jitter (days)
        curves = np.stack([dlogistic(days, p[0], p[1], p[2] + j, p[3], p[4] + j, p[5])
                           for j in jit], 1)
        ndvi[:, m] = curves
    ndvi += rng.normal(0, 0.03, ndvi.shape).astype(np.float32)
    ndwi = (0.6 * ndvi - 0.1 + rng.normal(0, 0.03, ndvi.shape)).astype(np.float32)
    cloudy = rng.random(len(days)) < 0.35               # whole-scene clouds
    ndvi[cloudy] = np.nan
    ndwi[cloudy] = np.nan
    speck = rng.random(ndvi.shape) < 0.05               # scattered bad pixels
    ndvi[speck] = np.nan
    ndwi[speck] = np.nan
    return ndvi, ndwi, days, truth


# --------------------------------------------------------------------------- #
# 2. Time series: regularize + smooth
# --------------------------------------------------------------------------- #
def regularize(stack: np.ndarray, days: np.ndarray, cfg: Config):
    """
    Linear interpolation of each pixel's clear observations onto a regular grid.
    Returns series (N, G) with NaN rows for dropped pixels, the grid, and a
    boolean keep-mask (N,). N = H*W. (Per-pixel loop: ~tens of seconds per 1M px.)
    """
    T, H, W = stack.shape
    X = stack.reshape(T, -1).T
    grid = np.arange(np.floor(days.min()), days.max() + 1, cfg.step_days)
    keep = np.isfinite(X).sum(1) >= cfg.min_valid_obs
    out = np.full((X.shape[0], len(grid)), np.nan, np.float32)
    for i in np.flatnonzero(keep):
        ok = np.isfinite(X[i])
        out[i] = np.interp(grid, days[ok], X[i, ok])
    return out, grid, keep


def smooth(series: np.ndarray, cfg: Config) -> np.ndarray:
    w = min(cfg.savgol_window, len(series[0]) - (1 - len(series[0]) % 2))
    w = w if w % 2 == 1 else w - 1
    return savgol_filter(series, window_length=w, polyorder=cfg.savgol_poly, axis=1)


# --------------------------------------------------------------------------- #
# 3. Phenometrics
# --------------------------------------------------------------------------- #
def phenometrics(X: np.ndarray, grid: np.ndarray, cfg: Config) -> dict:
    """
    X: (n, G) smoothed NDVI. Threshold method:
      SOS = first time the rising curve reaches vmin + thr * amplitude
      POS = time of maximum
      EOS = last time the falling curve is still above that level
    Resolution is the grid step (cfg.step_days).
    """
    n, G = X.shape
    vmin, vmax = X.min(1), X.max(1)
    amp = vmax - vmin
    peak = X.argmax(1)
    above = X >= (vmin + cfg.amp_threshold * amp)[:, None]
    idx = np.arange(G)[None, :]
    sos = (above & (idx <= peak[:, None])).argmax(1)
    eos = G - 1 - (above & (idx >= peak[:, None]))[:, ::-1].argmax(1)
    return {
        "sos": grid[sos], "pos": grid[peak], "eos": grid[eos],
        "length": grid[eos] - grid[sos], "amp": amp, "vmin": vmin, "vmax": vmax,
        "integral": _trapz(X - vmin[:, None], grid, axis=1),
    }


# --------------------------------------------------------------------------- #
# 4. Features
# --------------------------------------------------------------------------- #
def zscore_rows(X):
    return (X - X.mean(1, keepdims=True)) / (X.std(1, keepdims=True) + 1e-6)


def shape_features(ndvi_s, ndwi_s, cfg: Config):
    """Curve shape (amplitude removed) of NDVI + weighted NDWI, reduced with PCA."""
    F = np.hstack([zscore_rows(ndvi_s), cfg.ndwi_weight * zscore_rows(ndwi_s)])
    pca = PCA(n_components=min(cfg.pca_components, F.shape[1]), random_state=0)
    Z = pca.fit_transform(F)
    return Z, pca.explained_variance_ratio_


def metric_features(pm: dict, ndwi_s):
    M = np.column_stack([pm["sos"], pm["pos"], pm["eos"], pm["amp"],
                         pm["integral"], ndwi_s.mean(1), ndwi_s.max(1) - ndwi_s.min(1)])
    return StandardScaler().fit_transform(M)


# --------------------------------------------------------------------------- #
# 5. Clustering
# --------------------------------------------------------------------------- #
def _kmeans(k, seed, n):
    if n > 200_000:
        return MiniBatchKMeans(k, n_init=5, random_state=seed, batch_size=8192)
    return KMeans(k, n_init=10, random_state=seed)


def cluster(Z: np.ndarray, cfg: Config):
    """Pick k by silhouette (on a subsample), then report stability across seeds."""
    n = len(Z)
    rng = np.random.default_rng(0)
    sub = rng.choice(n, min(n, cfg.silhouette_sample), replace=False)
    scores = {}
    for k in range(cfg.k_min, cfg.k_max + 1):
        lab = _kmeans(k, cfg.seeds[0], n).fit_predict(Z)
        if len(np.unique(lab[sub])) < 2:
            continue
        scores[k] = {"silhouette": float(silhouette_score(Z[sub], lab[sub])),
                     "davies_bouldin": float(davies_bouldin_score(Z, lab))}
    best_k = max(scores, key=lambda k: scores[k]["silhouette"])
    runs = [_kmeans(best_k, s, n).fit_predict(Z) for s in cfg.seeds]
    stability = float(np.mean([adjusted_rand_score(runs[0], r) for r in runs[1:]])) \
        if len(runs) > 1 else float("nan")
    return runs[0], best_k, scores, stability


def majority_filter(label_img: np.ndarray, size: int) -> np.ndarray:
    """Replace each pixel by the most common label in its size x size window (-1 = invalid)."""
    ks = [k for k in np.unique(label_img) if k >= 0]
    votes = np.stack([uniform_filter((label_img == k).astype(np.float32),
                                     size=size, mode="nearest") for k in ks])
    out = np.array(ks)[votes.argmax(0)]
    out[label_img < 0] = -1
    return out


def dtw_compare(ndvi_s, labels, k, n_sub=1500, seed=0):
    """Optional: DTW k-means on a subsample, ARI vs the Euclidean k-means labels."""
    try:
        from tslearn.clustering import TimeSeriesKMeans
    except ImportError:
        return None
    rng = np.random.default_rng(seed)
    sub = rng.choice(len(ndvi_s), min(n_sub, len(ndvi_s)), replace=False)
    km = TimeSeriesKMeans(n_clusters=k, metric="dtw", max_iter=10, random_state=seed)
    dlab = km.fit_predict(zscore_rows(ndvi_s[sub])[:, :, None])
    return float(adjusted_rand_score(labels[sub], dlab))


# --------------------------------------------------------------------------- #
# 7. Per-zone summary + double-logistic fit
# --------------------------------------------------------------------------- #
def fit_double_logistic(grid, curve):
    """Fit to a zone's MEAN curve (cheap: one fit per zone, not per pixel)."""
    p0 = [curve.min(), curve.max(), grid[curve.argmax()] - 60, 0.1, grid[curve.argmax()] + 60, 0.1]
    lo = [-0.5, 0.0, grid[0], 0.01, grid[0], 0.01]
    hi = [1.0, 1.5, grid[-1], 1.0, grid[-1], 1.0]
    try:
        p, _ = curve_fit(dlogistic, grid, curve, p0=p0, bounds=(lo, hi), maxfev=20000)
        rmse = float(np.sqrt(np.mean((dlogistic(grid, *p) - curve) ** 2)))
        return {"vmin": p[0], "vmax": p[1], "green_up_day": p[2], "green_up_rate": p[3],
                "senescence_day": p[4], "senescence_rate": p[5], "rmse": rmse}
    except RuntimeError:
        return None


def zone_summary(labels_valid, ndvi_s, ndwi_s, pm, grid, cfg: Config):
    rows = []
    for k in sorted(np.unique(labels_valid)):
        m = labels_valid == k
        mean_curve = ndvi_s[m].mean(0)
        row = {"zone": int(k), "pixels": int(m.sum()),
               "area_ha": float(m.sum() * cfg.pixel_area_ha)}
        for key in ("sos", "pos", "eos", "length", "amp", "integral"):
            row[f"{key}_mean"] = float(pm[key][m].mean())
            row[f"{key}_std"] = float(pm[key][m].std())
        row["ndwi_mean"] = float(ndwi_s[m].mean())
        row["double_logistic"] = fit_double_logistic(grid, mean_curve)
        row["_mean_curve"] = mean_curve
        rows.append(row)
    return rows


# --------------------------------------------------------------------------- #
# 8. Multi-year change
# --------------------------------------------------------------------------- #
def trend(years, values):
    """
    Trend of a zone metric (e.g. SOS in days) over years.
    Theil-Sen slope (robust) + Kendall tau, which is the Mann-Kendall test
    statistic when tested against time.
    """
    years, values = np.asarray(years, float), np.asarray(values, float)
    slope, intercept, lo, hi = theilslopes(values, years)
    tau, p = kendalltau(years, values)
    return {"slope_per_year": float(slope), "slope_ci95": [float(lo), float(hi)],
            "kendall_tau": float(tau), "p_value": float(p)}


# --------------------------------------------------------------------------- #
# Orchestration
# --------------------------------------------------------------------------- #
def run_pipeline(ndvi, ndwi, days, cfg: Config, outdir: Path, profile=None, truth=None):
    outdir.mkdir(parents=True, exist_ok=True)
    T, H, W = ndvi.shape
    print(f"[1] stack: {T} dates, {H}x{W} px, "
          f"{100 * np.isnan(ndvi).mean():.0f}% of samples masked")

    v_reg, grid, keep_v = regularize(ndvi, days, cfg)
    w_reg, _, keep_w = regularize(ndwi, days, cfg)
    keep = keep_v & keep_w
    ndvi_s = smooth(v_reg[keep], cfg)
    ndwi_s = smooth(w_reg[keep], cfg)
    pm = phenometrics(ndvi_s, grid, cfg)

    clear = pm["amp"] >= cfg.min_amplitude          # drop pixels with no clear season
    idx_keep = np.flatnonzero(keep)
    idx_use = idx_keep[clear]
    ndvi_s, ndwi_s = ndvi_s[clear], ndwi_s[clear]
    pm = {k: v[clear] for k, v in pm.items()}
    print(f"[2] usable pixels: {len(idx_use)} / {H * W}")

    Zs, evr = shape_features(ndvi_s, ndwi_s, cfg)
    Zm = metric_features(pm, ndwi_s)
    lab_s, k_s, sc_s, stab_s = cluster(Zs, cfg)
    lab_m, k_m, sc_m, stab_m = cluster(Zm, cfg)
    print(f"[3] shape clustering   k={k_s} silhouette={sc_s[k_s]['silhouette']:.3f} "
          f"seed-stability ARI={stab_s:.3f}")
    print(f"    metric clustering  k={k_m} silhouette={sc_m[k_m]['silhouette']:.3f} "
          f"seed-stability ARI={stab_m:.3f}")
    agree = float(adjusted_rand_score(lab_s, lab_m))
    print(f"    agreement shape vs metrics ARI={agree:.3f}")

    primary = lab_s if cfg.primary == "shape" else lab_m
    k_primary = k_s if cfg.primary == "shape" else k_m
    img = np.full(H * W, -1, int)
    img[idx_use] = primary
    img = majority_filter(img.reshape(H, W), cfg.spatial_filter_size)
    final = img.reshape(-1)[idx_use]

    summary = zone_summary(final, ndvi_s, ndwi_s, pm, grid, cfg)
    for z in summary:
        print(f"    zone {z['zone']}: {z['pixels']:5d} px  SOS {z['sos_mean']:.0f}  "
              f"POS {z['pos_mean']:.0f}  EOS {z['eos_mean']:.0f}  amp {z['amp_mean']:.2f}")

    report = {"config": asdict(cfg), "k_shape": k_s, "k_metrics": k_m,
              "k_scores_shape": sc_s, "k_scores_metrics": sc_m,
              "stability_ari_shape": stab_s, "stability_ari_metrics": stab_m,
              "agreement_ari_shape_vs_metrics": agree,
              "pca_explained_variance": evr.tolist(),
              "dtw_vs_kmeans_ari": dtw_compare(ndvi_s, primary, k_primary),
              "zones": [{k: v for k, v in z.items() if k != "_mean_curve"} for z in summary]}
    if truth is not None:
        report["ari_vs_synthetic_truth"] = float(
            adjusted_rand_score(truth.reshape(-1)[idx_use], final))
        print(f"[4] ARI vs synthetic ground truth = {report['ari_vs_synthetic_truth']:.3f}")
    (outdir / "report.json").write_text(json.dumps(report, indent=2, default=float))
    with open(outdir / "zone_summary.csv", "w", newline="") as f:
        cols = [c for c in summary[0] if c not in ("_mean_curve", "double_logistic")]
        wr = csv.DictWriter(f, fieldnames=cols)
        wr.writeheader()
        for z in summary:
            wr.writerow({c: z[c] for c in cols})

    make_figures(outdir, img, summary, grid, sc_s, k_s, ndvi_s, final, cfg)
    if profile is not None:
        write_geotiff(outdir / "zones.tif", img, profile)
    print(f"outputs written to {outdir}/")
    return report, img, summary


# --------------------------------------------------------------------------- #
# Outputs
# --------------------------------------------------------------------------- #
def write_geotiff(path, img, profile):
    import rasterio
    prof = profile.copy()
    prof.update(count=1, dtype="int16", nodata=-1, compress="deflate")
    with rasterio.open(path, "w", **prof) as dst:
        dst.write(img.astype("int16"), 1)


def make_figures(outdir, img, summary, grid, scores, best_k, ndvi_s, final, cfg):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    cmap = plt.get_cmap("tab10")
    zones = [z["zone"] for z in summary]

    # zone map
    fig, ax = plt.subplots(figsize=(5, 5))
    rgb = np.ones(img.shape + (3,)) * 0.85
    for z in zones:
        rgb[img == z] = cmap(z % 10)[:3]
    ax.imshow(rgb)
    ax.set_title("Zones (seasonal-shape clusters)")
    ax.axis("off")
    ax.legend(handles=[plt.Line2D([], [], marker="s", ls="", color=cmap(z % 10),
                                  label=f"zone {z}") for z in zones],
              loc="upper left", bbox_to_anchor=(1, 1), frameon=False)
    fig.savefig(outdir / "zone_map.png", dpi=200, bbox_inches="tight")
    plt.close(fig)

    # mean curves with SOS / POS / EOS markers
    fig, ax = plt.subplots(figsize=(7, 4))
    for z in summary:
        c = cmap(z["zone"] % 10)
        ax.plot(grid, z["_mean_curve"], color=c, lw=2, label=f"zone {z['zone']} (n={z['pixels']})")
        for key, mk in (("sos_mean", "^"), ("pos_mean", "o"), ("eos_mean", "v")):
            y = np.interp(z[key], grid, z["_mean_curve"])
            ax.plot(z[key], y, mk, color=c, ms=8, mec="k")
    ax.set_xlabel("Day of year")
    ax.set_ylabel("NDVI")
    ax.set_title("Zone mean curves (^ start, o peak, v end of season)")
    ax.legend(frameon=False)
    fig.savefig(outdir / "zone_curves.png", dpi=200, bbox_inches="tight")
    plt.close(fig)

    # model selection
    ks = sorted(scores)
    fig, ax1 = plt.subplots(figsize=(5, 3.5))
    ax1.plot(ks, [scores[k]["silhouette"] for k in ks], "o-", color="tab:blue")
    ax1.set_xlabel("k")
    ax1.set_ylabel("Silhouette (higher better)", color="tab:blue")
    ax2 = ax1.twinx()
    ax2.plot(ks, [scores[k]["davies_bouldin"] for k in ks], "s--", color="tab:red")
    ax2.set_ylabel("Davies-Bouldin (lower better)", color="tab:red")
    ax1.axvline(best_k, color="gray", ls=":")
    ax1.set_title(f"Choosing k (picked {best_k})")
    fig.savefig(outdir / "k_selection.png", dpi=200, bbox_inches="tight")
    plt.close(fig)

    # spread of raw curves per zone (shows why clusters are meaningful)
    fig, ax = plt.subplots(figsize=(7, 4))
    rng = np.random.default_rng(0)
    for z in zones:
        members = np.flatnonzero(final == z)
        for i in rng.choice(members, min(40, len(members)), replace=False):
            ax.plot(grid, ndvi_s[i], color=cmap(z % 10), alpha=0.15, lw=0.8)
    ax.set_xlabel("Day of year")
    ax.set_ylabel("NDVI")
    ax.set_title("Individual pixel curves, colored by zone")
    fig.savefig(outdir / "pixel_curves.png", dpi=200, bbox_inches="tight")
    plt.close(fig)


# --------------------------------------------------------------------------- #
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--synthetic", action="store_true", help="use generated data with known zones")
    src.add_argument("--urls", help="text file with one HLS granule base (URL or path) per line")
    ap.add_argument("--bbox", nargs=4, type=float, metavar=("MINLON", "MINLAT", "MAXLON", "MAXLAT"),
                    help="WGS84 window to read (strongly recommended with remote data)")
    ap.add_argument("--year", type=int, help="only use granules from this year")
    ap.add_argument("--out", default="out", help="output directory")
    ap.add_argument("--primary", choices=["shape", "metrics"], default="shape")
    ap.add_argument("--kmax", type=int, default=8)
    a = ap.parse_args()

    cfg = Config(primary=a.primary, k_max=a.kmax)
    if a.synthetic:
        ndvi, ndwi, days, truth = make_synthetic()
        run_pipeline(ndvi, ndwi, days, cfg, Path(a.out), truth=truth)
    else:
        ndvi, ndwi, days, profile = load_hls_stack(read_url_list(a.urls), a.bbox, a.year)
        run_pipeline(ndvi, ndwi, days, cfg, Path(a.out), profile=profile)


if __name__ == "__main__":
    main()
