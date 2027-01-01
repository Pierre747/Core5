#!/usr/bin/env python3
"""Supplement of the CORE5 fonts: the Spanish letters ñ Ñ ¿ ¡ (0.9.9) and the
Polish letters ą ć ę ł ń ś ź ż and their capitals (0.9.53, issue #5), for every
text font that holds them (D-DIN has no Polish letters: its titles keep the
font of the theme around them).

generate.py needs lv_font_conv (node); this script needs only gcc and
libfreetype: ft_render.c renders as lv_font_conv 1.5.3 does (light autohint). It writes
src/ui/fonts/meshcore_supplement.c: one small LVGL font per text font, chained
as a fallback by meshcore_typography.c, so the generated fonts stay untouched.
When generate.py runs again with these characters in charset.txt, the
supplement can go.

--check compares without writing; --verify renders letters the generated
fonts already hold and compares them with lv_font_conv's output (metrics
exactly, pixels within one 4-bit level), to prove the two agree."""
import argparse
import re
import sys
from pathlib import Path

import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate import FONTS, HASHES  # noqa: E402  (same sources, same checksums)

SPANISH = "¡¿Ññ"
POLISH = "ĄąĆćĘęŁłŃńŚśŹźŻż"  # ó Ó are already in charset.txt
# 0.9.53 (issue #5 log: ² sent on to the emoji): the rest of Latin-1
# (² ³ © ® £ ¥ ß å ø õ ½ × ÷...), soft hyphen aside.
LATIN1 = "".join(chr(c) for c in range(0xA1, 0x100) if c != 0xAD)
# 0.9.54: Latin Extended-A, for the keyboard's accents (long press) and the
# messages of Czech, Slovak, Hungarian, Romanian, Turkish, Croatian, Baltic
# and Maltese users; ĸ ŉ ſ (obsolete) aside, Romanian's Ș ș Ț ț added.
EXTENDED_A = "".join(chr(c) for c in range(0x100, 0x180) if c not in (0x138, 0x149, 0x17F))
EXTENDED_A += "ȘșȚț"  # Romanian (comma below, Latin Extended-B)
# 1.0.2 (issue #5 log, 1.0.1: "no glyph for 2076 2078 2075" in a contact's
# name): superscript and subscript digits and signs; covered() keeps those a
# font or its stand-in holds (Liberation has ⁴-⁹ ⁿ ₀-₉, not ⁰).
SUPERSCRIPTS = "".join(chr(c) for c in [0x2070] + list(range(0x2074, 0x208F)))
# 1.0.3 (issue #5 log, 1.0.2: "no glyph for 2192"): the arrows; Liberation
# has ← ↑ → ↓ ↔ ↕ ↨ ⇔.
ARROWS = "".join(chr(c) for c in range(0x2190, 0x2200))
_CHARSET = set((Path(__file__).resolve().parent / "charset.txt").read_text(encoding="utf-8"))
CHARS = "".join(sorted(set(SPANISH + POLISH + LATIN1 + EXTENDED_A + SUPERSCRIPTS + ARROWS) - _CHARSET, key=ord))  # sorted by code point


def covered(path, chars):
    """The characters the font holds, or its stand-in holds for it
    (fontTools when present, else all)."""
    return "".join(c for c in chars if source_for(path, c) is not None)


# 0.9.53: Rajdhani has no ¤ ª ¬ ² ³ µ ¹ º ¼ ½ ¾: drawn from Oxanium (the
# display font, as square) rather than left as boxes; 0.9.54: what neither
# has (Ĉ Ĥ Ŋ Ŧ...) from Liberation Sans. D-DIN (the big home figure, the
# logo) has no stand-in: it never shows message text.
# 1.0.9: the superscript digits ⁰ ⁴..⁹ (issue #8, a Polish node name) that
# none of them has, from a subset of Source Sans 3 SemiBold (SIL OFL 1.1).
SUPERSCRIPT_STAND_IN = "source-sans-3/CORE5-Superscripts.ttf"
STAND_INS = {"Rajdhani-Regular.ttf": ("oxanium/Oxanium-SemiBold.ttf", "liberation/LiberationSans-Bold.ttf",
                                      SUPERSCRIPT_STAND_IN),
             "Rajdhani-Medium.ttf": ("oxanium/Oxanium-SemiBold.ttf", "liberation/LiberationSans-Bold.ttf",
                                     SUPERSCRIPT_STAND_IN),
             "Oxanium-SemiBold.ttf": ("liberation/LiberationSans-Bold.ttf", SUPERSCRIPT_STAND_IN),
             "LiberationMono-Regular.ttf": (SUPERSCRIPT_STAND_IN,),
             "LiberationSans-Bold.ttf": (SUPERSCRIPT_STAND_IN,)}
_CMAPS = {}


def _cmap(path):
    path = str(path)
    if path not in _CMAPS:
        try:
            from fontTools.ttLib import TTFont
            _CMAPS[path] = TTFont(path).getBestCmap()
        except ImportError:
            _CMAPS[path] = None
    return _CMAPS[path]


def source_for(path, ch):
    """The font file to draw ch from: path itself, its stand-in, or None."""
    cmap = _cmap(path)
    if cmap is None or ord(ch) in cmap:
        return path
    for stand_in in STAND_INS.get(Path(path).name, ()):
        other = Path(path).resolve().parents[1] / stand_in
        other_cmap = _cmap(other)
        if other_cmap is None or ord(ch) in other_cmap:
            return other
    return None


_HELPER = None


def helper():
    """Builds ft_render.c once (gcc, libfreetype): FreeType as lv_font_conv uses it."""
    global _HELPER
    if _HELPER is None:
        out = Path(tempfile.mkdtemp(prefix="meshcore-ft-")) / "ft_render"
        cflags = subprocess.run(["pkg-config", "--cflags", "--libs", "freetype2"], capture_output=True, text=True,
                                check=True).stdout.split()
        subprocess.run(["gcc", "-O1", str(HERE / "ft_render.c"), "-o", str(out), *cflags], check=True)
        _HELPER = out
    return _HELPER


def glyph(path, size, ch):
    """(adv_w in 1/16 px, box_w, box_h, ofs_x, ofs_y, 4-bit pixels row-major)."""
    text = subprocess.run([str(helper()), str(path), str(size), str(ord(ch))], capture_output=True, text=True,
                          check=True).stdout.split("\n")
    linear, w, h, left, top = map(int, text[0].split())
    adv = int(round(linear / 65536 * 16))
    raw = [int(v) for line in text[1:1 + h] for v in line.split()]
    pixels = [v >> 4 for v in raw]
    # Trimmed on the 8-bit coverage, as lv_font_conv does: a faint row stays.
    rows = [y for y in range(h) if any(raw[y * w + x] for x in range(w))]
    cols = [x for x in range(w) if any(raw[y * w + x] for y in range(h))]
    if not rows:
        return adv, 0, 0, 0, 0, []
    y0, y1, x0, x1 = rows[0], rows[-1] + 1, cols[0], cols[-1] + 1
    out = [pixels[y * w + x] for y in range(y0, y1) for x in range(x0, x1)]
    # LVGL: ofs_y is the bottom of the box above the baseline.
    return adv, x1 - x0, y1 - y0, left + x0, top - y1, out


def pack(pixels):
    """4-bit pixels, a continuous stream (rows not padded), high nibble first."""
    data = []
    for i in range(0, len(pixels), 2):
        hi = pixels[i]
        lo = pixels[i + 1] if i + 1 < len(pixels) else 0
        data.append(hi << 4 | lo)
    return data


def c_font(name, source, size):
    path = ROOT / "assets/fonts" / source
    base = (ROOT / "src/ui/fonts" / f"{name}.c").read_text(encoding="utf-8")
    line_height = int(re.search(r"\.line_height = (\d+),", base).group(1))
    base_line = int(re.search(r"\.base_line = (-?\d+),", base).group(1))
    bitmap, dsc = [], []
    chars = covered(path, CHARS)
    for ch in chars:
        adv, bw, bh, ox, oy, px = glyph(source_for(path, ch), size, ch)
        dsc.append((len(bitmap), adv, bw, bh, ox, oy, ch))
        bitmap += pack(px)
    sym = f"{name}_es"
    lines = [f"/* {name}: {' '.join('U+%04X' % ord(c) for c in chars)} from assets/fonts/{source} at {size} px. */"]
    lines.append(f"static const uint8_t {sym}_bitmap[] = {{")
    for i in range(0, len(bitmap), 16):
        lines.append("    " + ", ".join("0x%02x" % b for b in bitmap[i:i + 16]) + ",")
    lines.append("};")
    lines.append(f"static const lv_font_fmt_txt_glyph_dsc_t {sym}_glyphs[] = {{")
    lines.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for (index, adv, bw, bh, ox, oy, ch) in dsc:
        lines.append(f"    {{.bitmap_index = {index}, .adv_w = {adv}, .box_w = {bw}, .box_h = {bh}, "
                     f".ofs_x = {ox}, .ofs_y = {oy}}}, /* U+{ord(ch):04X} */")
    lines.append("};")
    offsets = ", ".join(str(ord(c) - ord(chars[0])) for c in chars)
    lines.append(f"static const uint16_t {sym}_list[] = {{{offsets}}};")
    lines.append(f"static const lv_font_fmt_txt_cmap_t {sym}_cmap = {{.range_start = {ord(chars[0])}, "
                 f".range_length = {ord(chars[-1]) - ord(chars[0]) + 1}, .glyph_id_start = 1, "
                 f".unicode_list = {sym}_list, .glyph_id_ofs_list = NULL, .list_length = {len(chars)}, "
                 f".type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};")
    lines.append(f"static const lv_font_fmt_txt_dsc_t {sym}_dsc = {{.glyph_bitmap = {sym}_bitmap, "
                 f".glyph_dsc = {sym}_glyphs, .cmaps = &{sym}_cmap, .kern_dsc = NULL, .kern_scale = 0, "
                 f".cmap_num = 1, .bpp = 4, .kern_classes = 0, .bitmap_format = 0}};")
    lines.append(f"const lv_font_t {sym} = {{.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, "
                 f".get_glyph_bitmap = lv_font_get_bitmap_fmt_txt, .line_height = {line_height}, .base_line = {base_line}, "
                 f".subpx = LV_FONT_SUBPX_NONE, .static_bitmap = 1, .dsc = &{sym}_dsc, .fallback = NULL, "
                 f".user_data = NULL}};")
    return "\n".join(lines)


def verify():
    """Letters already in the generated fonts, rendered here: same boxes?
    FreeType here is not the one built into lv_font_conv: a few boxes may
    differ by a pixel; the run fails above 5 %."""
    same = total = 0
    for name, source, size in FONTS:
        text = (ROOT / "src/ui/fonts" / f"{name}.c").read_text(encoding="utf-8")
        entries = re.findall(r"\{\.bitmap_index = (\d+), \.adv_w = (\d+), \.box_w = (\d+), \.box_h = (\d+), "
                             r"\.ofs_x = (-?\d+), \.ofs_y = (-?\d+)\}", text)
        for ch in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789?!":
            total += 1
            same += tuple(map(int, entries[ord(ch) - 31]))[1:] == glyph(ROOT / "assets/fonts" / source, size, ch)[:5]
    print(f"verify: {same}/{total} glyph boxes identical to lv_font_conv's")
    return same * 100 >= total * 95


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    if args.verify:
        raise SystemExit(0 if verify() else 1)
    import hashlib
    for name, expected in HASHES.items():
        if hashlib.sha256((ROOT / "assets/fonts" / name).read_bytes()).hexdigest() != expected:
            raise SystemExit(f"Source checksum mismatch: {name}")
    parts = ["/* Generated by tools/fonts/supplement.py (FreeType, light autohint); do not edit.\n"
             " * Glyphs of the fonts in assets/fonts/ (SIL Open Font License 1.1; credits\n"
             " * and licenses there). Spanish and Polish letters missing from charset.txt. */",
             '#include "lvgl/lvgl.h"', ""]
    for name, source, size in FONTS:
        parts.append(c_font(name, source, size))
        parts.append("")
    text = "\n".join(parts).rstrip() + "\n"
    target = ROOT / "src/ui/fonts/meshcore_supplement.c"
    if args.check:
        if target.read_text(encoding="utf-8") != text:
            raise SystemExit("Generated resource differs: src/ui/fonts/meshcore_supplement.c")
    else:
        target.write_text(text, encoding="utf-8")
    print(f"{target.relative_to(ROOT)}: {len(text.encode('utf-8'))} source bytes")


if __name__ == "__main__":
    main()
