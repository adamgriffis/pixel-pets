#include "steps.h"

#include <Preferences.h>
#include <math.h>

namespace steps {
namespace {

uint32_t g_today = 0, g_saved = 0;
uint32_t g_goal = step_goal::kDefault;
int32_t  g_day = -1;

float    g_smooth = 1.0f;
bool     g_high = false;
uint32_t g_lastStepMs = 0;
// Steps are held back until four land in a steady rhythm, so a single bump
// or a shake doesn't count as walking.
uint8_t  g_pending = 0;
bool     g_walking = false;

constexpr float    kHigh = 1.12f, kLow = 1.02f;
constexpr uint32_t kMinGapMs = 260, kMaxGapMs = 1600;
constexpr uint8_t  kConfirm = 4;

}  // namespace

void begin() {
  Preferences p;
  if (p.begin("pixel", true)) {
    g_today = p.getUInt("stp", 0);
    g_day   = p.getInt("sdy", -1);
    g_goal  = step_goal::clamp(p.getUInt("sgl", step_goal::kDefault));
    p.end();
  }
  g_saved = g_today;
}

void save() {
  if (g_saved == g_today) return;
  Preferences p;
  if (p.begin("pixel", false)) {
    p.putUInt("stp", g_today);
    p.putInt("sdy", g_day);
    p.end();
  }
  g_saved = g_today;
}

void setDay(int32_t dayId) {
  if (dayId < 0 || dayId == g_day) return;
  const bool known = g_day >= 0;
  g_day = dayId;
  if (known) g_today = 0;
  g_saved = g_today + 1;   // force a write of the new day
  save();
}

uint32_t today() { return g_today; }

uint16_t add(uint16_t n) {
  g_today += n;
  if (g_today - g_saved >= 100) save();
  return n;
}

uint32_t goal() { return g_goal; }

void setGoal(uint32_t g) {
  g_goal = step_goal::clamp(g);
  Preferences p;
  if (p.begin("pixel", false)) {
    p.putUInt("sgl", g_goal);
    p.end();
  }
}

uint16_t feed(float ax, float ay, float az, uint32_t now) {
  const float mag = sqrtf(ax * ax + ay * ay + az * az);
  g_smooth += (mag - g_smooth) * 0.35f;
  uint16_t added = 0;
  if (!g_high && g_smooth > kHigh) {
    g_high = true;
    const uint32_t gap = now - g_lastStepMs;
    if (gap < kMinGapMs) return 0;
    g_lastStepMs = now;
    if (gap > kMaxGapMs) { g_walking = false; g_pending = 1; return 0; }
    if (g_walking) {
      added = 1;
    } else if (++g_pending >= kConfirm) {
      g_walking = true;
      added = g_pending;
      g_pending = 0;
    }
  } else if (g_high && g_smooth < kLow) {
    g_high = false;
  }
  g_today += added;
  if (g_today - g_saved >= 100) save();
  return added;
}

}  // namespace steps
