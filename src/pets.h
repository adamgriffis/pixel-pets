#pragma once
// The pets that live on this device (design doc: "More than one pet").
// One pet is out with the kid; the others rest in the den. Each pet has its
// own species pack, name, skin and growth. Saved in NVS (namespace
// "roster") so it survives reboots on the device and reloads in the
// simulator.
#include <stdint.h>
#include "growth_logic.h"
#include "needs_logic.h"

namespace pets {

constexpr uint8_t  kMaxPets      = 8;
constexpr uint16_t kSaveVersion  = 2;   // bump when Pet or the rules change

enum Flag : uint8_t {
  kFlagNews    = 1,     // star on its den tile (grew up while away)
  kFlagGrewUp  = 2,     // play the grow-up moment when it next comes out
};

struct Pet {
  uint32_t      uid;
  char          species[25];
  char          name[16];
  growth::State g;
  Needs         needs;           // frozen while in the den
  uint8_t       morph;           // skin: which colour morph
  uint32_t      skinSeed;        // skin: per-pet jitter
  uint32_t      adoptedAt, hatchedAt, adultAt;   // local seconds, 0 = not yet
  uint16_t      foodCounts[3];   // apples, berries, fish eaten
  uint8_t       flags;
  uint8_t       growingStage;    // last stage shown to the kid
};

struct Settings {
  uint8_t      maxGrowing = 1;   // 1..3 eggs/babies/kids at once
  uint8_t      maxPets    = 5;   // 1..8
  growth::Pace pace       = growth::Pace::Easy;
};

enum class AdoptBlock : uint8_t { None, Growing, Full, NoSpecies };

// Startup: loads settings + roster. Call after packs::begin().
void begin();

uint8_t     count();
Pet*        at(uint8_t i);
int         activeIndex();       // -1 = no pet yet
Pet*        active();
// Brings pet i out: loads its species pack and skin. The caller swaps the
// live needs in and out (see main.cpp).
bool        setActive(uint8_t i);

const Settings& settings();
void        setSettings(const Settings& s);

bool        isGrowing(const Pet& p);
uint8_t     growingCount();
AdoptBlock  adoptBlock();

// New egg of `species`. Becomes the active pet. Returns nullptr when blocked.
Pet*        adopt(const char* species, uint32_t now, uint32_t seed);
// Rolls the skin and hatches the active egg.
void        hatch(Pet& p, uint32_t now, uint32_t seed);
// A new random name, not used by another pet.
void        rollName(Pet& p, uint32_t seed);
void        rename(uint8_t i, const char* name);
// Releases a pet back to the wild. The next pet (if any) comes out.
void        release(uint8_t i);

// Advances every pet to `now` (local seconds). `activeSick` is the pet
// that's out. Sets kFlagGrewUp/kFlagNews on pets that changed stage.
// Returns true if any pet changed stage.
bool        tick(uint32_t now, bool activeSick);

void        save();
// True once after the pet that's out changed outside the UI (the parent
// page released it): main.cpp then reloads the live needs.
bool        takeActiveChanged();

// Local wall-clock seconds (growth_logic's time base), 0 if the clock
// isn't set.
uint32_t    localNow();

// ── Animal album: a species card unlocks when a pet of it grows up ───────
struct AlbumEntry {
  char     species[25];
  char     byName[16];      // the pet that unlocked it
  uint32_t unlockedAt;      // local seconds
};
constexpr uint8_t kAlbumMax = 24;
uint8_t           albumCount();
const AlbumEntry* albumFind(const char* species);   // nullptr = locked
// Set when a card unlocked and the kid hasn't seen it yet.
const char*       albumNewSpecies();
void              albumSeen();

// Simulator only: moves the pets' clock forward (testing growth).
void        skipTime(uint32_t sec);
// Simulator only: the pet that's out grows up at its next tick.
void        growUpNow();

// Three species for the adopt nest, different when possible.
uint8_t     eggChoices(uint32_t seed, char out[3][25]);

// Scale (quarters) a pet is drawn at on the home screen for its stage.
int         homeScaleQ(const Pet& p);

}  // namespace pets
