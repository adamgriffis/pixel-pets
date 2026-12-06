#include "growth_logic.h"

namespace growth {

namespace {
constexpr uint32_t kQ = 3600;   // care point-seconds per point
constexpr uint32_t kBabyEndHalf = kBabyEndHours * 3600u * 2u;
constexpr uint32_t kAdultHalf   = kAdultHours * 3600u * 2u;

uint32_t hourOf(uint32_t t) { return (t / 3600u) % 24u; }

// Next 7:00 or 20:00 strictly after t.
uint32_t nextBoundary(uint32_t t) {
  const uint32_t dayStart = t - t % 86400u;
  const uint32_t a = dayStart + kDayStartHour * 3600u;
  const uint32_t b = dayStart + kDayEndHour * 3600u;
  if (t < a) return a;
  if (t < b) return b;
  return dayStart + 86400u + kDayStartHour * 3600u;
}
}  // namespace

uint8_t drainPerHour(Pace p) { return p == Pace::Normal ? 5 : 3; }

bool isDaytime(uint32_t t) {
  const uint32_t h = hourOf(t);
  return h >= kDayStartHour && h < kDayEndHour;
}

Speed speedFor(uint8_t care, bool sick) {
  if (sick) return Speed::Paused;
  if (care >= kFullSpeedAt) return Speed::Full;
  if (care >= kHalfSpeedAt) return Speed::Half;
  return Speed::Paused;
}

Speed speedNow(const State& s, bool sick) { return speedFor(carePoints(s), sick); }

Stage stageForHours(uint32_t h) {
  if (h < kBabyEndHours) return Stage::Baby;
  if (h < kAdultHours)   return Stage::Kid;
  return Stage::Adult;
}

static Stage stageForHalf(uint32_t half) {
  if (half < kBabyEndHalf) return Stage::Baby;
  if (half < kAdultHalf)   return Stage::Kid;
  return Stage::Adult;
}

bool advance(State& s, uint32_t now, Pace pace, bool sick) {
  if (s.lastTick == 0 || now <= s.lastTick) {
    if (s.lastTick == 0) s.lastTick = now;
    return false;
  }
  if (s.stage == Stage::Egg) { s.lastTick = now; return false; }
  const Stage before = s.stage;
  const uint32_t drain = drainPerHour(pace);   // point-seconds per second
  uint32_t t = s.lastTick;
  while (t < now) {
    const bool day = isDaytime(t);
    uint32_t end = nextBoundary(t);
    if (end > now) end = now;
    // Stop where the meter falls into a slower band.
    if (day && s.careQ > 0) {
      uint32_t th = 0;
      if (s.careQ >= kFullSpeedAt * kQ)      th = kFullSpeedAt * kQ;
      else if (s.careQ >= kHalfSpeedAt * kQ) th = kHalfSpeedAt * kQ;
      // Smallest n with careQ - n*drain < th.
      const uint32_t n = (s.careQ - th) / drain + 1;
      if (t + n < end) end = t + n;
    }
    const uint32_t dt = end - t;
    // Speed for this segment: the band at its start (the meter only falls).
    const Speed sp = speedFor((uint8_t)(s.careQ >= kFullSpeedAt * kQ ? kFullSpeedAt
                                       : s.careQ >= kHalfSpeedAt * kQ ? kHalfSpeedAt : 0), sick);
    if (sp == Speed::Full) s.growthHalfSec += 2 * dt;
    else if (sp == Speed::Half) s.growthHalfSec += dt;
    if (day) s.careQ = s.careQ > drain * dt ? s.careQ - drain * dt : 0;
    t = end;
  }
  s.lastTick = now;
  if (s.stage != Stage::Adult) s.stage = stageForHalf(s.growthHalfSec);
  return s.stage != before;
}

bool needMet(Care kind, const Needs3& n, bool messy, bool sick) {
  switch (kind) {
    case Care::Feed:     return n.fullness < kFeedBelow;
    case Care::Play:     return n.happiness < kPlayBelow;
    case Care::Clean:    return messy;
    case Care::Medicine: return sick;
    case Care::Bed:      return n.energy < kBedBelow;
    default:             return false;
  }
}

bool giveCare(State& s, Care kind, const Needs3& n, bool messy, bool sick, uint32_t now) {
  if (s.stage == Stage::Egg || kind >= Care::Count) return false;
  if (!needMet(kind, n, messy, sick)) return false;
  uint32_t& last = s.lastCare[(int)kind];
  if (last != 0 && now < last + kCareGapSec) return false;
  last = now;
  const uint32_t max = (uint32_t)kCareMax * kQ;
  s.careQ = s.careQ + kCareGain * kQ > max ? max : s.careQ + kCareGain * kQ;
  return true;
}

bool warm(State& s, uint32_t ms) {
  if (s.stage != Stage::Egg || s.warmth >= 100 || ms == 0) return false;
  s.rubMs += ms > kRubStepMaxMs ? kRubStepMaxMs : ms;
  const uint32_t w = s.rubMs * 100u / (kHatchRubSec * 1000u);
  const uint8_t before = s.warmth;
  s.warmth = (uint8_t)(w > 100 ? 100 : w);
  return s.warmth != before;
}

bool readyToHatch(const State& s) { return s.stage == Stage::Egg && s.warmth >= 100; }

void hatch(State& s, uint32_t now) {
  s.stage = Stage::Baby;
  s.warmth = 100;
  s.careQ = (uint32_t)kCareMax * kQ;
  s.growthHalfSec = 0;
  s.lastTick = now;
  for (auto& c : s.lastCare) c = 0;
}

uint32_t hoursToAdult(const State& s) {
  if (s.stage == Stage::Adult || s.growthHalfSec >= kAdultHalf) return 0;
  return (kAdultHalf - s.growthHalfSec + 7199) / 7200;
}

uint32_t daysToAdult(const State& s) { return (hoursToAdult(s) + 23) / 24; }

uint32_t localSeconds(int y, int m, int d, int hh, int mm, int ss) {
  // days_from_civil (Howard Hinnant).
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = (long)era * 146097 + (long)doe - 719468;
  return (uint32_t)(days * 86400L + hh * 3600L + mm * 60L + ss);
}

void dateOf(uint32_t t, int& y, int& m, int& d) {
  // civil_from_days (Howard Hinnant).
  const long z = (long)(t / 86400u) + 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400 + (m <= 2));
}

}  // namespace growth
