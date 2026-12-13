#!/usr/bin/env python3
"""Offline, deterministic generation after npm ci. No dependency at app runtime."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
FONTS = (
    ("meshcore_hero_52", "d-din/D-DIN-Bold.ttf", 52),
    ("meshcore_brand_20", "d-din/D-DIN-Bold.ttf", 20),
    ("meshcore_mono_11", "liberation/LiberationMono-Regular.ttf", 11),
    ("meshcore_mono_15", "liberation/LiberationMono-Regular.ttf", 15),
    ("meshcore_mono_9", "liberation/LiberationMono-Regular.ttf", 9),
    ("meshcore_value_35", "liberation/LiberationSans-Bold.ttf", 35),
    ("meshcore_display_32", "oxanium/Oxanium-SemiBold.ttf", 32),
    ("meshcore_display_24", "oxanium/Oxanium-SemiBold.ttf", 24),
    ("meshcore_text_24", "rajdhani/Rajdhani-Regular.ttf", 24),
    ("meshcore_menu_22", "rajdhani/Rajdhani-Medium.ttf", 22),
    ("meshcore_menu_14", "rajdhani/Rajdhani-Medium.ttf", 14),
)
HASHES = {
    "d-din/OFL.txt": "59e505e11e6da3ac3020eb6b4163f4d0382524183db660bf52a08234c764b2e5",
    "d-din/D-DIN-Bold.ttf": "69cc46d24509802693a2a5f6e1b18bcad65f8baf5fd3c08b9bd364beb2a8bdd5",
    "d-din/FONTLOG.txt": "e1e2e114db6aed0269e7f907bc0b2bd0da18c05b6339a8f712d3645d5d7e043f",
    "liberation/LiberationMono-Regular.ttf": "47ed5b5fcfe6b3c9228937b05de9c769f5fa55b777d539af0f65172f0a24c90b",
    "liberation/LiberationSans-Bold.ttf": "769673c4355020b1e28a14c366a152da410ab6b16239fe883ebc35b73624835b",
    "liberation/OFL.txt": "93fed46019c38bbe566b479d22148e2e8a1e85ada614accb0211c37b2c61c19b",
    "oxanium/Oxanium-SemiBold.ttf": "e2d77ec4ee67b0152166adf5d6393360550a012c2066e0d4589053e14a733cdc",
    "oxanium/OFL.txt": "fe17c0f2581d71b4e1ea7e636e7f4877c29223e11bb1dd1a871e8c3f2a86336b",
    "rajdhani/Rajdhani-Regular.ttf": "6e1fc228a8318251a6e569502ec57bac1e4656c582f92f59ccecc4688e039b98",
    "rajdhani/Rajdhani-Medium.ttf": "12ff7dcfe4c206e3875ac53b1762eab57de6a2fa7f5a86c26b97b88d6591eac2",
    "rajdhani/OFL.txt": "f62ef357d3a1c3d27edd35a6e1ba350e8a8d13499797964eeadefbf0b3b15d1f",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare without updating resources")
    args = parser.parse_args()
    for name, expected in HASHES.items():
        actual = hashlib.sha256((ROOT / "assets/fonts" / name).read_bytes()).hexdigest()
        if actual != expected:
            raise SystemExit(f"Source checksum mismatch: {name}")
    charset = (HERE / "charset.txt").read_text(encoding="utf-8").rstrip("\n")
    if not unicodedata.is_normalized("NFC", charset):
        raise SystemExit("charset.txt must be NFC")
    converter = HERE / "node_modules/lv_font_conv/lv_font_conv.js"
    package = json.loads((converter.parent / "package.json").read_text())
    if package["version"] != "1.5.3":
        raise SystemExit("Run npm ci in tools/fonts to install lv_font_conv 1.5.3")
    for name, source, size in FONTS:
        target = ROOT / "src/ui/fonts" / f"{name}.c"
        extra_font = []
        symbols = charset
        if source.startswith("d-din/"):
            symbols = charset.replace("−", "")
            extra_font = ["--font", "assets/fonts/liberation/LiberationSans-Bold.ttf", "--symbols", "−"]
        with tempfile.TemporaryDirectory(prefix="meshcore-font-") as temp:
            output = Path(temp) / target.name
            # Relative paths and output basename keep the embedded command stable.
            subprocess.run([
                "node", str(converter), "--font", f"assets/fonts/{source}",
                "--size", str(size), "--bpp", "4", "--format", "lvgl",
                "--range", "0x20-0x7E", "--symbols", symbols, *extra_font,
                "--no-compress", "--no-prefilter", "--lv-include", "lvgl/lvgl.h",
                "--lv-font-name", name, "--output", str(output),
            ], cwd=ROOT, check=True)
            text = output.read_text(encoding="utf-8").replace(str(output), target.name)
        # Converter 1.5.3 predates LVGL 9.3's static bitmap flag. All data here is
        # const and uncompressed. Adapt generated output, never third-party code.
        anchor = "    .dsc = &font_dsc,"
        if text.count(anchor) != 1:
            raise SystemExit("Unexpected converter output; review LVGL adaptation")
        text = text.replace(anchor, "    .static_bitmap = 1, /* LVGL 10: const uncompressed bitmaps */\n" + anchor)
        credit = ("Copyright (C) 2017 Datto Inc.; minus glyph: Copyright (c) 2010 Google Corporation, (c) 2012 Red Hat, Inc." if source.startswith("d-din/") else
                  "Copyright (c) 2010 Google Corporation; Copyright (c) 2012 Red Hat, Inc." if source.startswith("liberation/") else
                  "Copyright 2019 The Oxanium Project Authors" if source.startswith("oxanium/")
                  else "Copyright (c) 2014, Indian Type Foundry")
        notice = (f"/* Generated by tools/fonts/generate.py; do not edit.\n"
                  f" * {credit}. SIL Open Font License 1.1.\n"
                  f" * Source and full license: assets/fonts/{source.split('/')[0]}/\n */\n")
        if source.startswith("d-din/"):
            notice += "/* U+2212 from Liberation Sans Bold; source and OFL: assets/fonts/liberation/. */\n"
        text = notice + text.rstrip() + "\n"
        if args.check:
            if target.read_text(encoding="utf-8") != text:
                raise SystemExit(f"Generated resource differs: {target.relative_to(ROOT)}")
        else:
            target.write_text(text, encoding="utf-8")
        print(f"{target.relative_to(ROOT)}: {len(text.encode('utf-8'))} source bytes")


if __name__ == "__main__":
    main()
