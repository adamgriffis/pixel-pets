# Browser simulator

Runs the real CoreS3 firmware (`src/main.cpp`, `face.cpp`, `pet_state.cpp`, …) in a
web page, so pet logic and UI can be developed without a device.

## How it works

- Emscripten compiles the firmware to WebAssembly with `-DTARGET_SIM=1`
  (see `src/target_caps.h`: CoreS3 touch UI, no camera, no voice).
- Graphics and touch come from the real M5GFX / M5Unified libraries, using their SDL
  backend. SDL draws to the page's `<canvas>`; mouse clicks become touches.
- `shim/` holds the small slice of the Arduino API the firmware uses
  (`String`, `Serial`, `millis`, `Preferences`, …). `Preferences` (NVS) is saved to
  `localStorage`, so the pet survives a reload.
- `sim_stubs.cpp` replaces the network modules (WiFi, ESP-NOW friends, parent web
  UI, web radio, Pip link) with offline versions.
- `ASYNCIFY` lets the firmware's blocking `delay()` calls yield to the browser,
  so `setup()`/`loop()` run unchanged.

## Build

```sh
git clone https://github.com/emscripten-core/emsdk.git && emsdk/emsdk install latest && emsdk/emsdk activate latest
source emsdk/emsdk_env.sh
sim/build.sh      # first build ~1 min; fetches M5GFX/M5Unified/ArduinoJson into sim/.deps
sim/serve.sh      # open http://localhost:8000
```

CI builds it on every push (`.github/workflows/sim.yml`) and attaches the page as a
downloadable artifact.

## Known gaps

- No sound yet (M5Unified's SDL speaker needs threads; the browser build has none).
- No IMU, so shake/tilt gestures can't be triggered.
- Network features show their offline/failed state.

## Portrait pixel UI

The simulator builds with `TARGET_PIXEL_UI` on, like the `visu` (CoreS3
Lite) firmware. The window is portrait (`M5GFX_ROTATION=1`): the home
screen draws upright at 240x320, and screens not yet ported to the pixel
UI draw in landscape, so they show sideways, the same as on the device.
