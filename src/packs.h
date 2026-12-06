#pragma once
// Content packs: pets (and later other content) that live in the storage
// partition instead of the firmware, so new ones can arrive over WiFi.
//
// A pet pack is one .pxpk file in /fs/packs/. The built-in bear/cat/dog are
// still drawn by face.cpp; when a pack pet is active, the renderer draws its
// sprite frames instead of the procedural head (see face.cpp).
//
// .pxpk v1/v2 (little-endian), produced by tools/make_pack.py:
//   char     magic[4]    "PXPK"
//   uint8_t  version     1 (5 states) or 2 (up to kPackStateCount states;
//                        the first 5 must have frames, the rest may be 0)
//   uint8_t  cell        frame edge in pixels (64)
//   uint8_t  stateCount  kPackStateCount
//   uint8_t  paletteLen  colours 1..paletteLen (index 0 = transparent)
//   char     id[24]      NUL-padded, [a-z0-9_]
//   char     name[32]    NUL-padded UTF-8 display name
//   uint8_t  frames[stateCount]
//   uint16_t frameMs[stateCount]
//   uint16_t palette[paletteLen]   RGB565
//   uint8_t  pixels[]    cell*cell palette indices per frame, states in
//                        order, frames in order within a state
#include <Arduino.h>
#include <M5Unified.h>

namespace packs {

enum class PetState : uint8_t {
  Idle = 0, Happy, Hungry, Sleeping, Sick,          // v1, always present
  Eating, Playing, Bath, Laughing, Walk, Sad,       // v2, optional
};
constexpr uint8_t kPackStateCount = 11;
constexpr uint8_t kPackCoreStates = 5;
constexpr uint8_t kMaxPacks       = 32;

struct PackInfo {
  char id[25];
  char name[33];
};

// Scans /fs/packs. Cheap (reads headers only). Call after storage::begin().
void    scan();
uint8_t count();
const PackInfo* info(uint8_t i);

// The pack pet the child plays with, or "" for a built-in animal. Persisted
// in NVS. Setting it loads the pack's frames into RAM (~50 KB).
const char* activeId();
bool        setActive(const char* id);   // "" → back to the built-in animal
bool        hasActivePet();              // active and loaded
const char* activeName();

// Draws the active pet's current frame for `state`, centred on (cx, cy),
// at `scale`x. Animates from now_ms using the pack's frame timing.
// A missing optional state falls back to a core one (Eating → Happy, …).
// `flipX` mirrors the sprite (Walk faces right; flip it to walk left).
void drawActive(M5Canvas& c, int cx, int cy, PetState state, uint32_t now_ms, int scale = 3,
                bool flipX = false);
bool hasState(PetState state);   // the active pack has its own frames for it
// First idle frame of installed pack `i` (for pickers). Cached after first use.
void drawPreview(M5Canvas& c, uint8_t i, int cx, int cy, int scale = 1);

// Validates a complete .pxpk image and writes it to /fs/packs/<id>.pxpk.
// Used by the parent page upload. Returns false with a reason in lastError().
bool        installFromFile(const char* tmpPath);
bool        remove(const char* id);
const char* lastError();

// Startup: mounts storage, scans, reloads the persisted active pack.
void begin();

}  // namespace packs
