# Pixel UI (portrait keychain style)

`TARGET_PIXEL_UI` (on for `visu` and the simulator) replaces the landscape
renderer with the portrait 240x320 UI in `src/ui/`:

| File | What |
|---|---|
| `pixel_ui.*` | Kit: Silkscreen font, icons, status bar, heart meter, bubble, strip, nav bar, tile panels |
| `pixel_art.*` | Scene backgrounds (`/fs/scenes/*.pxsc`), item icons |
| `pixel_app.*` | Router, home screen, care animations, particles, pixel-wipe transitions |
| `pixel_screens.cpp` | Treat-catch game, settings, pet picker, travel picker |

`main.cpp` builds a `pixel_app::View` each frame and carries out the
`Command`s the UI returns (feed, play, clean, settings changes, …), then
calls `pixel_app::animate()` / `say()` to show the result.

## Content

- Pets: `packs/src/` → `tools/make_pack.py` → `/fs/packs/*.pxpk` (format v2 adds
  optional eating / playing / bath / laughing / walk / sad rows).
- Scenes: `packs/scenes/` → `tools/make_scene.py` → `/fs/scenes/*.pxsc`. A scene
  `<id>_night` is used at night instead of tinting `<id>`.

## Flashing a CoreS3 Lite

```sh
pip install pillow
pio run -e visu -t upload      # firmware
pio run -e visu -t uploadfs    # pets + scenes into the storage partition
```

If the screen is upside down, set `TARGET_PORTRAIT_ROTATION` to 2 in
`src/target_caps.h`.
