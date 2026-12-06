#!/usr/bin/env python3
"""Build .pxpk content packs from sprite sheets.

    tools/make_pack.py packs/src/sprites.json -o build/packs

sprites.json (pet-art format v1):
    {"cell": 64,
     "states": {"idle": 4, "happy": 2, "hungry": 2, "sleeping": 2, "sick": 2},
     "pets": {"gray_wolf": {"name": "Gray wolf", "sheet": "gray_wolf.png"}}}

Optional per pet (format v3 tail):
    "morphs": [{"name": "Gray", "weight": 60},
               {"name": "Black", "weight": 20, "sheet": "morphs/gray_wolf/black.png"}]
        Real colour variants. A morph sheet is the pet's sheet with only colours
        changed; the first entry is the natural colours (no sheet).
    "egg": "eggs/wolf.png"   64x64 egg sprite shown before hatching.
    "nest": "eggs/nest.png"  optional nest drawn over the egg's lower part
                             (64 wide, bottom-aligned in the cell).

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

# Order matches packs::PetState. The first five are required; the rest
# (pet-art v2) are optional and fall back to a core state on the device.
STATES = ["idle", "happy", "hungry", "sleeping", "sick",
          "eating", "playing", "bath", "laughing", "walk", "sad"]
CORE = 5
FRAME_MS = {"idle": 450, "happy": 450, "hungry": 450, "sleeping": 700, "sick": 450,
            "eating": 180, "playing": 140, "bath": 260, "laughing": 160, "walk": 150, "sad": 600}


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def build(pet_id, meta, cell, counts, order, src_dir):
    if not pet_id.replace("_", "").isalnum() or not pet_id.islower() or len(pet_id) > 24:
        sys.exit(f"{pet_id}: id must be lowercase a-z, 0-9, _ (max 24)")
    rows = order  # sheet rows, in the manifest's order

    def frames_of(sheet):
        out = []
        for state in STATES:
            if counts.get(state, 0) == 0:
                continue
            row = rows.index(state)
            for col in range(counts[state]):
                box = (col * cell, row * cell, (col + 1) * cell, (row + 1) * cell)
                out.append(sheet.crop(box))
        return out

    frames = frames_of(Image.open(src_dir / meta["sheet"]).convert("RGBA"))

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
    nstates = CORE if all(counts.get(s, 0) == 0 for s in STATES[CORE:]) else len(STATES)
    version = 1 if nstates == CORE else 2
    out += struct.pack("<BBBB", version, cell, nstates, len(colours))
    out += pet_id.encode().ljust(24, b"\0")
    out += name.ljust(32, b"\0")
    out += bytes(counts.get(s, 0) for s in STATES[:nstates])
    out += b"".join(struct.pack("<H", meta.get("frame_ms", {}).get(s, FRAME_MS[s])) for s in STATES[:nstates])
    out += b"".join(struct.pack("<H", c) for c in colours)
    out += pixels
    tail = build_tail(meta, frames_of, pixels, len(colours), cell, src_dir)
    if tail:
        out[4] = 3
        out += tail
    return bytes(out), len(colours)


def morph_palette(base_pixels, morph_frames, ncol):
    """Palette for a morph sheet: each base palette index takes the colour the
    morph sheet has most often at that index's pixels."""
    votes = [dict() for _ in range(ncol + 1)]
    flat = []
    for f in morph_frames:
        flat.extend(rgb565(r, g, b) for r, g, b, a in f.getdata())
    for idx, c in zip(base_pixels, flat):
        if idx:
            votes[idx][c] = votes[idx].get(c, 0) + 1
    pal = []
    for i in range(1, ncol + 1):
        pal.append(max(votes[i], key=votes[i].get) if votes[i] else 0)
    return pal


def build_tail(meta, frames_of, base_pixels, ncol, cell, src_dir):
    """Format v3 tail: colour morphs and the egg. Empty when the pet has neither."""
    morphs = meta.get("morphs")
    egg = meta.get("egg")
    if not morphs and not egg:
        return b""
    tail = bytearray(b"MRPH")
    morphs = morphs or [{"name": "Natural", "weight": 1}]
    if len(morphs) > 8:
        sys.exit("at most 8 morphs")
    tail.append(len(morphs))
    for m in morphs:
        tail += m["name"].encode("utf-8")[:15].ljust(16, b"\0")
        tail.append(max(1, min(255, int(m.get("weight", 1)))))
        if "sheet" in m:
            sheet = Image.open(src_dir / m["sheet"]).convert("RGBA")
            pal = morph_palette(base_pixels, frames_of(sheet), ncol)
        else:
            pal = None
        tail.append(1 if pal else 0)
        if pal:
            tail += b"".join(struct.pack("<H", c) for c in pal)
    tail += b"EGG\0"
    if egg:
        imgs = [Image.open(src_dir / egg).convert("RGBA")]
        if meta.get("nest"):
            nest = Image.open(src_dir / meta["nest"]).convert("RGBA")
            frame = Image.new("RGBA", (cell, cell))
            frame.paste(nest, (0, cell - nest.size[1]))
            imgs.append(frame)
        for img in imgs:
            if img.size != (cell, cell):
                sys.exit(f"egg {egg} must be {cell}x{cell}")
        px = [rgb565(r, g, b) if a >= 128 else None for img in imgs for r, g, b, a in img.getdata()]
        cols = sorted({c for c in px if c is not None}, key=lambda c: -px.count(c))
        if len(cols) > 255:
            sys.exit(f"egg {egg} has more than 255 colours")
        index = {c: i + 1 for i, c in enumerate(cols)}
        tail.append(len(cols))
        tail += b"".join(struct.pack("<H", c) for c in cols)
        tail.append(len(imgs))
        tail += bytes(0 if c is None else index[c] for c in px)
    else:
        tail.append(0)
    return bytes(tail)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    spec = json.loads(args.manifest.read_text())
    cell = int(spec["cell"])
    order = list(spec["states"].keys())
    unknown = [s for s in order if s not in STATES]
    if unknown:
        sys.exit(f"unknown states: {unknown}")
    counts = {s: int(spec["states"].get(s, 0)) for s in STATES}
    if any(counts[s] == 0 for s in STATES[:CORE]):
        sys.exit("idle, happy, hungry, sleeping and sick need frames")
    args.out.mkdir(parents=True, exist_ok=True)
    for pet_id, meta in spec["pets"].items():
        data, ncol = build(pet_id, meta, cell, counts, order, args.manifest.parent)
        (args.out / f"{pet_id}.pxpk").write_bytes(data)
        print(f"{pet_id}.pxpk  {len(data) // 1024} KB  {ncol} colours")


if __name__ == "__main__":
    main()
