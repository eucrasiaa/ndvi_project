#!/usr/bin/env python3
"""
check_access.py - find out WHY reading NASA HLS files fails. Prints no secrets.

    python check_access.py urls.txt

Step 1 tests plain HTTP with your credentials. Step 2 tries the same file through GDAL
with several settings and reports which combination works.
"""
import logging
import os
import sys
from pathlib import Path

import requests

import phenology_ml as pm


class Capture(logging.Handler):
    def __init__(self):
        super().__init__(logging.DEBUG)
        self.lines = []

    def emit(self, record):
        self.lines.append(record.getMessage())


def scrub(text):
    token = os.environ.get("EARTHDATA_TOKEN")
    return text.replace(token, "<token>") if token else text


def main():
    bases = pm.read_url_list(sys.argv[1] if len(sys.argv) > 1 else "urls.txt")
    sensor = pm.parse_granule(bases[0])[0]
    path = pm.band_paths(bases[0], sensor)["red"]
    url = path.replace("/vsicurl/", "")
    token = os.environ.get("EARTHDATA_TOKEN")
    home = Path.home()
    print("EARTHDATA_TOKEN set in this terminal:", bool(token))
    for name in (".netrc", "_netrc"):
        print(f"{home / name} exists:", (home / name).exists())
    print("testing:", url.rsplit("/", 1)[-1])

    headers = {"Range": "bytes=0-3"}
    if token:
        headers["Authorization"] = f"Bearer {token}"
    r = requests.get(url, headers=headers, timeout=60)
    ok = r.content[:4] in (b"II*\x00", b"MM\x00*")
    print(f"\n[1] plain HTTP: status {r.status_code}, TIFF returned: {ok}")
    if not ok:
        print("    credentials were rejected; fix the token / .netrc first")
        return

    import rasterio
    variants = {
        "A  current loader settings": {},
        "B  GET only (no HEAD probes)": {"CPL_VSIL_CURL_USE_HEAD": "NO"},
        "C  B + no cookie jar": {"CPL_VSIL_CURL_USE_HEAD": "NO", "GDAL_HTTP_COOKIEFILE": "",
                                 "GDAL_HTTP_COOKIEJAR": ""},
        "D  B + no bearer header (needs .netrc)": {"CPL_VSIL_CURL_USE_HEAD": "NO",
                                                   "GDAL_HTTP_HEADERS": ""},
        "E  B + no extension filter": {"CPL_VSIL_CURL_USE_HEAD": "NO",
                                       "CPL_VSIL_CURL_ALLOWED_EXTENSIONS": ""},
    }
    print("\n[2] same file through GDAL:")
    logger = logging.getLogger("rasterio")
    logger.setLevel(logging.DEBUG)
    winners = []
    for name, change in variants.items():
        opts = pm.earthdata_options()
        opts.update(change)
        opts = {k: v for k, v in opts.items() if v != ""}
        cap = Capture()
        logger.addHandler(cap)
        try:
            with rasterio.Env(CPL_DEBUG="ON", **opts):
                with rasterio.open(path) as src:
                    print(f"  {name}: OK ({src.width}x{src.height}, {src.crs})")
                    winners.append(name)
        except Exception as e:
            print(f"  {name}: FAILED - {scrub(str(e))[:90]}")
            hints = [scrub(l) for l in cap.lines
                     if any(k in l for k in ("HTTP", "response", "VSICURL", "curl", "CURL", "redirect"))]
            for l in hints[-4:]:
                print("      gdal:", l[:160])
        finally:
            logger.removeHandler(cap)
    print("\nWorking variants:", winners or "none")


if __name__ == "__main__":
    main()