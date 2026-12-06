#!/usr/bin/env python3
"""Build an icon atlas (/fs/items.pxit, /fs/icons*.pxit) from an icon strip.

    tools/make_items.py packs/items/items.json -o build/items.pxit

.pxit v1 (little-endian), read by src/ui/pixel_art.cpp:
    char     magic[4]   "PXIT"
    uint8_t  version    1
    uint8_t  size       icon edge in pixels
    uint8_t  count
    uint8_t  paletteLen colours 1..paletteLen (index 0 = transparent)
    char     names[count][16]   NUL-padded
    uint16_t palette[paletteLen]   RGB565
    uint8_t  pixels[count][size*size]
"""
import argparse
import json
import pathlib
import struct
import sys

from PIL import Image


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    spec = json.loads(args.manifest.read_text())
    size, names = int(spec["size"]), spec["order"]
    sheet = Image.open(args.manifest.parent / spec["sheet"]).convert("RGBA")
    if sheet.size != (size * len(names), size):
        sys.exit(f"sheet should be {size * len(names)}x{size}")
    px = list(sheet.getdata())
    opaque = [rgb565(r, g, b) for r, g, b, a in px if a >= 128]
    colours = sorted(set(opaque), key=opaque.count, reverse=True)
    if len(colours) > 255:
        sys.exit("more than 255 colours")
    index = {c: i + 1 for i, c in enumerate(colours)}
    out = bytearray(b"PXIT") + struct.pack("<BBBB", 1, size, len(names), len(colours))
    for n in names:
        out += n.encode()[:15].ljust(16, b"\0")
    out += b"".join(struct.pack("<H", c) for c in colours)
    w = sheet.size[0]
    for i in range(len(names)):
        for y in range(size):
            for x in range(size):
                r, g, b, a = px[y * w + i * size + x]
                out.append(0 if a < 128 else index[rgb565(r, g, b)])
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(out)
    print(f"{args.out.name}  {len(names)} icons  {len(colours)} colours")


if __name__ == "__main__":
    main()
