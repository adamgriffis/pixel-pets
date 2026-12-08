#pragma once
// Content packs: pets (and later other content) that live in the storage
// partition instead of the firmware, so new ones can arrive over WiFi.
//
// A pet pack is one .pxpk file in /fs/packs/. The built-in bear/cat/dog are
// still drawn by face.cpp; when a pack pet is active, the renderer draws its
// sprite frames instead of the procedural head (see face.cpp).
//
// .pxpk v1/v2/v3 (little-endian), produced by tools/make_pack.py:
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
//   v3 tail:
//   char "MRPH", uint8_t morphCount, then per morph: char name[16],
//                        uint8_t weight, uint8_t hasPalette, [uint16_t palette[paletteLen]]
//   char "EGG\0", uint8_t eggPaletteLen, [uint16_t palette[], uint8_t frames (1 egg, 2 + nest),
//                        uint8_t pixels[frames][cell*cell]]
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
// Same, at scaleQ/4 x (pets draw smaller while they grow up).
void drawActiveQ(M5Canvas& c, int cx, int cy, PetState state, uint32_t now_ms, int scaleQ,
                 bool flipX = false);
bool hasState(PetState state);   // the active pack has its own frames for it
// Top of the head in the frame drawActiveQ() would draw: the topmost row that
// is at least half opaque across the middle third of the cell, as an offset
// from (cx, cy) in screen pixels.
// False when no pet is loaded.
bool headTop(PetState state, uint32_t now_ms, int scaleQ, bool flipX, int& dx, int& dy);
// A point (ax, ay) marked on the first idle frame (cell pixels, e.g. between
// the eyes), followed into the frame drawActiveQ() would draw by how far the
// head top moved. Offset from (cx, cy) in screen pixels. False with no pet.
bool followPoint(PetState state, uint32_t now_ms, int scaleQ, bool flipX, float ax, float ay,
                 int& dx, int& dy);
// Colours of the active pet: one of the pack's morphs plus a per-pet jitter.
void setSkin(uint8_t morph, uint32_t seed);

// Format v3 extras of any installed pack, by id. Loaded on first use.
uint8_t     morphsOf(const char* id, uint8_t* weights);   // 0 if not installed
const char* morphName(const char* id, uint8_t morph);
bool        hasEgg(const char* id);
void        drawEgg(M5Canvas& c, const char* id, int cx, int cy, int scaleQ);
void        drawNest(M5Canvas& c, const char* id, int cx, int cy, int scaleQ);   // same cell as the egg
// The same frame as data (64x64 indices + 256 skin colours) for the parent page.
bool        previewData(const char* id, uint8_t morph, uint32_t seed, uint16_t* pal256,
                        const uint8_t** px);
// First idle frame in a given skin (den, passport).
void        drawPetPreview(M5Canvas& c, const char* id, uint8_t morph, uint32_t seed,
                           int cx, int cy, int scaleQ);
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
