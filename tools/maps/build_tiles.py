#!/usr/bin/env python3
"""Offline map tiles for CORE5 (Tab5 microSD and simulator), from
OpenStreetMap data in the CORE5 tactical dark style with hill shading.

Runs on a computer with Internet access, once per area:

    pip install playwright pillow && playwright install chromium
    python3 tools/maps/build_tiles.py --around 44.4985,0.1660 --radius-km 25 \\
        --zoom 8-14 --out sdcard/core5/maps --png assets/reference/tiles

Each 256 x 256 slippy-map tile becomes <out>/<z>/<x>/<y>.bin (RGB565, see
tile_codec.py) and, with --png, <png>/<z>/<x>/<y>.png for the HTML mockup.
Copy <out> to /core5/maps on the microSD card (FAT32 or exFAT).

The rendering is MapLibre GL JS in a headless Chromium: vector tiles from
OpenFreeMap (OpenMapTiles schema, no key) and terrain from the AWS Terrain
Tiles (terrarium). Big areas: prefer a self-hosted source (--source-url) to
spare the public servers. Data (c) OpenStreetMap contributors, ODbL: keep
the attribution shown with the map (the firmware does).
"""
import argparse
import asyncio
import json
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import tile_codec  # noqa: E402

SIDE = 256
META = 4        # tiles per side of one rendering
MARGIN = 128    # px rendered around it, so labels are not cut at its edge
MAPLIBRE = "https://unpkg.com/maplibre-gl@4.7.1/dist/maplibre-gl.js"


def lonlat_to_tile(lon, lat, z):
    n = 2 ** z
    lat = max(min(lat, 85.0511287798), -85.0511287798)
    x = (lon + 180.0) / 360.0 * n
    s = math.sin(math.radians(lat))
    y = (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * n
    return x, y


def pixel_to_lonlat(px, py, z):
    size = SIDE * 2 ** z
    lon = px / size * 360.0 - 180.0
    lat = math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * py / size))))
    return lon, lat


def area(args):
    if args.bbox:
        w, s, e, n = (float(v) for v in args.bbox.split(","))
    else:
        lat, lon = (float(v) for v in args.around.split(","))
        dlat = args.radius_km / 111.32
        dlon = args.radius_km / (111.32 * math.cos(math.radians(lat)))
        w, s, e, n = lon - dlon, lat - dlat, lon + dlon, lat + dlat
    if not (-180 <= w < e <= 180 and -85 <= s < n <= 85):
        raise SystemExit("bad area: west,south,east,north in degrees")
    return w, s, e, n


def tile_ranges(bbox, zooms):
    w, s, e, n = bbox
    for z in zooms:
        x0, y0 = lonlat_to_tile(w, n, z)
        x1, y1 = lonlat_to_tile(e, s, z)
        yield z, range(int(x0), int(x1) + 1), range(int(y0), int(y1) + 1)


def zoom_list(text):
    a, _, b = text.partition("-")
    lo, hi = int(a), int(b or a)
    if not 2 <= lo <= hi <= 17:
        raise SystemExit("zoom: 2..17, e.g. 8-14")
    return list(range(lo, hi + 1))


PAGE = """<!doctype html><html><head><meta charset="utf-8">
<style>html,body{margin:0;background:#07070d}#map{width:%(px)dpx;height:%(px)dpx}</style>
<script src="%(maplibre)s"></script></head><body><div id="map"></div><script>
window.core5 = new maplibregl.Map({container: 'map', style: %(style)s, interactive: false,
  attributionControl: false, fadeDuration: 0, pixelRatio: 1, center: [0, 0], zoom: 1});
window.core5ready = () => new Promise(done => {
  const check = () => core5.loaded() && core5.areTilesLoaded() ? done(true) : core5.once('idle', check);
  check();
});
</script></body></html>"""


async def render(args, bbox, zooms):
    from PIL import Image
    from playwright.async_api import async_playwright

    style = json.loads(Path(args.style).read_text(encoding="utf-8"))
    if args.source_url:
        style["sources"]["openmaptiles"]["url"] = args.source_url
    px = META * SIDE + 2 * MARGIN
    out, png = Path(args.out), Path(args.png) if args.png else None
    async with async_playwright() as p:
        browser = await p.chromium.launch(args=["--use-gl=angle", "--use-angle=swiftshader"])
        page = await browser.new_page(viewport={"width": px, "height": px}, device_scale_factor=1)
        await page.set_content(PAGE % {"px": px, "maplibre": args.maplibre, "style": json.dumps(style)})
        await page.wait_for_function("window.core5 !== undefined", timeout=60000)
        done = 0
        for z, xs, ys in tile_ranges(bbox, zooms):
            for mx in range(xs.start - xs.start % META, xs.stop, META):
                for my in range(ys.start - ys.start % META, ys.stop, META):
                    wanted = [(x, y) for x in range(mx, mx + META) for y in range(my, my + META)
                              if x in xs and y in ys and (args.force or not (out / str(z) / str(x) / f"{y}.bin").exists())]
                    if not wanted:
                        continue
                    cx, cy = (mx + META / 2) * SIDE, (my + META / 2) * SIDE
                    lon, lat = pixel_to_lonlat(cx, cy, z)
                    # MapLibre counts zoom with 512 px tiles: one level less.
                    await page.evaluate(f"core5.jumpTo({{center: [{lon}, {lat}], zoom: {z - 1}}})")
                    await page.evaluate("core5ready()")
                    shot = Path(args.tmp) / "core5_meta.png"
                    await page.screenshot(path=str(shot), clip={"x": 0, "y": 0, "width": px, "height": px})
                    meta = Image.open(shot).convert("RGB")
                    for x, y in wanted:
                        left, top = MARGIN + (x - mx) * SIDE, MARGIN + (y - my) * SIDE
                        tile = meta.crop((left, top, left + SIDE, top + SIDE))
                        target = out / str(z) / str(x) / f"{y}.bin"
                        target.parent.mkdir(parents=True, exist_ok=True)
                        target.write_bytes(tile_codec.encode(tile, dither=not args.no_dither))
                        if png:
                            p_target = png / str(z) / str(x) / f"{y}.png"
                            p_target.parent.mkdir(parents=True, exist_ok=True)
                            tile.save(p_target, optimize=True)
                        done += 1
                    print(f"\rzoom {z}: {done} tiles", end="", flush=True)
        print()
        await browser.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    where = parser.add_mutually_exclusive_group(required=True)
    where.add_argument("--bbox", help="west,south,east,north in degrees")
    where.add_argument("--around", help="lat,lon of the centre (with --radius-km)")
    parser.add_argument("--radius-km", type=float, default=20.0)
    parser.add_argument("--zoom", default="8-14", help="zoom levels, e.g. 8-14 (max 17)")
    parser.add_argument("--out", default="sdcard/core5/maps", help="folder of the .bin tiles")
    parser.add_argument("--png", help="also write PNG tiles there (HTML mockup)")
    parser.add_argument("--style", default=str(HERE / "core5_dark_style.json"))
    parser.add_argument("--source-url", help="TileJSON of a self-hosted OpenMapTiles source")
    parser.add_argument("--maplibre", default=MAPLIBRE)
    parser.add_argument("--tmp", default="/tmp")
    parser.add_argument("--force", action="store_true", help="redo tiles already there")
    parser.add_argument("--no-dither", action="store_true")
    parser.add_argument("--dry-run", action="store_true", help="count the tiles and the size, render nothing")
    args = parser.parse_args()
    bbox, zooms = area(args), zoom_list(args.zoom)
    total = sum(len(xs) * len(ys) for _, xs, ys in tile_ranges(bbox, zooms))
    print(f"area {bbox[0]:.4f},{bbox[1]:.4f} -> {bbox[2]:.4f},{bbox[3]:.4f}, zoom {zooms[0]}-{zooms[-1]}: "
          f"{total} tiles, {total * (12 + SIDE * SIDE * 2) / 1e6:.0f} MB on the card")
    if args.dry_run:
        return
    asyncio.run(render(args, bbox, zooms))


if __name__ == "__main__":
    main()
