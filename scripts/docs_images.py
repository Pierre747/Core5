#!/usr/bin/env python3
"""The pictures of the documentation and of the README, in WebP (0.9.43).

    cmake --build build --target capture_docs
    build/tests/capture_docs /tmp/core5-docs/fr
    CORE5_TEST_LANG=en build/tests/capture_docs /tmp/core5-docs/en
    python3 scripts/docs_images.py /tmp/core5-docs

capture_docs draws every screen with the Tab5's own UI code (1280 x 720,
the simulator's invented mesh). This script writes:

    docs/images/<lang>/<screen>.webp   still pictures, lossless
    docs/images/<lang>/tour.webp       animated: start, pages, closing (README)
    docs/images/<lang>/setup.webp      animated: the welcome assistant
    docs/images/<lang>/start.webp      animated: start-up and closing (backlight fades)
    docs/images/<lang>/night.webp      1.0.12: Options in night vision, violet and
                                       day side by side (<lang>-themes/day)
    docs/images/<lang>/themes.webp     1.0.8: Home in the four themes, when
                                       <lang>-themes/{amber,glacier,day} exist
                                       (CORE5_PALETTE=<theme> capture_docs …)
    docs/images/<lang>/<feature>.webp  animated, from capture_docs' sequences:
        bluetooth (pairing with the PIN), banner, route (on the map),
        trace (trace-route), discover

Needs Pillow with WebP (pip install pillow).
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
STILLS = [
    "boot-screen", "farewell", "setup-1", "setup-2", "setup-3", "setup-6", "home", "radio-sheet",
    "messages", "conversation", "keyboard", "contacts", "node-sheet", "my-qr", "map-path",
    "options", "options-radio", "options-screen", "options-position", "options-wifi",
    "options-update", "options-storage", "options-diagnostic", "wipe",
    # 0.9.44
    "message-info", "quick-replies", "options-quick-replies", "rename", "contacts-renamed",
    # 1.0.12
    "options-keyboard", "saver-radar", "saver-board",
    # 1.2.0
    "admin-login", "admin-console",
    # 1.2.1
    "pointing",
    # 1.2.2
    "position-share", "position-map",
]
# (picture, how long it stays in ms); a short cross-fade joins two pictures.
TOUR = [(f"boot-{i}", 260) for i in range(10)] + [
    ("home", 2600), ("radio-sheet", 2000), ("messages", 2000), ("conversation", 2000), ("position-map", 2400),
    ("contacts", 2000), ("node-sheet", 2400), ("admin-console", 2600), ("pointing", 2600), ("map-path", 2600),
    ("options", 2000), ("farewell", 1600),
]
SETUP = [("setup-1", 1800), ("setup-2", 2200), ("setup-3", 1800), ("setup-4", 1600), ("setup-5", 1600),
         ("setup-6", 2600)]
FADE_FRAMES, FADE_MS = 5, 50
# Sequences written by capture_docs (<name>.txt): output name, crop box at
# full size (None: whole screen), output size.
SEQUENCES = {
    "anim-bluetooth": ("bluetooth", (0, 0, 960, 700), None),
    "anim-banner": ("banner", (0, 0, 1280, 440), (960, 330)),
    "anim-route": ("route", None, (960, 540)),
    "anim-trace": ("trace", None, (960, 540)),
    "anim-discover": ("discover", None, (960, 540)),
    "anim-info": ("info", None, (960, 540)),  # 0.9.44: long press, Info
}


def load(folder: Path, name: str, size: tuple[int, int] | None = None) -> Image.Image:
    im = Image.open(folder / f"{name}.bmp").convert("RGB")
    return im.resize(size, Image.LANCZOS) if size and im.size != size else im


def animate(folder: Path, steps: list[tuple[str, int]], out: Path, size: tuple[int, int], quality: int) -> None:
    frames: list[Image.Image] = []
    durations: list[int] = []
    previous = None
    for name, hold in steps:
        im = load(folder, name, size)
        # Steps of the start screen follow each other without a fade.
        if previous is not None and not name.startswith("boot-"):
            for k in range(1, FADE_FRAMES + 1):
                frames.append(Image.blend(previous, im, k / (FADE_FRAMES + 1)))
                durations.append(FADE_MS)
        frames.append(im)
        durations.append(hold)
        previous = im
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=durations, loop=0,
                   quality=quality, method=6)


def sequence(folder: Path, name: str, out: Path, box, size, quality: int = 85) -> None:
    frames, durations = [], []
    for line in (folder / f"{name}.txt").read_text().splitlines():
        frame, ms = line.split()
        im = Image.open(folder / f"{frame}.bmp").convert("RGB")
        if box:
            im = im.crop(box)
        if size:
            im = im.resize(size, Image.LANCZOS)
        frames.append(im)
        durations.append(int(ms))
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=durations, loop=0,
                   quality=quality, method=6)


def start(folder: Path, out: Path, size=(960, 540), quality: int = 82) -> None:
    """Start-up and closing as the Tab5 shows them (0.9.42): the backlight
    lights the boot screen up, its ring fills, a short fade to black, Home;
    later the closing screen and the fade to black. Fades = brightness."""
    black = Image.new("RGB", size, (0, 0, 0))
    frames, durations = [], []

    def add(im, ms):
        frames.append(im)
        durations.append(ms)

    first = load(folder, "boot-0", size)
    for k in range(1, 7):
        add(Image.blend(black, first, k / 6), 70)
    for i in range(10):
        add(load(folder, f"boot-{i}", size), 300 if i < 9 else 700)
    last, home = load(folder, "boot-9", size), load(folder, "home", size)
    for k in range(1, 4):
        add(Image.blend(last, black, k / 3), 50)
    for k in range(1, 6):
        add(Image.blend(black, home, k / 5), 50)
    add(home, 2400)
    screen, bye = load(folder, "options-screen", size), load(folder, "farewell", size)
    add(screen, 1600)
    add(bye, 1200)
    for k in range(1, 9):
        add(Image.blend(bye, black, k / 8), 50)
    add(black, 900)
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=durations, loop=0,
                   quality=quality, method=6)


def themes(src: Path, folder: Path, out: Path) -> bool:
    """Home in violet, amber, glacier and day, two by two (1.0.8)."""
    names = [src] + [folder / t for t in ("amber", "glacier", "day")]
    if not all((n / "home.bmp").is_file() for n in names[1:]):
        return False
    w, h = 640, 360
    sheet = Image.new("RGB", (w * 2 + 8, h * 2 + 8), (40, 40, 48))
    for i, n in enumerate(names):
        sheet.paste(load(n, "home", (w, h)), ((i % 2) * (w + 8), (i // 2) * (h + 8)))
    sheet.save(out, quality=88, method=6)
    return True


def night(src: Path, folder: Path, out: Path) -> bool:
    """Options in night vision: a dark theme and DAY side by side (1.0.12)."""
    day = folder / "day"
    if not (src / "options-night.bmp").is_file() or not (day / "options-night.bmp").is_file():
        return False
    w, h = 640, 360
    sheet = Image.new("RGB", (w * 2 + 8, h), (40, 40, 48))
    sheet.paste(load(src, "options-night", (w, h)), (0, 0))
    sheet.paste(load(day, "options-night", (w, h)), (w + 8, 0))
    sheet.save(out, quality=88, method=6)
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("captures", type=Path, help="folder with fr/ and en/ from capture_docs")
    ap.add_argument("--out", type=Path, default=ROOT / "docs" / "images")
    args = ap.parse_args()
    for lang in ("fr", "en"):
        src = args.captures / lang
        if not src.is_dir():
            print(f"missing {src}", file=sys.stderr)
            return 1
        dst = args.out / lang
        dst.mkdir(parents=True, exist_ok=True)
        for name in STILLS:
            load(src, name).save(dst / f"{name}.webp", lossless=True, method=6)
        animate(src, TOUR, dst / "tour.webp", (960, 540), 82)
        animate(src, SETUP, dst / "setup.webp", (960, 540), 85)
        start(src, dst / "start.webp")
        for name, (out, box, size) in SEQUENCES.items():
            sequence(src, name, dst / f"{out}.webp", box, size)
        themes(src, args.captures / f"{lang}-themes", dst / "themes.webp")
        night(src, args.captures / f"{lang}-themes", dst / "night.webp")
        total = sum(p.stat().st_size for p in dst.glob("*.webp"))
        print(f"{lang}: {len(STILLS)} pictures and {3 + len(SEQUENCES)} animations, {total / 1024:.0f} KB in {dst}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
