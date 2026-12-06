#pragma once
#include <stdint.h>

// Pure-logic core of the pet's needs system. Deliberately Arduino/M5-free
// so it can be unit-tested on the native PIO platform without hardware
// stubs. `pet_state.h` re-exports the struct + functions for the rest of
// the firmware.

struct Needs {
  uint8_t happiness;
  uint8_t energy;
  uint8_t fullness;
};

// Lowest of the three (with happiness weighted slightly stronger) is what
// drives the default face mapping in main.
uint8_t computeMood(const Needs& n);

// Decay needs based on elapsed time. Should be called every frame.
// Pass `sleeping=true` while the pet is sleeping (energy regenerates,
// other needs decay slower).
void decayNeeds(Needs& n, uint32_t now_ms, uint32_t& last_decay_ms, bool sleeping);

// ─── Energy rules ───────────────────────────────────────────────────────────
// One place for the energy numbers, so the menu tiles, the actions and the
// tests all use the same values.
namespace energy {
constexpr uint8_t kTiredBelow = 25;  // "I'M SLEEPY" and a yawn
constexpr uint8_t kNapBelow   = 10;  // falls asleep on its own
constexpr uint8_t kNapUntil   = 30;  // a nap lasts until energy is back here

struct Activity { uint8_t cost; uint8_t minEnergy; };
// A few minutes of play before the pet gets tired. Each activity stops
// before it can push the pet under kNapBelow, so it says it is tired
// instead of nodding off in the middle of a game.
constexpr Activity kPlay   {2, 15};
constexpr Activity kGame   {4, 15};
constexpr Activity kGather {2, 12};

inline bool canDo(const Activity& a, uint8_t e) { return e >= a.minEnergy; }

// Napping has hysteresis: the pet nods off under kNapBelow and stays asleep
// until it has recovered to kNapUntil, so it does not flicker awake and
// asleep around one threshold.
inline bool napping(bool wasNapping, uint8_t e) {
  return e < kNapBelow || (wasNapping && e < kNapUntil);
}
}  // namespace energy
