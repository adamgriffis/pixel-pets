#!/usr/bin/env python3
"""Build .pxpk content packs from sprite sheets.

    tools/make_pack.py packs/src/sprites.json -o build/packs

sprites.json (pet-art format v1):
    {"cell": 64,
     "states": {"idle": 4, "happy": 2, "hungry": 2, "sleeping": 2, "sick": 2},
     "pets": {"gray_wolf": {"name": "Gray wolf", "sheet": "gray_wolf.png"}}}

Each sheet is an RGBA PNG: one row per state in the order above, frames
left-aligned. Pixels with alpha < 128 are transparent. Colours are reduced
to at most 255 (index 0 is transparent). Output layout: see src/packs.h.
"""
import argparse
import json
import pathlib
import struct
import sys

from PIL import Image

STATES = ["idle", "happy", "hungry", "sleeping", "sick"]
FRAME_MS = {"idle": 450, "happy": 450, "hungry": 450, "sleeping": 700, "sick": 450}
FORMAT_VERSION = 1


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def build(pet_id, meta, cell, counts, src_dir):
    if not pet_id.replace("_", "").isalnum() or not pet_id.islower() or len(pet_id) > 24:
        sys.exit(f"{pet_id}: id must be lowercase a-z, 0-9, _ (max 24)")
    sheet = Image.open(src_dir / meta["sheet"]).convert("RGBA")
    frames = []
    for row, state in enumerate(STATES):
        for col in range(counts[state]):
            box = (col * cell, row * cell, (col + 1) * cell, (row + 1) * cell)
            frames.append(sheet.crop(box))

    # Shared palette across all frames: exact RGB565 colours, most common
    # first; past 255 colours, quantise the opaque pixels.
    opaque = []
    for f in frames:
        opaque.extend(rgb565(r, g, b) for r, g, b, a in f.getdata() if a >= 128)
    colours = sorted(set(opaque), key=opaque.count, reverse=True)
    if len(colours) > 255:
        strip = Image.new("RGBA", (cell, cell * len(frames)))
        for i, f in enumerate(frames):
            strip.paste(f, (0, i * cell))
        q = strip.convert("RGB").quantize(colors=255)
        pal = q.getpalette()[: 255 * 3]
        colours = [rgb565(*pal[i * 3 : i * 3 + 3]) for i in range(255)]
        qpx = list(q.getdata())
        apx = [a for *_, a in strip.getdata()]
        pixels = bytes(0 if a < 128 else idx + 1 for idx, a in zip(qpx, apx))
    else:
        index = {c: i + 1 for i, c in enumerate(colours)}
        pixels = bytearray()
        for f in frames:
            pixels.extend(0 if a < 128 else index[rgb565(r, g, b)] for r, g, b, a in f.getdata())

    name = meta.get("name", pet_id).encode("utf-8")[:31]
    out = bytearray(b"PXPK")
    out += struct.pack("<BBBB", FORMAT_VERSION, cell, len(STATES), len(colours))
    out += pet_id.encode().ljust(24, b"\0")
    out += name.ljust(32, b"\0")
    out += bytes(counts[s] for s in STATES)
    out += b"".join(struct.pack("<H", meta.get("frame_ms", {}).get(s, FRAME_MS[s])) for s in STATES)
    out += b"".join(struct.pack("<H", c) for c in colours)
    out += pixels
    return bytes(out), len(colours)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    spec = json.loads(args.manifest.read_text())
    cell = int(spec["cell"])
    counts = {s: int(spec["states"][s]) for s in STATES}
    args.out.mkdir(parents=True, exist_ok=True)
    for pet_id, meta in spec["pets"].items():
        data, ncol = build(pet_id, meta, cell, counts, args.manifest.parent)
        (args.out / f"{pet_id}.pxpk").write_bytes(data)
        print(f"{pet_id}.pxpk  {len(data) // 1024} KB  {ncol} colours")


if __name__ == "__main__":
    main()
