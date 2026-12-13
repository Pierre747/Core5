#!/usr/bin/env python3
"""Screenshots of the documentation and the README's tour animation.

    cmake --build build --target capture_vector_v3
    build/tests/capture_vector_v3 /tmp/cap_fr                       # French
    CORE5_TEST_LANG=en build/tests/capture_vector_v3 /tmp/cap_en    # English
    python3 scripts/build_readme_media.py /tmp/cap_en /tmp/cap_fr

Writes docs/images/<lang>/*.png (1280 x 720, the Tab5's screen) and
docs/readme/tour-<lang>.gif (800 x 450: the start-up screen step by step,
then Home, Messages, a conversation, Contacts, a trace-route, Options and
Storage). Needs Pillow and ffmpeg. Run it again when a screen changes.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
PICTURES = {  # capture name -> documentation name
    "native": "home", "messages-badges": "messages", "messages-chat": "conversation", "contacts": "contacts",
    "contacts-trace": "trace-route", "settings": "options", "settings-storage": "storage",
    "boot-screen": "boot-screen", "settings-diagnostic": "diagnostics", "setup-3": "setup", "wipe-ask": "wipe",
}
TOUR = [("native", 2.0), ("messages-badges", 2.0), ("messages-chat", 2.0), ("contacts", 1.8),
        ("contacts-trace", 2.2), ("settings", 1.8), ("settings-storage", 2.0)]
SIZE = (800, 450)
FPS = 10
FADE = 4  # frames of cross-fade between two screens


def tour(captures: Path, out: Path) -> None:
    def frame(name: str) -> Image.Image:
        return Image.open(captures / f"{name}.bmp").convert("RGB").resize(SIZE, Image.LANCZOS)

    seq = [(frame(f"boot-step-{i}"), 1.2 if i == 9 else 0.3, False) for i in range(10)]
    seq += [(frame(name), seconds, True) for name, seconds in TOUR]
    with tempfile.TemporaryDirectory() as tmp:
        k = 0
        for i, (img, seconds, fade) in enumerate(seq):
            if fade and i > 0:
                for f in range(FADE):
                    Image.blend(seq[i - 1][0], img, (f + 1) / (FADE + 1)).save(f"{tmp}/{k:04d}.png")
                    k += 1
            for _ in range(max(1, int(seconds * FPS))):
                img.save(f"{tmp}/{k:04d}.png")
                k += 1
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-framerate", str(FPS), "-i", f"{tmp}/%04d.png",
                        "-vf", "split[a][b];[a]palettegen=max_colors=192:stats_mode=full[p];"
                               "[b][p]paletteuse=dither=none:diff_mode=rectangle",
                        "-gifflags", "+transdiff", str(out)], check=True)
    print(f"Wrote {out.relative_to(ROOT)} ({out.stat().st_size // 1024} KB, {k} frames)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("english", type=Path, help="captures made with CORE5_TEST_LANG=en")
    ap.add_argument("french", type=Path, help="captures made in French")
    a = ap.parse_args()
    if shutil.which("ffmpeg") is None:
        raise SystemExit("ffmpeg is missing")
    for lang, captures in (("en", a.english), ("fr", a.french)):
        pictures = ROOT / "docs" / "images" / lang
        pictures.mkdir(parents=True, exist_ok=True)
        for capture, name in PICTURES.items():
            Image.open(captures / f"{capture}.bmp").convert("RGB").save(pictures / f"{name}.png")
        (ROOT / "docs" / "readme").mkdir(parents=True, exist_ok=True)
        tour(captures, ROOT / "docs" / "readme" / f"tour-{lang}.gif")


if __name__ == "__main__":
    main()
