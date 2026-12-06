#!/usr/bin/env python3
"""Download freely licensed animal calls from Wikimedia Commons.

Run on a machine with internet access, then rebuild the content
(`pio run -e visu -t uploadfs`, or sim/build.sh):

    python3 tools/fetch_sounds.py            # skips pets that already have a sound
    python3 tools/fetch_sounds.py --force

Only public-domain, CC0, CC BY and CC BY-SA files are accepted. Each file's
author, license and source page are written to packs/animals/sounds/CREDITS.md,
which CC BY / BY-SA require you to keep with the content. Listen to each one
before shipping it: search results are picked automatically.

Ants and bearded dragons make almost no sound people can hear, so they keep
the built-in synthesized sounds.
"""
import argparse
import json
import re
import urllib.parse
import urllib.request
from pathlib import Path

API = "https://commons.wikimedia.org/w/api.php"
UA = "pixel-pets-content-tool/1.0 (https://github.com/adamgriffis/pixel-pets)"

# Preferred file titles first, then search queries as a fallback.
WANT = {
    "gray_wolf":       {"titles": ["File:Wolf howls.ogg"],
                        "queries": ["Canis lupus howl", "gray wolf howl"]},
    "arctic_wolf":     {"titles": [], "queries": ["arctic wolf howl", "Canis lupus arctos", "wolf howl"]},
    "red_wolf":        {"titles": [], "queries": ["red wolf howl", "Canis rufus"]},
    "bufflehead_duck": {"titles": [], "queries": ["Bucephala albeola", "bufflehead call"]},
    "prairie_dog":     {"titles": ["File:Cynomys ludovicianus barking-audio.ogg"],
                        "queries": ["Cynomys ludovicianus", "prairie dog call"]},
}
OK_LICENSE = re.compile(r"^(public domain|pd|cc0|cc[- ]by(-sa)?( \d\.\d)?)", re.I)
AUDIO = (".ogg", ".oga", ".wav", ".mp3", ".flac", ".opus")


def api(**params):
    params.update(format="json", formatversion="2")
    req = urllib.request.Request(API + "?" + urllib.parse.urlencode(params), headers={"User-Agent": UA})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def info(title):
    d = api(action="query", titles=title, prop="imageinfo", iiprop="url|extmetadata|mime")
    page = d["query"]["pages"][0]
    if "imageinfo" not in page:
        return None
    ii = page["imageinfo"][0]
    meta = ii.get("extmetadata", {})
    strip = lambda k: re.sub("<[^>]+>", "", meta.get(k, {}).get("value", "")).strip()
    return {"title": page["title"], "url": ii["url"], "page": ii.get("descriptionurl", ""),
            "license": strip("LicenseShortName"), "author": strip("Artist") or strip("Credit")}


def search(q):
    d = api(action="query", list="search", srsearch=q + " filetype:audio", srnamespace=6, srlimit=10)
    return [r["title"] for r in d["query"]["search"]]


def pick(pet):
    w = WANT[pet]
    tried = set()
    for t in w["titles"] + [t for q in w["queries"] for t in search(q)]:
        if t in tried or not t.lower().endswith(AUDIO):
            continue
        tried.add(t)
        i = info(t)
        if i and OK_LICENSE.match(i["license"]):
            return i
        if i:
            print(f"  skip {t}: license '{i['license']}'")
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    out = Path(__file__).resolve().parent.parent / "packs" / "animals" / "sounds"
    out.mkdir(parents=True, exist_ok=True)
    credits_path = out / "CREDITS.json"
    credits = json.loads(credits_path.read_text()) if credits_path.exists() else {}
    for pet in WANT:
        have = [p for p in out.glob(pet + ".*") if p.suffix.lower() in AUDIO]
        if have and not a.force:
            print(f"{pet}: already have {have[0].name}")
            continue
        print(f"{pet}: searching...")
        i = pick(pet)
        if not i:
            print(f"{pet}: nothing freely licensed found")
            continue
        ext = Path(urllib.parse.urlparse(i["url"]).path).suffix.lower()
        for p in have:
            p.unlink()
        req = urllib.request.Request(i["url"], headers={"User-Agent": UA})
        with urllib.request.urlopen(req, timeout=60) as r:
            (out / (pet + ext)).write_bytes(r.read())
        credits[pet] = i
        print(f"{pet}: {i['title']} ({i['license']}, {i['author']})")
    credits_path.write_text(json.dumps(credits, indent=2) + "\n")
    lines = ["# Animal sound credits", "", "Downloaded from Wikimedia Commons by tools/fetch_sounds.py.", ""]
    for pet, i in sorted(credits.items()):
        lines.append(f"- **{pet}**: [{i['title']}]({i['page']}) by {i['author'] or 'unknown'}, {i['license']}")
    (out / "CREDITS.md").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
