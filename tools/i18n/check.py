#!/usr/bin/env python3
"""Language packs against the code (0.9.9).

Lists, for each lang/*.lang, the English texts marked _("…") or N_("…") in
src/ and firmware/main/ that the pack does not translate, and the pack
entries the code no longer uses. Texts built through other macros (a
#define of a long help text) are not seen: they show as unused, not as
missing. Exit status 1 when a text is missing."""
import glob
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SYMBOLS = {}
for line in (ROOT / "lvgl/include/lvgl/font/lv_symbol_def.h").read_text(encoding="utf-8", errors="replace").splitlines():
    m = re.match(r'#define (LV_SYMBOL_\w+)\s+"((?:\\x[0-9A-Fa-f]{2})+)"', line)
    if m:
        SYMBOLS[m.group(1)] = bytes(int(h, 16) for h in re.findall(r"\\x([0-9A-Fa-f]{2})", m.group(2))).decode("utf-8")
SYMBOLS["TICK"] = SYMBOLS["LV_SYMBOL_OK"]
SYMBOLS["MESHCORE_CORE5_REPOSITORY"] = "Pierre747/Core5"
ESCAPES = {"n": "\n", "t": "\t", '"': '"', "\\": "\\", "'": "'", "r": "\r"}


def unescape(text):
    return re.sub(r'\\(.)', lambda m: ESCAPES.get(m.group(1), m.group(0)), text)


TOKEN = re.compile(r'\s*(?:"((?:[^"\\\n]|\\.)*)"|([A-Z_][A-Z0-9_]*))')


def marked(text):
    for m in re.finditer(r"(?<![A-Za-z0-9_])N?_\(", text):
        i, parts, ok = m.end(), [], True
        while True:
            t = TOKEN.match(text, i)
            if not t:
                break
            if t.group(1) is not None:
                parts.append(unescape(t.group(1)))
            elif t.group(2) in SYMBOLS:
                parts.append(SYMBOLS[t.group(2)])
            else:
                ok = False
                break
            i = t.end()
        if ok and parts and text[i:i + 3].lstrip().startswith(")"):
            yield "".join(parts)


def pack_ids(path):
    ids = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith('msgid "') and line.endswith('"'):
            ids.add(unescape(line[7:-1]))
    return ids


def main():
    used = {}
    for f in sorted(glob.glob(str(ROOT / "src/ui/*.c")) + glob.glob(str(ROOT / "src/app/*.c")) +
                    glob.glob(str(ROOT / "firmware/main/*.c"))):
        for s in marked(Path(f).read_text(encoding="utf-8")):
            if s.strip():
                used.setdefault(s, Path(f).name)
    missing_any = False
    for pack in sorted((ROOT / "lang").glob("*.lang")):
        ids = pack_ids(pack)
        missing = [s for s in used if s not in ids]
        unused = [s for s in ids if s not in used]
        print(f"{pack.name}: {len(ids)} texts, {len(missing)} missing, {len(unused)} not seen in the code")
        for s in missing:
            print(f"  missing ({used[s]}): {s!r}")
        missing_any |= bool(missing)
    return 1 if missing_any else 0


if __name__ == "__main__":
    sys.exit(main())
