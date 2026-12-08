#pragma once
// Coins for looking after the pet and walking. Games pay coins too
// (games::coinsFor()); there is one currency and one shop. Pure rules, so
// native tests include this header.
//
//   Step goal met            kGoalCoins a day, plus kStreakBonus on every
//                            kStreakEvery-th day in a row
//   Happy pet check          kHappyCoins when the pet is seen with every
//                            meter at kHappyLevel or more, once per part of
//                            the day (morning, afternoon, evening)
//   Growing up               hatching, becoming a kid, becoming an adult
#include <stdint.h>

namespace rewards {

constexpr int kGoalCoins   = 10;
constexpr int kStreakEvery = 7;
constexpr int kStreakBonus = 10;
constexpr int kHappyCoins  = 5;
constexpr int kHappyLevel  = 60;   // every meter at least this (0..100)
constexpr int kParts       = 3;    // morning, afternoon, evening

// What has been paid today, so nothing pays twice. Days are local day
// numbers (days since 1970); -1 = never.
struct Book {
  int32_t goalDay  = -1;
  int32_t happyDay = -1;
  uint8_t happyMask = 0;          // bit p = part p of happyDay already paid
};

// Part of the day for the happy check: 0 morning (6-11), 1 afternoon
// (12-16), 2 evening (17-20); -1 at night, when pets sleep and nothing pays.
inline int partOfDay(int hour) {
  if (hour >= 6 && hour < 12) return 0;
  if (hour >= 12 && hour < 17) return 1;
  if (hour >= 17 && hour < 21) return 2;
  return -1;
}

inline bool happy(int happiness, int energy, int fullness, bool sick) {
  return !sick && happiness >= kHappyLevel && energy >= kHappyLevel && fullness >= kHappyLevel;
}

// Coins for meeting today's step goal on a streak of `streak` days (today
// counted), without paying.
inline int stepGoalWorth(uint16_t streak) {
  return kGoalCoins + (streak > 0 && streak % kStreakEvery == 0 ? kStreakBonus : 0);
}
// Coins for meeting today's step goal. 0 if today already paid or the day
// is unknown.
inline int forStepGoal(Book& b, int32_t day, uint16_t streak) {
  if (day < 0 || b.goalDay == day) return 0;
  b.goalDay = day;
  return stepGoalWorth(streak);
}

// Coins for a happy pet seen now. 0 when not happy, at night, or this part
// of the day already paid.
inline int forHappy(Book& b, int32_t day, int hour, bool isHappy) {
  const int part = partOfDay(hour);
  if (!isHappy || day < 0 || part < 0) return 0;
  if (b.happyDay != day) { b.happyDay = day; b.happyMask = 0; }
  if (b.happyMask & (1u << part)) return 0;
  b.happyMask |= (uint8_t)(1u << part);
  return kHappyCoins;
}

// Coins for reaching growth stage `stage` (growth::Stage: 1 Baby = hatched,
// 2 Kid, 3 Adult). 0 for anything else.
inline int forGrowth(uint8_t stage) {
  switch (stage) {
    case 1: return 10;
    case 2: return 20;
    case 3: return 30;
    default: return 0;
  }
}

}  // namespace rewards
