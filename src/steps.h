#pragma once
// Pocket step counter on the IMU. Device-wide: one count per day, kept in
// NVS ("pixel"/"stp", day in "sdy").
#include <stdint.h>
#include "step_goal.h"

namespace steps {

void     begin();
// Raw accelerometer sample in g. Returns how many steps were just counted
// (several at once when a walking rhythm is first confirmed).
uint16_t feed(float ax, float ay, float az, uint32_t now);
// Starts a new count when the day changes. `dayNum` is days since 1970 in
// local time (pets::localNow() / 86400); < 0 means the date is unknown.
// The finished day goes into the history (days the device was off count 0).
void     setDay(int32_t dayNum);
uint32_t today();
void     save();
// Adds steps without the IMU (the simulator's Walk button). Returns `n`.
uint16_t add(uint16_t n);

// Parent's daily goal (step_goal.h). 0 = off. Kept in NVS "pixel"/"sgl".
uint32_t goal();
void     setGoal(uint32_t g);

// Past days, newest first: history(0) = yesterday. games::kNoRecord when
// unknown. met(i) says whether that day's goal (as it was then) was met.
constexpr int kHistoryDays = 30;
uint32_t history(int i);
bool     met(int i);
// Days in a row the goal was met (today counts once met), and the record.
uint16_t streak();
uint16_t bestStreak();

}  // namespace steps
