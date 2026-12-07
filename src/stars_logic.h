#pragma once
// Stars: the second currency. Games pay coins; stars come from looking after
// the pet and from walking. Pure rules, so native tests include this header.
//
//   Step goal met            kGoalStars a day, plus kStreakBonus on every
//                            kStreakEvery-th day in a row
//   Happy pet check          kHappyStars when the pet is seen with every
//                            meter at kHappyLevel or more, once per part of
//                            the day (morning, afternoon, evening)
//   Growing up               hatching, becoming a kid, becoming an adult
#include <stdint.h>

namespace stars {

constexpr int kGoalStars   = 1;
constexpr int kStreakEvery = 7;
constexpr int kStreakBonus = 2;
constexpr int kHappyStars  = 1;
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
inline const char* partName(int part) {
  static const char* const n[kParts] = {"MORNING", "AFTERNOON", "EVENING"};
  return part >= 0 && part < kParts ? n[part] : "";
}

inline bool happy(int happiness, int energy, int fullness, bool sick) {
  return !sick && happiness >= kHappyLevel && energy >= kHappyLevel && fullness >= kHappyLevel;
}

// Stars for meeting today's step goal; `streak` counts today. 0 if today
// already paid or the day is unknown.
inline int forStepGoal(Book& b, int32_t day, uint16_t streak) {
  if (day < 0 || b.goalDay == day) return 0;
  b.goalDay = day;
  return kGoalStars + (streak > 0 && streak % kStreakEvery == 0 ? kStreakBonus : 0);
}
// Preview of the above without paying (for the shop's "how to earn" text).
inline int stepGoalWorth(uint16_t streak) {
  return kGoalStars + (streak > 0 && streak % kStreakEvery == 0 ? kStreakBonus : 0);
}

// Stars for a happy pet seen now. 0 when not happy, at night, or this part
// of the day already paid.
inline int forHappy(Book& b, int32_t day, int hour, bool isHappy) {
  const int part = partOfDay(hour);
  if (!isHappy || day < 0 || part < 0) return 0;
  if (b.happyDay != day) { b.happyDay = day; b.happyMask = 0; }
  if (b.happyMask & (1u << part)) return 0;
  b.happyMask |= (uint8_t)(1u << part);
  return kHappyStars;
}

// Stars for reaching growth stage `stage` (growth::Stage: 1 Baby = hatched,
// 2 Kid, 3 Adult). 0 for anything else.
inline int forGrowth(uint8_t stage) {
  switch (stage) {
    case 1: return 2;
    case 2: return 3;
    case 3: return 5;
    default: return 0;
  }
}

}  // namespace stars
