#!/usr/bin/env python3
"""Build /fs/animals from packs/animals/animals.json (+ optional sounds).

Output, one fact per line:
  animals/<pet_id>.txt      species facts
  animals/habitats.txt      <scene_id>=<fact>
  animals/<pet_id>.wav      call, if packs/animals/sounds/<pet_id>.* exists
Sounds are converted to 16 kHz mono 16-bit WAV, at most 3 s, with ffmpeg.
"""
import argparse
import json
import shutil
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
    (out / "habitats.txt").write_text(
        "".join(f"{k}={v.strip()}\n" for k, v in data.get("habitats", {}).items()))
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
