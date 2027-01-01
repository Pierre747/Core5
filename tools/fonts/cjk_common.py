#!/usr/bin/env python3
"""Full set of common Chinese characters for CORE5 (1.0.9): fonts/zh-common.font.

The firmware holds only the Chinese of its interface (tools/fonts/cjk.py,
about 700 characters). This file adds the 3,755 most common characters (GB
2312 level 1) that the firmware lacks, at 13 px and 20 px like
meshcore_cjk_small and meshcore_cjk, so that names and messages received in
Chinese show. Options > Keyboard and language downloads it to the microSD or
the Tab5's memory (core5/fonts/zh-common.font); it is read at start
(src/app/meshcore_cjk_file.c, src/ui/meshcore_cjk_font.c).

Source: Noto Sans CJK SC Regular 2.004 (SIL Open Font License 1.1,
assets/fonts/noto-cjk/OFL.txt), face 2 of the system's NotoSansCJK-Regular.ttc,
subset with fontTools to a temporary file, the glyphs drawn by ft_render.c as
cjk.py does (FreeType, light autohint, 4 bits).

    python3 tools/fonts/cjk_common.py --ttc /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc

Format (little endian), read by meshcore_cjk_file.c:
    "C5CJK1\\0\\0", u16 font count, u16 0,
    per font: u16 size, u16 line height, i16 base line, u16 0, u32 glyphs,
              u32 first code point, u32 bitmap bytes,
    per font: glyphs x (u32 bitmap index, u16 advance (1/16 px), u8 box w,
              u8 box h, i8 offset x, i8 offset y, u16 code point - first),
              then its bitmap (4 bits, high nibble first),
    u32 CRC-32 (IEEE) of everything before it.
"""
import argparse
import struct
import sys
import tempfile
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cjk  # noqa: E402
from supplement import glyph, pack  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
TARGET = ROOT / "fonts/zh-common.font"
SIZES = (13, 20)  # meshcore_cjk_small and meshcore_cjk


def chars():
    built_in = set(cjk.wanted()) | set((ROOT / "tools/fonts/charset.txt").read_text(encoding="utf-8"))
    out = set()
    for hi in range(0xB0, 0xD8):
        for lo in range(0xA1, 0xFF):
            try:
                out.add(bytes([hi, lo]).decode("gb2312"))
            except UnicodeDecodeError:
                pass
    return sorted((c for c in out if c not in built_in), key=ord)


def subset(ttc, wanted, path):
    from fontTools import subset as fts
    from fontTools.ttLib import TTCollection
    font = TTCollection(ttc).fonts[2]
    if "SC" not in font["name"].getDebugName(4):
        raise SystemExit("face 2 of the collection is not Noto Sans CJK SC")
    opts = fts.Options()
    opts.hinting = False
    opts.desubroutinize = True
    opts.layout_features = []
    opts.notdef_outline = True
    s = fts.Subsetter(options=opts)
    s.populate(unicodes=[ord(c) for c in wanted])
    s.subset(font)
    font.save(path)


def font_block(source, size, wanted):
    records, bitmap = [], bytearray()
    first = ord(wanted[0])
    for ch in wanted:
        adv, bw, bh, ox, oy, px = glyph(source, size, ch)
        records.append(struct.pack("<IHBBbbH", len(bitmap), adv, bw, bh, ox, oy, ord(ch) - first))
        bitmap += bytes(pack(px))
    line_height, base_line = size + size // 4, size // 5
    head = struct.pack("<HHhHIII", size, line_height, base_line, 0, len(wanted), first, len(bitmap))
    return head, b"".join(records) + bytes(bitmap)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ttc", required=True, help="NotoSansCJK-Regular.ttc")
    args = parser.parse_args()
    wanted = chars()
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "common.otf"
        subset(args.ttc, wanted, source)
        blocks = [font_block(source, size, wanted) for size in SIZES]
    data = b"C5CJK1\0\0" + struct.pack("<HH", len(blocks), 0)
    data += b"".join(h for h, _ in blocks) + b"".join(b for _, b in blocks)
    data += struct.pack("<I", zlib.crc32(data) & 0xFFFFFFFF)
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    TARGET.write_bytes(data)
    print(f"{TARGET.relative_to(ROOT)}: {len(wanted)} characters, {len(data)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
