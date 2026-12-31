#!/usr/bin/env python3
"""Chinese characters of CORE5 (1.0.7): src/ui/fonts/meshcore_cjk.c.

Small LVGL fonts, meshcore_cjk_small (13 px, for the text fonts up to 16 px
of line height), meshcore_cjk (20 px, the others) and meshcore_cjk_title
(40 px, only the characters of the five page titles, for the 52 px titles),
chained last by meshcore_typography.c after each font and its supplement,
so the generated fonts stay untouched.

The characters: every character of lang/zh.lang that the CORE5 fonts do not
hold (the Chinese of the interface), the usual Chinese punctuation, and,
with --common, the 3,755 most common characters (GB 2312 level 1) so that
names and messages received in Chinese mostly show too.

Source: assets/fonts/noto-cjk/NotoSansSC-CORE5.otf, a subset of Noto Sans
CJK SC Regular 2.004 (SIL Open Font License 1.1, assets/fonts/noto-cjk/
OFL.txt) made by --subset from the system's NotoSansCJK-Regular.ttc (face 2,
SC) with fontTools; the glyphs are drawn by ft_render.c as supplement.py
does (FreeType, light autohint, 4 bits).

    python3 tools/fonts/cjk.py --subset /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc
    python3 tools/fonts/cjk.py            # writes src/ui/fonts/meshcore_cjk.c
    python3 tools/fonts/cjk.py --check    # fails if the file would change
"""
import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from supplement import CHARS as SUPPLEMENT, glyph, pack  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "assets/fonts/noto-cjk/NotoSansSC-CORE5.otf"
TARGET = ROOT / "src/ui/fonts/meshcore_cjk.c"
PUNCTUATION = "，。、；：？！（）【】《》〈〉「」『』…—·～"
SIZES = (("meshcore_cjk_small", 13), ("meshcore_cjk", 20))
TITLE = ("meshcore_cjk_title", 40)
TITLES = ("HOME", "MESSAGES", "CONTACTS", "MAP", "OPTIONS")  # the page titles (meshcore_workspace.c)
COMMON = False  # GB 2312 level 1 too: about 1 MB more, no room in the firmware yet


def unescape(text):
    return re.sub(r'\\(.)', lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), text)


def wanted():
    base = set((ROOT / "tools/fonts/charset.txt").read_text(encoding="utf-8")) | set(SUPPLEMENT)
    chars = set(PUNCTUATION)
    for line in (ROOT / "lang/zh.lang").read_text(encoding="utf-8").splitlines():
        if line.startswith('msgstr "'):
            chars |= set(unescape(line[8:-1]))
    if COMMON:
        for hi in range(0xB0, 0xD8):
            for lo in range(0xA1, 0xFF):
                try:
                    chars.add(bytes([hi, lo]).decode("gb2312"))
                except UnicodeDecodeError:
                    pass
    return sorted((c for c in chars if ord(c) > 0x2000 and not 0xE000 <= ord(c) <= 0xF8FF and c not in base), key=ord)


def title_chars():
    chars, take = set(), False
    for line in (ROOT / "lang/zh.lang").read_text(encoding="utf-8").splitlines():
        if line.startswith('msgid "'):
            take = unescape(line[7:-1]) in TITLES
        elif take and line.startswith('msgstr "'):
            chars |= set(unescape(line[8:-1]))
    return sorted((c for c in chars if c in set(wanted())), key=ord)


def subset(ttc):
    from fontTools import subset as fts
    from fontTools.ttLib import TTCollection
    font = TTCollection(ttc).fonts[2]
    if "SC" not in font["name"].getDebugName(4):
        raise SystemExit("face 2 of the collection is not Noto Sans CJK SC")
    opts = fts.Options()
    opts.hinting = False
    opts.desubroutinize = True
    opts.layout_features = []
    opts.name_IDs = ["*"]
    opts.notdef_outline = True
    s = fts.Subsetter(options=opts)
    s.populate(unicodes=[ord(c) for c in wanted()])
    s.subset(font)
    SOURCE.parent.mkdir(parents=True, exist_ok=True)
    font.save(SOURCE)
    print(f"{SOURCE.relative_to(ROOT)}: {SOURCE.stat().st_size} bytes")



def c_font(name, size, chars):
    bitmap, dsc = [], []
    for ch in chars:
        adv, bw, bh, ox, oy, px = glyph(SOURCE, size, ch)
        dsc.append((len(bitmap), adv, bw, bh, ox, oy, ch))
        bitmap += pack(px)
    line_height, base_line = size + size // 4, size // 5
    out = [f"/* {name}: {len(chars)} characters at {size} px, from assets/fonts/noto-cjk/NotoSansSC-CORE5.otf. */"]
    out.append(f"static const uint8_t {name}_bitmap[] = {{")
    for i in range(0, len(bitmap), 20):
        out.append("    " + ",".join("0x%02x" % b for b in bitmap[i:i + 20]) + ",")
    out.append("};")
    out.append(f"static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{")
    out.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for (index, adv, bw, bh, ox, oy, ch) in dsc:
        out.append(f"    {{{index}, {adv}, {bw}, {bh}, {ox}, {oy}}},")
    out.append("};")
    # One sparse list for all: code points as offsets from the first.
    first = ord(chars[0])
    out.append(f"static const uint16_t {name}_list[] = {{")
    offsets = [str(ord(c) - first) for c in chars]
    for i in range(0, len(offsets), 16):
        out.append("    " + ",".join(offsets[i:i + 16]) + ",")
    out.append("};")
    out.append(f"static const lv_font_fmt_txt_cmap_t {name}_cmap = {{.range_start = {first}, "
               f".range_length = {ord(chars[-1]) - first + 1}, .glyph_id_start = 1, .unicode_list = {name}_list, "
               f".glyph_id_ofs_list = NULL, .list_length = {len(chars)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};")
    out.append(f"static const lv_font_fmt_txt_dsc_t {name}_dsc = {{.glyph_bitmap = {name}_bitmap, "
               f".glyph_dsc = {name}_glyphs, .cmaps = &{name}_cmap, .kern_dsc = NULL, .kern_scale = 0, "
               f".cmap_num = 1, .bpp = 4, .kern_classes = 0, .bitmap_format = 0}};")
    out.append(f"const lv_font_t {name} = {{.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, "
               f".get_glyph_bitmap = lv_font_get_bitmap_fmt_txt, .line_height = {line_height}, "
               f".base_line = {base_line}, .subpx = LV_FONT_SUBPX_NONE, .static_bitmap = 1, .dsc = &{name}_dsc, "
               f".fallback = NULL, .user_data = NULL}};")
    return "\n".join(out), len(bitmap)


def render():
    chars = wanted()
    parts = ["/* Generated by tools/fonts/cjk.py; do not edit. Chinese characters of CORE5 (1.0.7):",
             " * Noto Sans CJK SC (SIL Open Font License 1.1, assets/fonts/noto-cjk/OFL.txt). */",
             '#include "lvgl/lvgl.h"', ""]
    for name, size, these in (*((n, z, chars) for n, z in SIZES), (*TITLE, title_chars())):
        text, n = c_font(name, size, these)
        parts.append(text)
        parts.append("")
        print(f"{name}: {len(these)} characters, {n} bytes of pixels", file=sys.stderr)
    return "\n".join(parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--subset", metavar="TTC", help="make the source font from NotoSansCJK-Regular.ttc")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    if args.subset:
        subset(args.subset)
        return 0
    text = render()
    if args.check:
        same = TARGET.exists() and TARGET.read_text(encoding="utf-8") == text
        print("meshcore_cjk.c up to date" if same else "meshcore_cjk.c differs")
        return 0 if same else 1
    TARGET.write_text(text, encoding="utf-8")
    print(f"{TARGET.relative_to(ROOT)} written")
    return 0


if __name__ == "__main__":
    sys.exit(main())
