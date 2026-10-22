#!/usr/bin/env python3
"""
find_granules.py - list HLS granules covering a bbox and write a urls.txt for phenology_ml.py

    pip install earthaccess
    python find_granules.py --bbox -76.718186 39.249106 -76.701128 39.267683 \
                            --start 2022-01-01 --end 2022-12-31 --out urls.txt

Needs NASA Earthdata credentials (~/.netrc or the environment; see README.md).
A bbox can touch more than one MGRS tile. The tile with the most granules is kept
(override with --tile T18SUJ), because phenology_ml.py uses one tile per run.
"""
import argparse
import re
from collections import Counter

_BASE = re.compile(r"^(.*HLS\.(?:S30|L30)\.(T\w{5})\.\d{7}T\d{6}\.v2\.0)\.")


def links_to_bases(links):
    """Download links -> sorted unique {granule_base: tile}."""
    found = {}
    for link in links:
        m = _BASE.match(link)
        if m:
            found[m.group(1)] = m.group(2)
    return dict(sorted(found.items()))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bbox", nargs=4, type=float, required=True,
                    metavar=("MINLON", "MINLAT", "MAXLON", "MAXLAT"))
    ap.add_argument("--start", required=True, help="YYYY-MM-DD")
    ap.add_argument("--end", required=True, help="YYYY-MM-DD")
    ap.add_argument("--tile", help="keep only this MGRS tile, e.g. T18SUJ")
    ap.add_argument("--out", default="urls.txt")
    a = ap.parse_args()

    import earthaccess
    earthaccess.login()
    links = []
    for short_name in ("HLSS30", "HLSL30"):           # Sentinel-2 and Landsat products
        results = earthaccess.search_data(short_name=short_name, bounding_box=tuple(a.bbox),
                                          temporal=(a.start, a.end))
        print(f"{short_name}: {len(results)} granules")
        for result in results:
            links.extend(result.data_links())

    bases = links_to_bases(links)
    if not bases:
        raise SystemExit("no granules found")
    counts = Counter(bases.values())
    print("granules per tile:", dict(counts))
    tile = a.tile or counts.most_common(1)[0][0]
    keep = [b for b, t in bases.items() if t == tile]
    with open(a.out, "w") as f:
        f.write("\n".join(keep) + "\n")
    print(f"wrote {len(keep)} granules for tile {tile} to {a.out}")


if __name__ == "__main__":
    main()
