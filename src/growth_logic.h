#pragma once
// Pure logic for hatching and growing up (design doc: "Pet life cycle").
// No Arduino or M5 code, so it builds and is tested on the native platform.
//
// Times are "local seconds": seconds since 1970-01-01 00:00 in the pet's
// local wall-clock time (not UTC), so the hour of day is (t / 3600) % 24.
#include <stdint.h>

namespace growth {

enum class Stage : uint8_t { Egg = 0, Baby, Kid, Adult };
enum class Pace : uint8_t { Easy = 0, Normal = 1 };
enum class Speed : uint8_t { Paused = 0, Half, Full };
enum class Care : uint8_t { Feed = 0, Play, Clean, Medicine, Bed, Count };

// ── Tuning (the design doc's numbers; tests read these too) ──────────────
constexpr uint8_t  kCareMax         = 100;
constexpr uint8_t  kCareGain        = 35;     // per real need met (3 fill it)
constexpr uint32_t kCareGapSec      = 30 * 60; // each kind counts once per 30 min
constexpr uint8_t  kFullSpeedAt     = 50;
constexpr uint8_t  kHalfSpeedAt     = 25;
constexpr uint8_t  kDayStartHour    = 7;      // the meter drains 7 AM ..
constexpr uint8_t  kDayEndHour      = 20;     // .. 8 PM only
constexpr uint32_t kBabyEndHours    = 36;     // Baby -> Kid
constexpr uint32_t kAdultHours      = 120;    // Kid -> Adult (5 days)
constexpr uint32_t kHatchRubSec     = 22;     // seconds of rubbing to hatch
constexpr uint32_t kRubStepMaxMs    = 400;    // most one rub report can add
constexpr uint8_t  kWarmthWobble    = 30;     // egg wobbles from here
constexpr uint8_t  kWarmthCrack     = 60;     // first crack
constexpr uint8_t  kWarmthCrack2    = 90;     // bigger crack

// Need thresholds that make a care action count (also used by hint text).
constexpr uint8_t  kFeedBelow       = 80;     // fullness
constexpr uint8_t  kPlayBelow       = 80;     // happiness
constexpr uint8_t  kBedBelow        = 40;     // energy

uint8_t drainPerHour(Pace p);

// First-hatch hints shown in the message strip. Each states a rule above;
// test_growth checks the rules so a change breaks the test.
constexpr const char* kHintCare  = "FEED, CLEAN AND PLAY WITH ME TO GROW!";  // needMet: Feed, Clean, Play
constexpr const char* kHintDaily = "VISIT ME EVERY DAY!";                    // the meter drains each day
constexpr const char* kHintSleep = "I GROW WHILE I SLEEP AT NIGHT.";         // no drain at night

// The growth part of a pet. Fits in the roster record.
struct State {
  Stage    stage     = Stage::Egg;
  uint8_t  warmth    = 0;          // 0..100, eggs only
  uint32_t careQ     = 0;          // care meter in point-seconds (points * 3600)
  uint32_t growthHalfSec = 0;      // growth in half-seconds of full speed
  uint32_t lastTick  = 0;          // local seconds of the last advance()
  uint32_t rubMs     = 0;          // eggs: total time rubbed, ms
  uint32_t lastCare[(int)Care::Count] = {};
};

inline uint8_t  carePoints(const State& s) { return (uint8_t)((s.careQ + 3599) / 3600); }
inline uint32_t growthMinutes(const State& s) { return s.growthHalfSec / 120; }

bool  isDaytime(uint32_t localSec);
Speed speedFor(uint8_t carePoints, bool sick);
Speed speedNow(const State& s, bool sick);
Stage stageForHours(uint32_t growthHours);

// Moves the state from s.lastTick to `now`: drains the meter during daytime
// hours and adds growth at the speed the meter allows. Eggs don't change.
// A first call (lastTick == 0) only sets the clock. Returns true when the
// stage changed (Baby -> Kid or Kid -> Adult).
bool advance(State& s, uint32_t now, Pace pace, bool sick);

// Does this care action meet a real need right now? (Before counting it.)
struct Needs3 { uint8_t happiness, energy, fullness; };
bool needMet(Care kind, const Needs3& n, bool messy, bool sick);

// Counts a care action: +kCareGain if the need was real and this kind of
// care hasn't counted in the last 30 minutes. Returns true if it counted.
bool giveCare(State& s, Care kind, const Needs3& n, bool messy, bool sick, uint32_t now);

// Eggs: `ms` more of rubbing (capped at kRubStepMaxMs, so a pause between
// rubs never counts). Returns true if the warmth went up by a whole percent.
bool warm(State& s, uint32_t ms);
bool readyToHatch(const State& s);
void hatch(State& s, uint32_t now);   // -> Baby, full care meter, growth 0

// Hours of full-speed growth left until adult (0 when adult). The Info
// screen's "grows up in about N days" comes from this.
uint32_t hoursToAdult(const State& s);
// Whole days, rounded up, for the text. 0 when adult.
uint32_t daysToAdult(const State& s);

// Local seconds for a calendar date + time (proleptic Gregorian), and back.
uint32_t localSeconds(int year, int month, int day, int hour, int minute, int second);
void     dateOf(uint32_t localSec, int& year, int& month, int& day);

}  // namespace growth
