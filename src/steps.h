#pragma once
// Pocket step counter on the IMU. Device-wide: one count per day, kept in
// NVS ("pixel"/"stp", day in "sdy").
#include <stdint.h>

namespace steps {

void     begin();
// Raw accelerometer sample in g. Returns how many steps were just counted
// (several at once when a walking rhythm is first confirmed).
uint16_t feed(float ax, float ay, float az, uint32_t now);
// Starts a new count when the day changes. dayId < 0 means the date is unknown.
void     setDay(int32_t dayId);
uint32_t today();
void     save();

}  // namespace steps
