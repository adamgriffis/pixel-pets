# Content packs

New pets ship as files in the device's storage partition instead of inside the
firmware, so they can be added over WiFi without reflashing.

## Pieces

| Piece | Where |
|---|---|
| Sprite sheets + `sprites.json` (art format v1) | `packs/src/` |
| Sheet → `.pxpk` converter | `tools/make_pack.py` |
| File format, loader, renderer | `src/packs.h`, `src/packs.cpp` |
| Storage partition (8 MB LittleFS at `/fs`) | `src/storage.*`, `partitions_cores3_16MB.csv` |
| Parent page: switch pet, upload, remove | `src/packs_web.*` → `http://<pet-ip>/packs` |
| Simulator: pet menu + "Add pet (.pxpk)" | `sim/web/index.html`, `sim/sim_main.cpp` |

## Art format (v1)

One RGBA PNG per pet, 64×64 cells, drawn at 3× on the 320×240 screen. Rows are states
in a fixed order: idle (4 frames), happy (2), hungry (2), sleeping (2), sick (2).
Effects (Zzz, hearts, thought bubble) are baked into the frames.

## Build packs

```sh
pip install pillow
tools/make_pack.py packs/src/sprites.json -o build/packs   # → build/packs/<id>.pxpk (~48 KB each)
```

## Install on a pet

Parent mode on the device, then `http://<pet-ip>/packs` → **Add a pet** → pick the
`.pxpk`, then **Switch pet**. The choice is saved on the device.

In the simulator: the pet menu under the screen, or **Add pet (.pxpk)** to try a freshly
built pack (it lasts until reload).

## How the firmware uses a pack

All gameplay (needs, food, toys, games, scenes, travel) is unchanged. Only the pet's
head/face rendering is swapped: `face.cpp` calls `packs::drawActive()` instead of the
procedural `drawHead()` + face, mapping moods to sprite states:

| Firmware face | Sprite state |
|---|---|
| Sleeping, Sleepy | sleeping |
| Happy, Excited, Love, Laughing, Eating | happy |
| Sad | hungry if fullness < 30, otherwise sick |
| anything else | hungry if fullness < 20, otherwise idle |

## Notes and next steps

- **Partition change:** CoreS3 app slots went from 7.5 MB to 4 MB (firmware is ~2.7 MB)
  to make an 8 MB storage partition. The partition table can't change over OTA, so this
  had to happen before the first USB flash.
- Core2 has no storage partition; packs are simply absent there.
- Not yet: an online pack catalog (same manifest idea as OTA), pack-specific sounds,
  names in the on-device animal picker (selection is from the parent page for now).
