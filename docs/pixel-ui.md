# Pixel UI (portrait keychain style)

`TARGET_PIXEL_UI` (on for `visu` and the simulator) replaces the landscape
renderer with the portrait 240x320 UI in `src/ui/`:

| File | What |
|---|---|
| `pixel_ui.*` | Kit: Silkscreen font, icons, status bar, heart meter, bubble, strip, nav bar, tile panels |
| `pixel_art.*` | Scene backgrounds (`/fs/scenes/*.pxsc`), item icons |
| `pixel_app.*` | Router, home screen, care animations, particles, pixel-wipe transitions |
| `pixel_screens.cpp` | Treat-catch game, settings, pet picker, travel picker |
| `pixel_games.cpp` | Games picker and the mini-games ([games.md](games.md)) |
| `pixel_shop.cpp` | Shop and My Stuff (hats, glasses, neckwear, toys, furniture; one coin currency) |

`main.cpp` builds a `pixel_app::View` each frame and carries out the
`Command`s the UI returns (feed, play, clean, settings changes, …), then
calls `pixel_app::animate()` / `say()` to show the result.

## Step goal

The IMU step counter (`src/steps.*`) keeps one count per day. A parent sets a
daily goal on the `/pets` page (NVS `pixel`/`sgl`, default 3000, 0 = off).
The home screen draws a ring at the top right that fills clockwise toward the
goal and turns gold with a trophy when it is met. Tapping the ring shows the
count in the message strip. Crossing the goal plays a cheer once a day. Every
500 steps still earns a berry. `src/step_goal.h` holds the shared math and is
tested in `test/test_step_goal`. In the simulator, the Step goal box and the
Walk button stand in for the parent page and the IMU.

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
`src/target_caps.h`. For the full first-day test pass, see
[hardware-checklist.md](hardware-checklist.md).
