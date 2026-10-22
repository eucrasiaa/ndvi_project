"""
Run from the ml/ folder:   python -m unittest discover -s tests -v
(no pytest needed; the end-to-end test needs numpy, scipy, scikit-learn, matplotlib)
"""
import sys
import tempfile
import types
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import phenology_ml as pm  # noqa: E402


class TestIndicesAndMasks(unittest.TestCase):
    def test_nd_values_and_nan(self):
        a = np.array([0.5, 0.0, 0.2], np.float32)
        b = np.array([0.1, 0.0, 0.2], np.float32)
        out = pm.nd(a, b)
        self.assertAlmostEqual(float(out[0]), (0.5 - 0.1) / 0.6, places=5)
        self.assertTrue(np.isnan(out[1]))          # 0/0 -> NaN, not inf
        self.assertAlmostEqual(float(out[2]), 0.0, places=6)

    def test_fmask_bits(self):
        f = np.array([0b00000000,   # clear
                      0b00000010,   # cloud
                      0b00000001,   # cirrus
                      0b00000100,   # adjacent to cloud/shadow
                      0b00001000,   # cloud shadow
                      0b00010000,   # snow/ice
                      0b00100000,   # water (usable)
                      0b11000000,   # high aerosol
                      0b01000000],  # low aerosol (usable)
                     np.uint8)
        bad = pm.fmask_bad(f)
        self.assertEqual(bad.tolist(),
                         [False, True, True, True, True, True, False, True, False])


class TestGranuleNaming(unittest.TestCase):
    def test_parse(self):
        base = "/vsicurl/https://x/HLSS30.020/HLS.S30.T18STJ.2022153T155831.v2.0/HLS.S30.T18STJ.2022153T155831.v2.0."
        self.assertEqual(pm.parse_granule(base), ("S30", "T18STJ", 2022, 153))
        with self.assertRaises(ValueError):
            pm.parse_granule("not_a_granule")

    def test_band_mapping_per_sensor(self):
        s = pm.band_paths("HLS.S30.T18STJ.2022153T155831.v2.0", "S30")
        l = pm.band_paths("HLS.L30.T18STJ.2022153T155831.v2.0.", "L30")  # trailing dot ok
        self.assertTrue(s["nir"].endswith(".B8A.tif"))
        self.assertTrue(s["swir"].endswith(".B11.tif"))
        self.assertTrue(l["nir"].endswith(".B05.tif"))
        self.assertTrue(l["swir"].endswith(".B06.tif"))
        self.assertTrue(l["fmask"].endswith(".v2.0.Fmask.tif"))

    def test_remote_gets_vsicurl_prefix(self):
        p = pm.band_paths("https://h/HLS.S30.T18STJ.2022153T155831.v2.0", "S30")
        self.assertTrue(p["red"].startswith("/vsicurl/https://h/"))


class TestPhenometrics(unittest.TestCase):
    def test_sos_eos_near_truth(self):
        grid = np.arange(0, 365, 5, dtype=float)
        curve = pm.dlogistic(grid, 0.2, 0.8, 120, 0.12, 280, 0.12)[None, :]
        r = pm.phenometrics(curve, grid, pm.Config())
        self.assertLessEqual(abs(r["sos"][0] - 120), 5)
        self.assertLessEqual(abs(r["eos"][0] - 280), 5)
        self.assertAlmostEqual(float(r["amp"][0]), 0.6, delta=0.01)


class TestTrend(unittest.TestCase):
    def test_declining_sos(self):
        t = pm.trend([2019, 2020, 2021, 2022, 2023], [120, 118, 115, 114, 110])
        self.assertAlmostEqual(t["slope_per_year"], -2.5, places=6)
        self.assertLess(t["p_value"], 0.05)


class TestEndToEnd(unittest.TestCase):
    def test_synthetic_recovers_zones(self):
        ndvi, ndwi, days, truth = pm.make_synthetic(h=40, w=40, seed=1)
        with tempfile.TemporaryDirectory() as d:
            report, img, summary = pm.run_pipeline(ndvi, ndwi, days, pm.Config(), Path(d), truth=truth)
            for f in ("report.json", "zone_summary.csv", "zone_map.png",
                      "zone_curves.png", "k_selection.png", "pixel_curves.png"):
                self.assertTrue((Path(d) / f).exists(), f)
        self.assertGreater(report["ari_vs_synthetic_truth"], 0.9)
        self.assertEqual(report["k_shape"], 3)


class TestLoaderGlueWithFakeRasterio(unittest.TestCase):
    """Exercises load_hls_stack's masking/windowing/skip logic with a stub rasterio
    (real rasterio is not required). It does NOT prove that NASA access works."""

    def setUp(self):
        H, W = 10, 12
        base = "HLS.S30.T18STJ.2022%03dT155831.v2.0"
        self.files = {}
        for doy, cloudy in ((100, False), (110, True)):
            b = base % doy
            for role, val in (("B04", 1000), ("B8A", 3000), ("B03", 800), ("B11", 2000)):
                self.files[f"{b}.{role}.tif"] = np.full((H, W), val, np.int16)
            fm = np.zeros((H, W), np.uint8)
            if cloudy:
                fm[:] = 0b10
            self.files[f"{b}.Fmask.tif"] = fm
        self.bases = [base % 100, base % 110, base % 120]   # 120 has no files -> skipped
        files = self.files

        class Window:
            def __init__(s, c, r, w, h):
                s.col_off, s.row_off, s.width, s.height = c, r, w, h
            def intersection(s, o):
                return s

        class Src:
            def __init__(s, path):
                if path not in files:
                    raise RuntimeError("HTTP 404")
                s.a, s.crs, s.transform = files[path], "EPSG:32618", None
                s.height, s.width = s.a.shape
                s.profile = {"driver": "GTiff"}
            def __enter__(s): return s
            def __exit__(s, *a): return False
            def window_transform(s, w): return "T"
            def read(s, i, window=None):
                if window is None:
                    return s.a
                r, c = int(window.row_off), int(window.col_off)
                return s.a[r:r + int(window.height), c:c + int(window.width)]

        rio = types.ModuleType("rasterio")
        rio.open = Src
        rio.Env = lambda **k: _Ctx()
        warp = types.ModuleType("rasterio.warp")
        warp.transform_bounds = lambda crs_a, crs_b, l, b, r, t: (l, b, r, t)
        wins = types.ModuleType("rasterio.windows")
        wins.Window = Window
        wins.from_bounds = lambda l, b, r, t, transform=None: Window(2, 1, 5, 4)
        self._saved = {k: sys.modules.get(k) for k in ("rasterio", "rasterio.warp", "rasterio.windows")}
        sys.modules.update({"rasterio": rio, "rasterio.warp": warp, "rasterio.windows": wins})

    def tearDown(self):
        for k, v in self._saved.items():
            if v is None:
                sys.modules.pop(k, None)
            else:
                sys.modules[k] = v

    def test_window_mask_and_skip(self):
        ndvi, ndwi, days, profile = pm.load_hls_stack(self.bases, bbox=(0, 0, 1, 1), year=2022)
        self.assertEqual(ndvi.shape, (2, 4, 5))             # window applied, bad granule skipped
        self.assertTrue(np.allclose(ndvi[0], 0.5))          # (0.3-0.1)/(0.3+0.1)
        self.assertTrue(np.allclose(ndwi[0], 0.2))          # (0.3-0.2)/(0.3+0.2)
        self.assertTrue(np.isnan(ndvi[1]).all())            # cloudy granule masked
        self.assertEqual(days.tolist(), [99.0, 109.0])
        self.assertEqual((profile["width"], profile["height"]), (5, 4))

    def test_multi_year_requires_year(self):
        with self.assertRaises(ValueError):
            pm.load_hls_stack(["HLS.S30.T18STJ.2021100T155831.v2.0",
                               "HLS.S30.T18STJ.2022100T155831.v2.0"])


class _Ctx:
    def __enter__(self): return self
    def __exit__(self, *a): return False


if __name__ == "__main__":
    unittest.main()
