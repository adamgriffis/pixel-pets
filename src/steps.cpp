#include "steps.h"

#include <Preferences.h>
#include <math.h>
#include <string.h>
#include "games_logic.h"

namespace steps {
namespace {

uint32_t g_today = 0, g_saved = 0;
uint32_t g_goal = step_goal::kDefault;

// History blob, NVS "pixel"/"shist". Bump kHistVersion when the layout changes;
// an unknown version starts a fresh history.
constexpr uint8_t kHistVersion = 1;
struct History {
  uint8_t  version = kHistVersion;
  uint8_t  pad[3] = {};
  uint32_t counts[kHistoryDays];
  uint32_t metMask = 0;          // bit i = history day i met its goal
  uint16_t best = 0;
  uint16_t pad2 = 0;
} g_hist;

void clearHistory() {
  g_hist = History{};
  for (auto& c : g_hist.counts) c = games::kNoRecord;
}

void saveHistory() {
  Preferences p;
  if (p.begin("pixel", false)) { p.putBytes("shist", &g_hist, sizeof g_hist); p.end(); }
}

uint16_t pastRun() { return games::pastRun(g_hist.metMask); }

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
    clearHistory();
    History h;
    if (p.getBytesLength("shist") == sizeof h && p.getBytes("shist", &h, sizeof h) == sizeof h &&
        h.version == kHistVersion)
      g_hist = h;
    p.end();
  } else {
    clearHistory();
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
  if (known && dayId > g_day) {
    // Push the finished day, then a zero for each day the device was off.
    int32_t gap = dayId - g_day;
    if (gap > kHistoryDays) gap = kHistoryDays;
    for (int32_t k = 0; k < gap; ++k) {
      memmove(&g_hist.counts[1], &g_hist.counts[0], sizeof(uint32_t) * (kHistoryDays - 1));
      g_hist.metMask <<= 1;
      if (k == 0) {
        g_hist.counts[0] = g_today;
        if (step_goal::reached(g_today, g_goal)) g_hist.metMask |= 1u;
      } else {
        g_hist.counts[0] = 0;
      }
    }
    const uint16_t run = pastRun();
    if (run > g_hist.best) g_hist.best = run;
    saveHistory();
  } else if (known) {
    clearHistory();   // the clock went backwards: start over
    saveHistory();
  }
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

uint32_t history(int i) { return i >= 0 && i < kHistoryDays ? g_hist.counts[i] : games::kNoRecord; }
bool     met(int i) { return i >= 0 && i < kHistoryDays && ((g_hist.metMask >> i) & 1u); }

uint16_t streak() { return games::streak(g_hist.metMask, step_goal::reached(g_today, g_goal)); }

uint16_t bestStreak() {
  const uint16_t s = streak();
  return s > g_hist.best ? s : g_hist.best;
}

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
