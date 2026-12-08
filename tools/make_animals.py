#!/usr/bin/env python3
"""Build /fs/animals from packs/animals/animals.json (+ optional sounds).

Output, one fact per line:
  animals/<pet_id>.txt      species facts
  animals/<pet_id>.fossil   empty marker: the species is extinct ("extinct" list)
  animals/habitats.txt      <scene_id>=<fact>
  animals/<pet_id>.wav      call, if packs/animals/sounds/<pet_id>.* exists
  animals/<pet_id>.credit   album photo author and licence, from photos/CREDITS.json
  animals/<pet_id>.photo    album photo, if packs/animals/photos/<pet_id>.jpg exists:
                            uint16 width, uint16 height (little-endian), then
                            width*height RGB565 pixels, high byte first
Sounds are converted to 16 kHz mono 16-bit WAV, at most 3 s, with ffmpeg.
"""
import argparse
import json
import re
import unicodedata
import shutil
import struct
import subprocess
from pathlib import Path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("manifest")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    src = Path(a.manifest)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    data = json.loads(src.read_text())
    for pet, facts in data["pets"].items():
        (out / f"{pet}.txt").write_text("\n".join(f.strip() for f in facts) + "\n")
    for pet in data.get("extinct", []):
        if pet in data["pets"]:
            (out / f"{pet}.fossil").write_text("")
    (out / "habitats.txt").write_text(
        "".join(f"{k}={v.strip()}\n" for k, v in data.get("habitats", {}).items()))
    photos = src.parent / "photos"
    if photos.is_dir():
        from PIL import Image
        for f in sorted(photos.glob("*.jpg")):
            if f.stem not in data["pets"]:
                continue
            im = Image.open(f).convert("RGB")
            if im.size != (200, 150):
                im = im.resize((200, 150), Image.LANCZOS)
            px = bytearray(struct.pack("<HH", *im.size))
            raw = im.tobytes()
            for k in range(0, len(raw), 3):
                r, g, b = raw[k], raw[k + 1], raw[k + 2]
                v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
                px += struct.pack(">H", v)
            (out / f"{f.stem}.photo").write_bytes(bytes(px))
        credits = photos / "CREDITS.json"
        if credits.exists():
            for pid, c in json.loads(credits.read_text()).items():
                if pid in data["pets"]:
                    # The device font is ASCII: fold accents, drop notes in brackets.
                    # short_author, if given, is a shorter form that fits the card.
                    who = re.sub(r"\s*\(.*?\)", "", c.get("short_author", c["author"]))
                    who = unicodedata.normalize("NFKD", who).encode("ascii", "ignore").decode()
                    (out / f"{pid}.credit").write_text(f"PHOTO: {who}, {c['license']}\n")
    sounds = src.parent / "sounds"
    if sounds.is_dir() and shutil.which("ffmpeg"):
        for f in sorted(sounds.iterdir()):
            if f.stem in data["pets"] and f.suffix.lower() in (".wav", ".ogg", ".mp3", ".flac", ".oga"):
                subprocess.check_call(["ffmpeg", "-loglevel", "error", "-y", "-i", str(f),
                                       "-t", "3", "-ac", "1", "-ar", "16000", "-sample_fmt", "s16",
                                       "-af", "afade=t=out:st=2.6:d=0.4,loudnorm",
                                       str(out / f"{f.stem}.wav")])


if __name__ == "__main__":
    main()
