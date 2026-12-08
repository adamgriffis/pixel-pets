#!/usr/bin/env bash
# Build the Pixel Pets browser simulator (WebAssembly).
#
#   source /path/to/emsdk/emsdk_env.sh
#   sim/build.sh            # → sim/out/index.html + pixelpets.{js,wasm}
#   sim/serve.sh            # → http://localhost:8000
#
# Dependencies (M5GFX, M5Unified, ArduinoJson) are cloned into sim/.deps at
# pinned tags. Set SDL2_SRC=/path/to/SDL (release-2.32.x checkout) to use a
# local SDL2 instead of letting Emscripten download its port.
set -euo pipefail

SIM_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$SIM_DIR")"
DEPS="$SIM_DIR/.deps"
OUT="$SIM_DIR/out"
OBJ="$SIM_DIR/.obj"
OPT="${OPT:--O2}"

M5GFX_TAG=0.3.1
M5UNIFIED_TAG=0.3.1
ARDUINOJSON_TAG=v7.4.3

fetch() {  # name url tag
  if [ ! -d "$DEPS/$1" ]; then
    git clone -q --depth 1 --branch "$3" "$2" "$DEPS/$1"
  fi
}
mkdir -p "$DEPS" "$OUT" "$OBJ"
fetch M5GFX       https://github.com/m5stack/M5GFX.git         "$M5GFX_TAG"
fetch M5Unified   https://github.com/m5stack/M5Unified.git     "$M5UNIFIED_TAG"
fetch ArduinoJson https://github.com/bblanchon/ArduinoJson.git "$ARDUINOJSON_TAG"

if [ -n "${SDL2_SRC:-}" ]; then export EMCC_LOCAL_PORTS="sdl2=$SDL2_SRC"; fi

COMMON=(
  -std=gnu++17 "$OPT" -sUSE_SDL=2
  -DTARGET_SIM=1 -DM5GFX_BOARD=board_M5StackCoreS3 -DM5GFX_SCALE=2 -DM5GFX_ROTATION=1
  -Wno-deprecated-declarations
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0
  -I"$SIM_DIR/shim" -I"$ROOT/src"
  -I"$DEPS/M5GFX/src" -I"$DEPS/M5Unified/src" -I"$DEPS/ArduinoJson/src"
)

SRCS=(
  # firmware (same files the CoreS3 build compiles, minus network/camera/voice)
  "$ROOT/src/main.cpp"
  "$ROOT/src/face.cpp"
  "$ROOT/src/pet_state.cpp"
  "$ROOT/src/i18n.cpp"
  "$ROOT/src/needs_logic.cpp"
  "$ROOT/src/world.cpp"
  "$ROOT/src/photo_store.cpp"
  "$ROOT/src/screenshot.cpp"
  "$ROOT/src/sounds/sounds.cpp"
  "$ROOT/src/packs.cpp"
  "$ROOT/src/animals.cpp"
  "$ROOT/src/owner.cpp"
  "$ROOT/src/parent_access.cpp"
  "$ROOT/src/steps.cpp"
  "$ROOT/src/wallet.cpp"
  "$ROOT/src/notes.cpp"
  "$ROOT/src/tug_link.cpp"
  "$ROOT/src/growth_logic.cpp"
  "$ROOT/src/pets.cpp"
  "$ROOT/src/pet_names.cpp"
  "$ROOT/src/skins.cpp"
  "$ROOT/src/ui/pixel_ui.cpp"
  "$ROOT/src/ui/pixel_app.cpp"
  "$ROOT/src/ui/pixel_screens.cpp"
  "$ROOT/src/ui/pixel_social.cpp"
  "$ROOT/src/ui/pixel_pets.cpp"
  "$ROOT/src/ui/pixel_art.cpp"
  "$ROOT/src/ui/pixel_games.cpp"
  "$ROOT/src/ui/pixel_shop.cpp"
  # simulator glue
  "$SIM_DIR/sim_main.cpp"
  "$SIM_DIR/sim_platform.cpp"
  "$SIM_DIR/sim_stubs.cpp"
  "$SIM_DIR/sim_photos.cpp"
  # libraries
  "$DEPS/M5Unified/src/M5Unified.cpp"
)
while IFS= read -r f; do SRCS+=("$f"); done < <(
  find "$DEPS/M5GFX/src" -name '*.cpp' ! -name 'Panel_M5HDMI.cpp' | sort)

# Compile in parallel; each object is rebuilt only when its source is newer
# (or when the compile flags changed since the last build).
mkdir -p "$OBJ"
FLAGS_SIG="$(printf '%s\n' "${COMMON[@]}" | sha1sum | cut -c1-12)"
if [ "$(cat "$OBJ/.flags" 2>/dev/null)" != "$FLAGS_SIG" ]; then FORCE=1; fi
# Firmware/sim sources also rebuild when any of their headers changed.
NEWEST_HDR="$(find "$ROOT/src" "$SIM_DIR/shim" -name '*.h' -printf '%T@ %p\n' | sort -n | tail -1 | cut -d' ' -f2-)"
OBJS=()
pids=()
for src in "${SRCS[@]}"; do
  obj="$OBJ/$(echo "${src#"$ROOT"/}" | tr '/.' '__').o"
  OBJS+=("$obj")
  stale=
  case "$src" in "$DEPS"/*) ;; *) [ "$NEWEST_HDR" -nt "$obj" ] && stale=1 ;; esac
  if [ ! -f "$obj" ] || [ "$src" -nt "$obj" ] || [ -n "${FORCE:-}" ] || [ -n "$stale" ]; then
    em++ "${COMMON[@]}" -c "$src" -o "$obj" &
    pids+=($!)
    if [ "${#pids[@]}" -ge "$(nproc)" ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
  fi
done
for p in "${pids[@]}"; do wait "$p"; done
echo "$FLAGS_SIG" > "$OBJ/.flags"

# Content packs from packs/src, embedded into the in-memory FS at /fs/packs.
rm -rf "$OBJ/packs" "$OBJ/fs"
python3 "$ROOT/tools/make_pack.py" "$ROOT/packs/src/sprites.json" -o "$OBJ/fs/packs" >/dev/null
python3 "$ROOT/tools/make_scene.py" "$ROOT/packs/scenes/scenes.json" -o "$OBJ/fs/scenes" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/items/items.json" -o "$OBJ/fs/items.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/icons/icons.json" -o "$OBJ/fs/icons.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/icons/icons36.json" -o "$OBJ/fs/icons36.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/hats/hats.json" -o "$OBJ/fs/hats.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/wear/eyewear.json" -o "$OBJ/fs/eyewear.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/wear/neckwear.json" -o "$OBJ/fs/neckwear.pxit" >/dev/null
python3 "$ROOT/tools/make_items.py" "$ROOT/packs/furniture/furniture.json" -o "$OBJ/fs/furniture.pxit" >/dev/null
python3 "$ROOT/tools/make_animals.py" "$ROOT/packs/animals/animals.json" -o "$OBJ/fs/animals" >/dev/null

em++ "${COMMON[@]}" "${OBJS[@]}" -o "$OUT/pixelpets.js" \
  --embed-file "$OBJ/fs@/fs" \
  -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=33554432 -sSTACK_SIZE=1048576 \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToNewUTF8,ccall,FS -sFORCE_FILESYSTEM=1 \
  -sENVIRONMENT=web

# Cache-busting: a fresh query string on the js and wasm for each build.
REV="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo dev)"
git -C "$ROOT" diff --quiet HEAD -- 2>/dev/null || REV="$REV+"
BUILD_ID="$REV-$(date +%s)"
BUILT_AT="$(date -u '+%Y-%m-%d %H:%M UTC')"
sed -e "s/__BUILD__/$BUILD_ID/g" -e "s/__VERSION__/$REV, built $BUILT_AT/g" "$SIM_DIR/web/index.html" > "$OUT/index.html"
echo "Built $OUT/index.html"
