#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""
img2hex: convert an image to the hex stream the ESP32 print driver's
`img <W> <H>` command expects.

Usage:
  python3 tools/img2hex.py photo.png > /tmp/img.hex
  python3 tools/img2hex.py photo.png --width 384 --dither --invert

Then send it to the ESP32 (adjust the port):
  stty -F /dev/ttyUSB0 115200 raw -echo
  echo "img 384 300" > /dev/ttyUSB0
  cat /tmp/img.hex > /dev/ttyUSB0

or upload via any serial terminal that can send a text file.

Requires: pip install Pillow
"""

import argparse
import sys

try:
    from PIL import Image, ImageOps
except ImportError:
    print("Missing dependency: Pillow. Install with: pip install Pillow",
          file=sys.stderr)
    sys.exit(1)

# 4x4 Bayer matrix, matches the ESP32 firmware's test pattern
BAYER = [
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("file", help="input image (PNG, JPG, ...)")
    ap.add_argument("--width", type=int, default=384,
                    help="print width in pixels, multiple of 8 (default 384)")
    ap.add_argument("--dither", action="store_true",
                    help="Bayer dithering (recommended for photos)")
    ap.add_argument("--threshold", type=int, default=128,
                    help="brightness threshold without --dither (default 128)")
    ap.add_argument("--invert", action="store_true", help="swap black/white")
    ap.add_argument("--max-height", type=int, default=2000,
                    help="crop output if taller than this")
    args = ap.parse_args()

    img = Image.open(args.file).convert("L")
    if img.width != args.width:
        ratio = args.width / img.width
        img = img.resize((args.width, max(1, round(img.height * ratio))),
                         Image.LANCZOS)
    if img.height > args.max_height:
        img = img.crop((0, 0, img.width, args.max_height))
    if args.invert:
        img = ImageOps.invert(img)

    px = img.load()
    out = bytearray()
    for y in range(img.height):
        row = bytearray(img.width // 8)
        for x in range(img.width):
            if args.dither:
                black = px[x, y] < BAYER[y % 4][x % 4] * 16 + 8
            else:
                black = px[x, y] < args.threshold
            if black:
                row[x // 8] |= 0x80 >> (x & 7)
        out += row

    print(f"img {img.width} {img.height}", flush=True)
    sys.stdout.write(out.hex().upper())
    sys.stdout.write("\n")


if __name__ == "__main__":
    main()
