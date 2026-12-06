#!/usr/bin/env python3
"""Build .pxsc scene backgrounds from PNGs.

    tools/make_scene.py packs/scenes/scenes.json -o build/scenes

.pxsc v1 (little-endian), read by src/ui/pixel_art.cpp:
    char     magic[4]   "PXSC"
    uint8_t  version    1
    uint8_t  reserved
    uint16_t w, h
    uint16_t paletteLen (1..256)
    uint16_t palette[paletteLen]   RGB565
    uint8_t  pixels[w*h]           palette indices, row by row
"""
import argparse
import json
import pathlib
import struct
import sys

from PIL import Image


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def build(path, size):
    im = Image.open(path).convert("RGB")
    if im.size != tuple(size):
        sys.exit(f"{path}: expected {size[0]}x{size[1]}, got {im.size[0]}x{im.size[1]}")
    q = im.quantize(colors=256, method=Image.Quantize.MEDIANCUT) if len(im.getcolors(1 << 24)) > 256 else None
    if q is None:
        colours = sorted({c for _, c in im.getcolors(256)})
        index = {c: i for i, c in enumerate(colours)}
        pixels = bytes(index[c] for c in im.getdata())
        pal = [rgb565(*c) for c in colours]
    else:
        n = len(q.getcolors(256))
        flat = q.getpalette()[: n * 3]
        pal = [rgb565(*flat[i * 3 : i * 3 + 3]) for i in range(n)]
        pixels = bytes(q.getdata())
    out = bytearray(b"PXSC")
    out += struct.pack("<BBHHH", 1, 0, size[0], size[1], len(pal))
    out += b"".join(struct.pack("<H", c) for c in pal)
    out += pixels
    return bytes(out), len(pal)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    spec = json.loads(args.manifest.read_text())
    args.out.mkdir(parents=True, exist_ok=True)
    for sid, meta in spec["scenes"].items():
        data, n = build(args.manifest.parent / meta["file"], spec["size"])
        (args.out / f"{sid}.pxsc").write_bytes(data)
        print(f"{sid}.pxsc  {len(data) // 1024} KB  {n} colours")


if __name__ == "__main__":
    main()
