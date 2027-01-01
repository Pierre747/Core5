#!/usr/bin/env python3
"""Fonts of the "large text" option (0.9.26): drawn at their own size, not scaled.

Scaling a 24 px font up on the Tab5 (125 %, tried in December 2026) blurs it.
These fonts are rendered by FreeType at the bigger size, as generate.py's
lv_font_conv 1.5.3 does (light autohinting, 4 bits per pixel), with the same
characters: printable ASCII, charset.txt and the Spanish letters. Like
supplement.py it needs only gcc and libfreetype (ft_render.c), no node.

Writes src/ui/fonts/meshcore_large.c; --check compares without writing.
Line height and baseline follow the same family's generated font, in
proportion (lv_font_conv derives them from the font's ascender/descender).
No kerning table: the generated fonts carry none either for these families."""
import argparse
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from generate import HASHES  # noqa: E402  (same sources, same checksums)
from supplement import EXTENDED_A, LATIN1, POLISH, SUPERSCRIPTS, ARROWS, covered, glyph, pack, source_for  # noqa: E402

# name, source, size, the generated font of the family whose metrics are scaled
LARGE = (
    ("meshcore_text_30", "rajdhani/Rajdhani-Regular.ttf", 30, "meshcore_text_24", 24),
    ("meshcore_menu_27", "rajdhani/Rajdhani-Medium.ttf", 27, "meshcore_menu_22", 22),
    ("meshcore_display_29", "oxanium/Oxanium-SemiBold.ttf", 29, "meshcore_display_24", 24),
    ("meshcore_mono_13", "liberation/LiberationMono-Regular.ttf", 13, "meshcore_mono_11", 11),
    ("meshcore_mono_18", "liberation/LiberationMono-Regular.ttf", 18, "meshcore_mono_15", 15),
)
SPANISH = "¡¿Ññ"


def characters(path=None):
    charset = (HERE / "charset.txt").read_text(encoding="utf-8").rstrip("\n")
    chars = {chr(c) for c in range(0x20, 0x7F)} | set(charset) | set(SPANISH) | set(POLISH) | set(LATIN1) | set(EXTENDED_A) | set(SUPERSCRIPTS) | set(ARROWS)  # 0.9.53, 0.9.54, 1.0.2, 1.0.3
    ordered = "".join(sorted(chars, key=ord))
    return list(covered(path, ordered)) if path is not None else list(ordered)


def c_font(name, source, size, family, family_size):
    path = ROOT / "assets/fonts" / source
    base = (ROOT / "src/ui/fonts" / f"{family}.c").read_text(encoding="utf-8")
    line_height = round(int(re.search(r"\.line_height = (\d+),", base).group(1)) * size / family_size)
    base_line = round(int(re.search(r"\.base_line = (-?\d+),", base).group(1)) * size / family_size)
    chars = characters(path)
    bitmap, dsc = [], []
    for ch in chars:
        adv, bw, bh, ox, oy, px = glyph(source_for(path, ch), size, ch)
        dsc.append((len(bitmap), adv, bw, bh, ox, oy, ch))
        bitmap += pack(px)
    lines = [f"/* {name}: {len(chars)} characters from assets/fonts/{source} at {size} px. */"]
    lines.append(f"static const uint8_t {name}_bitmap[] = {{")
    for i in range(0, len(bitmap), 16):
        lines.append("    " + ", ".join("0x%02x" % b for b in bitmap[i:i + 16]) + ",")
    lines.append("};")
    lines.append(f"static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{")
    lines.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for (index, adv, bw, bh, ox, oy, ch) in dsc:
        lines.append(f"    {{.bitmap_index = {index}, .adv_w = {adv}, .box_w = {bw}, .box_h = {bh}, "
                     f".ofs_x = {ox}, .ofs_y = {oy}}}, /* U+{ord(ch):04X} */")
    lines.append("};")
    start = ord(chars[0])
    offsets = ", ".join(str(ord(c) - start) for c in chars)
    lines.append(f"static const uint16_t {name}_list[] = {{{offsets}}};")
    lines.append(f"static const lv_font_fmt_txt_cmap_t {name}_cmap = {{.range_start = {start}, "
                 f".range_length = {ord(chars[-1]) - start + 1}, .glyph_id_start = 1, "
                 f".unicode_list = {name}_list, .glyph_id_ofs_list = NULL, .list_length = {len(chars)}, "
                 f".type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};")
    lines.append(f"static const lv_font_fmt_txt_dsc_t {name}_dsc = {{.glyph_bitmap = {name}_bitmap, "
                 f".glyph_dsc = {name}_glyphs, .cmaps = &{name}_cmap, .kern_dsc = NULL, .kern_scale = 0, "
                 f".cmap_num = 1, .bpp = 4, .kern_classes = 0, .bitmap_format = 0}};")
    lines.append(f"const lv_font_t {name} = {{.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, "
                 f".get_glyph_bitmap = lv_font_get_bitmap_fmt_txt, .line_height = {line_height}, "
                 f".base_line = {base_line}, .subpx = LV_FONT_SUBPX_NONE, .static_bitmap = 1, .dsc = &{name}_dsc, "
                 f".fallback = NULL, .user_data = NULL}};")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for name, expected in HASHES.items():
        if hashlib.sha256((ROOT / "assets/fonts" / name).read_bytes()).hexdigest() != expected:
            raise SystemExit(f"Source checksum mismatch: {name}")
    parts = ["/* Generated by tools/fonts/large.py (FreeType, light autohint); do not edit.\n"
             " * Glyphs of the fonts in assets/fonts/ (SIL Open Font License 1.1; credits and\n"
             " * full licenses there): Rajdhani (c) 2014 Indian Type Foundry, Oxanium (c) 2019\n"
             " * The Oxanium Project Authors, Liberation Mono (c) 2010 Google Corporation,\n"
             " * (c) 2012 Red Hat, Inc. The \"large text\" option of CORE5 (0.9.26). */",
             '#include "lvgl/lvgl.h"']
    for entry in LARGE:
        parts.append(c_font(*entry))
    text = "\n\n".join(parts) + "\n"
    target = ROOT / "src/ui/fonts/meshcore_large.c"
    if args.check:
        if not target.exists() or target.read_text(encoding="utf-8") != text:
            raise SystemExit("src/ui/fonts/meshcore_large.c differs: run tools/fonts/large.py")
        print("meshcore_large.c up to date")
        return
    target.write_text(text, encoding="utf-8")
    print(f"{target.relative_to(ROOT)}: {len(text.encode('utf-8'))} source bytes")


if __name__ == "__main__":
    main()
