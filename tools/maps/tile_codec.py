#!/usr/bin/env python3
"""CORE5 offline tile files: a 256 x 256 picture to the .bin read by the
firmware (src/app/meshcore_tiles.h), and back.

File: "C5T1" | width u16 LE | height u16 LE | format u8 (1 = RGB565) | 3 x 0,
then 256 x 256 pixels RGB565 little endian, row by row from the top.
An ordered (Bayer 4 x 4) dither hides the banding of 16-bit colour in the
dark gradients of hill shading.

    python3 tile_codec.py --selftest
"""
import argparse
import struct
import sys

SIDE = 256
HEADER = b"C5T1" + struct.pack("<HHB3x", SIDE, SIDE, 1)
BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def encode(image, dither=True):
    """PIL image (any mode) of 256 x 256 -> bytes of a .bin tile."""
    rgb = image.convert("RGB")
    if rgb.size != (SIDE, SIDE):
        raise ValueError(f"tile must be {SIDE}x{SIDE}, got {rgb.size}")
    data = rgb.tobytes()
    out = bytearray(HEADER)
    out.extend(b"\0" * (SIDE * SIDE * 2))
    o = len(HEADER)
    for y in range(SIDE):
        row = y * SIDE * 3
        for x in range(SIDE):
            r, g, b = data[row + 3 * x], data[row + 3 * x + 1], data[row + 3 * x + 2]
            if dither:
                t = BAYER[(y & 3) * 4 + (x & 3)]
                r = min(255, r + (t >> 1))  # up to one 5-bit step (8)
                g = min(255, g + (t >> 2))  # up to one 6-bit step (4)
                b = min(255, b + (t >> 1))
            v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            out[o] = v & 0xFF
            out[o + 1] = v >> 8
            o += 2
    return bytes(out)


def decode(data):
    """Bytes of a .bin tile (with or without header) -> list of RGB565."""
    if len(data) == len(HEADER) + SIDE * SIDE * 2:
        if data[: len(HEADER)] != HEADER:
            raise ValueError("bad header")
        data = data[len(HEADER):]
    elif len(data) != SIDE * SIDE * 2:
        raise ValueError("bad size")
    return list(struct.unpack(f"<{SIDE * SIDE}H", data))


def selftest():
    from PIL import Image

    image = Image.new("RGB", (SIDE, SIDE), (255, 0, 0))
    image.putpixel((1, 0), (0, 255, 0))
    image.putpixel((2, 0), (0, 0, 255))
    image.putpixel((0, 1), (8, 12, 16))
    tile = encode(image, dither=False)
    assert tile[:12] == b"C5T1\x00\x01\x00\x01\x01\x00\x00\x00", tile[:12]
    assert len(tile) == 12 + 131072
    pixels = decode(tile)
    assert pixels[0] == 0xF800 and pixels[1] == 0x07E0 and pixels[2] == 0x001F, [hex(p) for p in pixels[:3]]
    assert pixels[SIDE] == (1 << 11) | (3 << 5) | 2, hex(pixels[SIDE])
    assert decode(tile[12:]) == pixels
    dithered = decode(encode(Image.new("RGB", (SIDE, SIDE), (12, 12, 12))))
    assert len(set(dithered)) > 1  # a flat dark grey becomes a fine pattern
    for bad in (b"", tile[:-1], b"X" + tile[1:]):
        try:
            decode(bad)
        except ValueError:
            continue
        raise AssertionError("accepted a bad tile")
    try:
        encode(Image.new("RGB", (10, 10)))
    except ValueError:
        pass
    else:
        raise AssertionError("accepted a wrong size")
    print("tile_codec: header, RGB565, dithering, refusals passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args()
    if args.selftest:
        selftest()
    else:
        parser.print_help()
        sys.exit(1)
