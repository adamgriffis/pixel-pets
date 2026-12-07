# PlatformIO pre-script: before `pio run -t buildfs/uploadfs`, builds the
# storage-partition image contents (pet packs + scenes) into .pio/fsdata.
# Normal firmware builds skip it, so they don't need Pillow.
import subprocess
import sys
from pathlib import Path

Import("env")  # noqa: F821  (provided by PlatformIO)

if {"buildfs", "uploadfs", "uploadfsota"} & set(COMMAND_LINE_TARGETS):  # noqa: F821
    root = Path(env.subst("$PROJECT_DIR"))  # noqa: F821
    out = root / ".pio" / "fsdata"
    for tool, manifest, sub in (("make_pack.py", "packs/src/sprites.json", "packs"),
                                ("make_scene.py", "packs/scenes/scenes.json", "scenes")):
        subprocess.check_call([sys.executable, str(root / "tools" / tool),
                               str(root / manifest), "-o", str(out / sub)])
    for manifest, name in (("packs/items/items.json", "items.pxit"), ("packs/icons/icons.json", "icons.pxit"),
                           ("packs/icons/icons36.json", "icons36.pxit"),
                           ("packs/hats/hats.json", "hats.pxit"),
                           ("packs/wear/eyewear.json", "eyewear.pxit"),
                           ("packs/wear/neckwear.json", "neckwear.pxit"),
                           ("packs/furniture/furniture.json", "furniture.pxit")):
        subprocess.check_call([sys.executable, str(root / "tools" / "make_items.py"),
                               str(root / manifest), "-o", str(out / name)])
    subprocess.check_call([sys.executable, str(root / "tools" / "make_animals.py"),
                           str(root / "packs/animals/animals.json"), "-o", str(out / "animals")])
