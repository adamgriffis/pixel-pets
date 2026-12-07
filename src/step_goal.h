#pragma once
// Daily step goal: pure logic shared by the home-screen ring, the parent page
// and the goal celebration. No hardware, so native tests can include it.
#include <stdint.h>

namespace step_goal {

constexpr uint32_t kDefault = 3000;   // steps a day; parents change it on /pets
constexpr uint32_t kMax     = 30000;
constexpr uint32_t kMin     = 500;    // below this (but not 0) rounds up to kMin

// 0 turns the goal off. Anything else lands in kMin..kMax.
inline uint32_t clamp(int64_t g) {
  if (g <= 0) return 0;
  if (g < (int64_t)kMin) return kMin;
  if (g > (int64_t)kMax) return kMax;
  return (uint32_t)g;
}

// Progress toward the goal in thousandths, capped at 1000. 0 when off.
inline uint16_t permille(uint32_t steps, uint32_t goal) {
  if (!goal) return 0;
  if (steps >= goal) return 1000;
  return (uint16_t)((uint64_t)steps * 1000 / goal);
}

inline bool reached(uint32_t steps, uint32_t goal) { return goal && steps >= goal; }

// True when adding `added` steps took today's count over the goal.
inline bool justReached(uint32_t total, uint16_t added, uint32_t goal) {
  return goal && total >= goal && (total < added || total - added < goal);
}

}  // namespace step_goal
