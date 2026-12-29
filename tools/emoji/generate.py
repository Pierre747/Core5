#!/usr/bin/env python3
"""Colour emoji of CORE5, from the Noto Color Emoji font, to
src/ui/emoji/meshcore_emoji_data.c.

0.9.53 (issue #5): every emoji of the font that is one code point
(about 1,400), plus the country flags (two regional indicators, 259),
no longer only the keyboard's list. To fit in the flash, each image is
kept once, packed: a palette of at most 64 colours (B, G, R, A) and its
indexes run-length coded; the Tab5 unpacks an image the first time it
is shown, into the PSRAM (src/ui/meshcore_emoji.c), and makes the other
sizes from it.

  - keyboard emoji (tools/emoji/emoji_list.txt, in page order): kept at
    36 x 36 (the keys); text (24) and small text (16) are made from it;
  - every other emoji and the flags: kept at 24 x 24; small text from it.

Packed image: `colors` palette entries of 4 bytes (B, G, R, A, straight
alpha, as LVGL's ARGB8888), then the indexes, row by row: a byte below
0x80 is one pixel of that index; 0x80 | n is followed by an index and
means n + 2 pixels of it.

Usage: python3 tools/emoji/generate.py [--font NotoColorEmoji.ttf]
  The font comes with Debian's fonts-noto-color-emoji
  (/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf) or from
  https://github.com/googlefonts/noto-emoji (fonts/). Needs Pillow and
  fontTools.
"""
import argparse
import io
import os
import sys

from fontTools.ttLib import TTFont
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIST = os.path.join(ROOT, "tools", "emoji", "emoji_list.txt")
OUT = os.path.join(ROOT, "src", "ui", "emoji", "meshcore_emoji_data.c")
FONT = "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf"
TEXT, KEY, SMALL = 24, 36, 16
COLORS = 64
RI = range(0x1F1E6, 0x1F200)  # regional indicators A..Z
FLAG_BASE = 0x200000  # flag "code": FLAG_BASE | first index << 8 | second index


def skipped(cp):
    """Not an emoji of its own: ASCII and Latin-1 (text fonts), joiners,
    selectors, skin tones, tags, keycap, lone regional indicators."""
    return (cp < 0x2000 or cp in RI or 0x1F3FB <= cp <= 0x1F3FF or cp in (0x200D, 0x20E3, 0xFE0E, 0xFE0F)
            or 0xE0000 <= cp <= 0xE007F)


def read_list():
    items = []
    with open(LIST, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            cps = [ord(c) for c in line if ord(c) != 0xFE0F]
            if len(cps) != 1:
                sys.exit(f"one code point per emoji (FE0F aside): {line!r}")
            items.append((line, cps[0]))
    if len({cp for _, cp in items}) != len(items):
        sys.exit("an emoji is listed twice")
    return items


def flags(tt, rev):
    """Two regional indicators -> glyph, from the font's ligatures."""
    out = {}
    for lookup in tt["GSUB"].table.LookupList.Lookup:
        for st in lookup.SubTable:
            if getattr(st, "LookupType", None) == 7:
                st = st.ExtSubTable
            if getattr(st, "LookupType", None) != 4:
                continue
            for first, ligs in st.ligatures.items():
                a = rev.get(first)
                if a not in RI:
                    continue
                for lig in ligs:
                    if len(lig.Component) == 1 and rev.get(lig.Component[0]) in RI:
                        out[(a, rev[lig.Component[0]])] = lig.LigGlyph
    return out


def picture(strike, glyph):
    """The glyph's bitmap on a 72 x 72 square (premultiplied 'RGBa'), framed
    as Noto's own 72 px PNGs: the 128 px art, 3 px of margin."""
    if glyph not in strike:
        return None
    im = Image.open(io.BytesIO(strike[glyph].imageData)).convert("RGBA")
    w, h = im.size
    side = min(w, h)
    im = im.crop(((w - side) // 2, (h - side) // 2, (w - side) // 2 + side, (h - side) // 2 + side))
    im = im.convert("RGBa").resize((66, 66), Image.LANCZOS)
    square = Image.new("RGBa", (72, 72), (0, 0, 0, 0))
    square.paste(im, (3, 3))
    return square


def pack(square, size):
    img = square.resize((size, size), Image.LANCZOS).convert("RGBA")
    q = img.quantize(colors=COLORS, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    idx = q.tobytes()
    used = max(idx) + 1
    pal = q.getpalette(rawmode="RGBA")[:4 * used]
    out = bytearray()
    for k in range(used):
        r, g, b, a = pal[4 * k:4 * k + 4]
        if a == 0:
            r = g = b = 0
        out += bytes((b, g, r, a))
    i = 0
    while i < len(idx):
        j = i
        while j < len(idx) and idx[j] == idx[i] and j - i < 0x7F + 2:
            j += 1
        if j - i >= 2:
            out += bytes((0x80 | (j - i - 2), idx[i]))
        else:
            out.append(idx[i])
        i = j
    return used, bytes(out)


def c_string(s):
    return "".join(f"\\x{b:02x}" for b in s.encode("utf-8"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default=FONT)
    args = ap.parse_args()
    keys = read_list()
    tt = TTFont(args.font)
    cmap = tt.getBestCmap()
    rev = {g: c for c, g in cmap.items()}
    strike = tt["CBDT"].strikeData[0]
    keyed = {cp for _, cp in keys}
    for _, cp in keys:
        if cp not in cmap:
            sys.exit(f"U+{cp:04X} is not in {args.font}")
    entries = []  # (code, glyph, stored size)
    for cp, glyph in cmap.items():
        if not skipped(cp):
            entries.append((cp, glyph, KEY if cp in keyed else TEXT))
    for (a, b), glyph in flags(tt, rev).items():
        entries.append((FLAG_BASE | (a - RI.start) << 8 | (b - RI.start), glyph, TEXT))
    entries.sort()
    blob = bytearray()
    table = []
    for code, glyph, size in entries:
        square = picture(strike, glyph)
        if square is None:
            continue
        colors, data = pack(square, size)
        if len(data) > 0xFFFF:
            sys.exit(f"{code:x}: packed image too big")
        table.append((code, len(blob), len(data), size, colors))
        blob += data
    singles = sum(1 for t in table if t[0] < FLAG_BASE)
    lines = [
        "/* Generated by tools/emoji/generate.py from Noto Color Emoji (SIL Open",
        " * Font License 1.1, assets/emoji/LICENSE-NOTO.txt). Do not edit by hand. */",
        '#include "../meshcore_emoji.h"',
        "",
        f"/* {len(table)} packed images ({singles} emoji, {len(table) - singles} flags), {len(blob)} bytes. */",
        f"const uint8_t meshcore_emoji_blob[{len(blob)}] = {{",
    ]
    for k in range(0, len(blob), 32):
        lines.append("    " + ",".join(f"0x{b:02x}" for b in blob[k:k + 32]) + ",")
    lines.append("};")
    lines.append("/* Sorted by code (binary search); flags after every code point. */")
    lines.append("const meshcore_emoji_packed_t meshcore_emoji_packed[] = {")
    for code, offset, length, size, colors in table:
        lines.append(f"    {{0x{code:x}, {offset}, {length}, {size}, {colors}}},")
    lines.append("};")
    lines.append(f"const size_t meshcore_emoji_total = {len(table)};")
    lines.append("/* Keyboard order, as typed (FE0F kept where phones need it). */")
    lines.append("const char *const meshcore_emoji_typed[] = {")
    for text, _ in keys:
        lines.append(f'    "{c_string(text)}",')
    lines.append("};")
    lines.append(f"const size_t meshcore_emoji_keys_total = {len(keys)};")
    lines.append(f"const unsigned int meshcore_emoji_size = {TEXT};")
    lines.append(f"const unsigned int meshcore_emoji_key_size = {KEY};")
    lines.append(f"const unsigned int meshcore_emoji_small_size = {SMALL};")
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{singles} emoji ({len(keys)} on the keyboard) and {len(table) - singles} flags, "
          f"{len(blob) // 1024} KB packed -> {os.path.relpath(OUT, ROOT)}")


if __name__ == "__main__":
    main()
