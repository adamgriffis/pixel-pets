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

// ── Rates (tests and docs read these) ─────────────────────────────────────
// Awake, device on: seconds per point lost.
constexpr uint32_t kAwakeHappinessSec = 36;    // 100 -> 0 in 60 min
constexpr uint32_t kAwakeEnergySec    = 54;    // 100 -> 0 in 90 min
constexpr uint32_t kAwakeFullnessSec  = 72;    // 100 -> 0 in 2 h
// Sleeping on screen: seconds per energy point gained.
constexpr uint32_t kSleepEnergySec    = 2;     // 0 -> 100 in ~3.3 min

// Device off (caught up from the wall clock). Daytime is 7 AM to 8 PM, the
// same hours the growth care meter uses.
constexpr uint8_t  kOffDayStartHour    = 7;
constexpr uint8_t  kOffDayEndHour      = 20;
constexpr uint32_t kOffHappinessSec    = 360;  // day: 100 -> 0 in 10 h
constexpr uint32_t kOffFullnessSec     = 468;  // day: 100 -> 0 in 13 h
constexpr uint32_t kOffEnergySec       = 720;  // day: 100 -> 0 in 20 h
constexpr uint32_t kOffEnergyRegenSec  = 180;  // night: 0 -> 100 in 5 h
// Longest gap caught up at once. Two days already empties every meter.
constexpr uint32_t kOffMaxSec          = 7u * 86400u;

// Decay needs based on elapsed time. Should be called every frame.
// Pass `sleeping=true` while the pet is sleeping on screen: energy
// regenerates, happiness and fullness are frozen.
void decayNeeds(Needs& n, uint32_t now_ms, uint32_t& last_decay_ms, bool sleeping);

// Applies the off-device rates for the local-time span [from, to). Times are
// local seconds (seconds since 1970-01-01 00:00 local wall time, so the hour
// is (t / 3600) % 24). Day hours drain happiness, fullness and energy. Night
// hours pause happiness and fullness and refill energy. Counts are taken
// from absolute time, so many short spans add up the same as one long one.
void catchUpNeeds(Needs& n, uint32_t from, uint32_t to);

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
