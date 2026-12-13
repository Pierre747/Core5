#!/usr/bin/env python3
"""Packs your own raster tiles for the CORE5 microSD card (docs/MAPS.md).

Input: an MBTiles file (raster, PNG or JPEG) or a folder <z>/<x>/<y>.<ext>
(XYZ numbering; --tms for TMS folders). Output, under the card root:

    core5/maps/custom/<name>/<z>/<x>/<y>.<png|jpg|bin>
    core5/maps/custom/<name>/layer.json

Every tile is checked: 256 x 256, readable. Files the Tab5 cannot decode
are rewritten: interlaced PNG -> plain PNG, progressive JPEG -> baseline.
--format bin writes the first CORE5 format (RGB565, tools/maps/tile_codec.py).
Writes go to <file>.part then are renamed, as on the Tab5.

Only pack tiles you are allowed to keep offline: the licence and the
attribution go into layer.json and are shown by the map.

    python3 core5_pack.py region.mbtiles /media/SD --name relief-gascogne \\
        --title "Relief Gascogne" --attribution "© OpenStreetMap contributors" --license ODbL
    python3 core5_pack.py --selftest
"""
import argparse
import io
import json
import math
import os
import re
import sqlite3
import sys
import tempfile

try:
    from PIL import Image
except ImportError:  # pragma: no cover
    sys.exit("Pillow is needed: pip install Pillow")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tile_codec  # noqa: E402

SIDE = 256
MAX_ZOOM = 19


def tiles_from_mbtiles(path):
    """(z, x, y_xyz, bytes) from a raster MBTiles (TMS rows), and its metadata."""
    db = sqlite3.connect(f"file:{path}?mode=ro", uri=True)
    meta = {k: v for k, v in db.execute("SELECT name, value FROM metadata")}
    fmt = meta.get("format", "png").lower()
    if fmt not in ("png", "jpg", "jpeg"):
        raise SystemExit(f"{path}: format '{fmt}' is not a raster PNG/JPEG MBTiles (vector tiles are not supported)")
    def gen():
        for z, x, y, data in db.execute("SELECT zoom_level, tile_column, tile_row, tile_data FROM tiles"):
            yield z, x, (1 << z) - 1 - y, bytes(data)
    return gen(), meta


def tiles_from_folder(root, tms):
    pattern = re.compile(r"^(\d+)$")
    for zd in sorted(os.listdir(root)):
        if not pattern.match(zd) or not os.path.isdir(os.path.join(root, zd)):
            continue
        z = int(zd)
        for xd in os.listdir(os.path.join(root, zd)):
            if not pattern.match(xd):
                continue
            for name in os.listdir(os.path.join(root, zd, xd)):
                stem, _, ext = name.partition(".")
                if not stem.isdigit() or ext.lower() not in ("png", "jpg", "jpeg"):
                    continue
                y = int(stem)
                if tms:
                    y = (1 << z) - 1 - y
                with open(os.path.join(root, zd, xd, name), "rb") as f:
                    yield z, int(xd), y, f.read()


def prepare(data, out_format):
    """Bytes the Tab5 decodes, in out_format ('png', 'jpg', 'bin')."""
    image = Image.open(io.BytesIO(data))
    image.load()
    if image.size != (SIDE, SIDE):
        raise ValueError(f"tile of {image.size[0]}x{image.size[1]}, {SIDE}x{SIDE} needed")
    if out_format == "bin":
        return tile_codec.encode(image)
    if out_format == "png":
        if image.format == "PNG" and not image.info.get("interlace"):
            return data  # as it is
        buf = io.BytesIO()
        image.save(buf, "PNG", optimize=True)
        return buf.getvalue()
    if image.format == "JPEG" and not image.info.get("progressive") and not image.info.get("progression"):
        return data
    buf = io.BytesIO()
    image.convert("RGB").save(buf, "JPEG", quality=88, progressive=False)
    return buf.getvalue()


def write_atomic(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    part = path + ".part"
    with open(part, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    os.replace(part, path)


def tile_bounds(z, x, y):
    n = 1 << z
    west, east = x / n * 360 - 180, (x + 1) / n * 360 - 180
    north = math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * y / n))))
    south = math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * (y + 1) / n))))
    return west, south, east, north


def pack(source, card, name, title, attribution, licence, out_format, tms=False, minzoom=None, maxzoom=None):
    if not re.match(r"^[a-z0-9][a-z0-9_-]{0,30}$", name):
        raise SystemExit("--name: lower-case letters, digits, '-' or '_', 31 characters at most")
    if not attribution:
        raise SystemExit("--attribution is required: the map shows it with the tiles")
    meta = {}
    if os.path.isfile(source):
        tiles, meta = tiles_from_mbtiles(source)
    else:
        tiles = tiles_from_folder(source, tms)
    if out_format == "auto":
        out_format = "jpg" if meta.get("format", "png").lower() in ("jpg", "jpeg") else "png"
    dest = os.path.join(card, "core5", "maps", "custom", name)
    ext = {"png": "png", "jpg": "jpg", "bin": "bin"}[out_format]
    count, refused, zooms = 0, 0, set()
    bounds = [180.0, 90.0, -180.0, -90.0]
    for z, x, y, data in tiles:
        if z > MAX_ZOOM or (minzoom is not None and z < minzoom) or (maxzoom is not None and z > maxzoom):
            continue
        try:
            out = prepare(data, out_format)
        except Exception as error:  # noqa: BLE001 - any unreadable tile is refused
            refused += 1
            print(f"refused {z}/{x}/{y}: {error}", file=sys.stderr)
            continue
        write_atomic(os.path.join(dest, str(z), str(x), f"{y}.{ext}"), out)
        count += 1
        zooms.add(z)
        w, s, e, n = tile_bounds(z, x, y)
        bounds = [min(bounds[0], w), min(bounds[1], s), max(bounds[2], e), max(bounds[3], n)]
    if count == 0:
        raise SystemExit("no tile packed")
    layer = {
        "name": title or meta.get("name") or name,
        "provider": "custom",
        "format": ext,
        "projection": "EPSG:3857",
        "minzoom": min(zooms),
        "maxzoom": max(zooms),
        "bounds": [round(v, 6) for v in bounds],
        "attribution": attribution,
        "license": licence or "licence non précisée",
    }
    write_atomic(os.path.join(dest, "layer.json"), (json.dumps(layer, ensure_ascii=False, indent=2) + "\n").encode())
    print(f"{count} tiles in {dest} (zooms {min(zooms)}-{max(zooms)}), {refused} refused")
    return count, refused, layer


def selftest():
    with tempfile.TemporaryDirectory() as tmp:
        mb = os.path.join(tmp, "t.mbtiles")
        db = sqlite3.connect(mb)
        db.execute("CREATE TABLE metadata (name TEXT, value TEXT)")
        db.execute("CREATE TABLE tiles (zoom_level INT, tile_column INT, tile_row INT, tile_data BLOB)")
        db.executemany("INSERT INTO metadata VALUES (?, ?)", [("name", "Test"), ("format", "png")])
        def png(colour, interlace=False):
            buf = io.BytesIO()
            Image.new("RGB", (SIDE, SIDE), colour).save(buf, "PNG", interlace=interlace)
            return buf.getvalue()
        db.execute("INSERT INTO tiles VALUES (1, 1, 1, ?)", (png((10, 20, 30)),))      # TMS row 1 = XYZ y 0
        db.execute("INSERT INTO tiles VALUES (2, 2, 1, ?)", (png((40, 50, 60), True),))  # interlaced: rewritten
        small = io.BytesIO()
        Image.new("RGB", (128, 128)).save(small, "PNG")
        db.execute("INSERT INTO tiles VALUES (2, 3, 1, ?)", (small.getvalue(),))      # wrong size: refused
        db.commit()
        db.close()
        card = os.path.join(tmp, "sd")
        count, refused, layer = pack(mb, card, "test-map", "Carte test", "© Test", "CC-BY 4.0", "auto")
        assert (count, refused) == (2, 1), (count, refused)
        root = os.path.join(card, "core5", "maps", "custom", "test-map")
        assert os.path.isfile(os.path.join(root, "1", "1", "0.png"))
        again = Image.open(os.path.join(root, "2", "2", "2.png"))
        assert not again.info.get("interlace")
        assert layer["minzoom"] == 1 and layer["maxzoom"] == 2 and layer["projection"] == "EPSG:3857"
        assert json.load(open(os.path.join(root, "layer.json"), encoding="utf-8"))["attribution"] == "© Test"
        # Progressive JPEG folder -> baseline.
        folder = os.path.join(tmp, "xyz", "3", "4")
        os.makedirs(folder)
        Image.new("RGB", (SIDE, SIDE), (90, 10, 10)).save(os.path.join(folder, "2.jpg"), "JPEG", progressive=True)
        count, _, layer = pack(os.path.join(tmp, "xyz"), card, "photo", "", "© Photo", "", "jpg")
        out = Image.open(os.path.join(card, "core5", "maps", "custom", "photo", "3", "4", "2.jpg"))
        assert count == 1 and not out.info.get("progressive") and layer["format"] == "jpg"
        count, _, _ = pack(os.path.join(tmp, "xyz"), card, "photo-bin", "", "© Photo", "", "bin")
        assert os.path.getsize(os.path.join(card, "core5", "maps", "custom", "photo-bin", "3", "4", "2.bin")) == 12 + SIDE * SIDE * 2
    print("core5_pack selftest passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", nargs="?", help="MBTiles file or <z>/<x>/<y> folder")
    parser.add_argument("card", nargs="?", help="root of the microSD card (or a folder copied onto it)")
    parser.add_argument("--name", help="folder name under core5/maps/custom")
    parser.add_argument("--title", default="", help="name shown in Options > Carte")
    parser.add_argument("--attribution", help="attribution required by the source")
    parser.add_argument("--license", default="", help="licence of the tiles")
    parser.add_argument("--format", default="auto", choices=["auto", "png", "jpg", "bin"])
    parser.add_argument("--tms", action="store_true", help="folder rows numbered from the south (TMS)")
    parser.add_argument("--minzoom", type=int)
    parser.add_argument("--maxzoom", type=int)
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args()
    if args.selftest:
        selftest()
        return
    if not args.source or not args.card or not args.name:
        parser.error("source, card and --name are required")
    pack(args.source, args.card, args.name, args.title, args.attribution, args.license, args.format, args.tms,
         args.minzoom, args.maxzoom)


if __name__ == "__main__":
    main()
