// Unit tests for src/growth_logic.{h,cpp}: hatching, the care meter and
// growing up. Native platform, no hardware:
//
//     pio test -e native -f test_growth
//
// The routine tests replay a whole week minute by minute, the way the
// firmware calls advance() while the device is on and after it wakes up.

#include <unity.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include "../src/growth_logic.h"
#include "../src/growth_logic.cpp"

using namespace growth;

static const uint32_t kDay0 = localSeconds(2026, 12, 7, 0, 0, 0);
static uint32_t at(int day, int hour, int minute = 0) {
  return kDay0 + (uint32_t)day * 86400u + hour * 3600u + minute * 60u;
}

static State hatched(uint32_t t) {
  State s;
  s.lastTick = t;
  while (!readyToHatch(s)) warm(s, 250);
  hatch(s, t);
  return s;
}

// One visit: the kid feeds, plays and cleans. Needs are low enough that
// every action meets a real need.
static void visit(State& s, uint32_t t, Pace p) {
  advance(s, t, p, false);
  const Needs3 low{50, 50, 50};
  giveCare(s, Care::Feed, low, true, false, t);
  giveCare(s, Care::Play, low, true, false, t);
  giveCare(s, Care::Clean, low, true, false, t);
}

// Days (as a fraction) until adult for a routine of visit hours per day.
// Returns -1 if not adult within maxDays.
static float daysToGrowUp(Pace p, const int* hours, int n, int maxDays = 14) {
  State s = hatched(at(0, 7));
  const uint32_t start = s.lastTick;
  for (int d = 0; d < maxDays; ++d) {
    for (int h = 0; h < 24; ++h) {
      for (int m = 0; m < 60; m += 10) {
        const uint32_t t = at(d, h, m);
        if (t <= start) continue;
        advance(s, t, p, false);
        if (s.stage == Stage::Adult) return (t - start) / 86400.0f;
        if (m == 0) for (int i = 0; i < n; ++i) if (hours[i] == h) visit(s, t, p);
      }
    }
  }
  return -1;
}

// ── Basics ────────────────────────────────────────────────────────────────

void test_daytime_window(void) {
  TEST_ASSERT_FALSE(isDaytime(at(0, 6, 59)));
  TEST_ASSERT_TRUE(isDaytime(at(0, 7)));
  TEST_ASSERT_TRUE(isDaytime(at(0, 19, 59)));
  TEST_ASSERT_FALSE(isDaytime(at(0, 20)));
}

void test_speed_bands(void) {
  TEST_ASSERT_EQUAL(Speed::Full, speedFor(kFullSpeedAt, false));
  TEST_ASSERT_EQUAL(Speed::Half, speedFor(kFullSpeedAt - 1, false));
  TEST_ASSERT_EQUAL(Speed::Half, speedFor(kHalfSpeedAt, false));
  TEST_ASSERT_EQUAL(Speed::Paused, speedFor(kHalfSpeedAt - 1, false));
  TEST_ASSERT_EQUAL(Speed::Paused, speedFor(100, true));
}

// Adam: hatching takes 30 to 60 seconds of rubbing, no waiting.
void test_egg_hatches_after_30_to_60_seconds_of_rubbing(void) {
  State s;
  uint32_t ms = 0;
  while (!readyToHatch(s)) { warm(s, 250); ms += 250; }   // a rub report every 250 ms
  TEST_ASSERT_TRUE(ms >= 30000 && ms <= 60000);
  TEST_ASSERT_EQUAL(kHatchRubSec * 1000u, ms);
}

void test_pauses_between_rubs_do_not_warm(void) {
  State s;
  warm(s, 3600u * 1000u);   // an hour since the last rub counts as one short rub
  TEST_ASSERT_EQUAL(kRubStepMaxMs, s.rubMs);
  TEST_ASSERT_FALSE(warm(s, 0));
  State idle;
  TEST_ASSERT_FALSE(readyToHatch(idle));   // no rubbing, no hatching
}

void test_egg_does_not_grow(void) {
  State s;
  s.lastTick = at(0, 7);
  advance(s, at(3, 7), Pace::Easy, false);
  TEST_ASSERT_EQUAL(Stage::Egg, s.stage);
  TEST_ASSERT_EQUAL_UINT32(0, s.growthHalfSec);
}

void test_hatch_starts_full(void) {
  State s = hatched(at(0, 7));
  TEST_ASSERT_EQUAL(Stage::Baby, s.stage);
  TEST_ASSERT_EQUAL_UINT8(100, carePoints(s));
  TEST_ASSERT_EQUAL_UINT32(kAdultHours, hoursToAdult(s));
  TEST_ASSERT_EQUAL_UINT32(5, daysToAdult(s));
}

void test_care_needs_a_real_need(void) {
  State s = hatched(at(0, 7));
  s.careQ = 40 * 3600;
  const Needs3 full{100, 100, 100};
  TEST_ASSERT_FALSE(giveCare(s, Care::Feed, full, false, false, at(0, 8)));
  TEST_ASSERT_FALSE(giveCare(s, Care::Clean, full, false, false, at(0, 8)));
  const Needs3 hungry{100, 100, kFeedBelow - 1};
  TEST_ASSERT_TRUE(giveCare(s, Care::Feed, hungry, false, false, at(0, 8)));
  TEST_ASSERT_EQUAL_UINT8(40 + kCareGain, carePoints(s));
}

void test_same_care_counts_once_per_gap(void) {
  State s = hatched(at(0, 7));
  s.careQ = 0;
  const Needs3 low{10, 10, 10};
  TEST_ASSERT_TRUE(giveCare(s, Care::Feed, low, false, false, at(0, 8)));
  TEST_ASSERT_FALSE(giveCare(s, Care::Feed, low, false, false, at(0, 8, 29)));
  TEST_ASSERT_TRUE(giveCare(s, Care::Play, low, false, false, at(0, 8, 29)));
  TEST_ASSERT_TRUE(giveCare(s, Care::Feed, low, false, false, at(0, 8, 30)));
}

void test_meter_drains_by_day_not_night(void) {
  State s = hatched(at(0, 7));
  s.lastTick = at(0, 7);
  advance(s, at(0, 17), Pace::Normal, false);         // 10 daytime hours
  TEST_ASSERT_EQUAL_UINT8(100 - 10 * 5, carePoints(s));
  const uint8_t evening = carePoints(s);
  advance(s, at(1, 7), Pace::Normal, false);          // 3 day hours + night
  TEST_ASSERT_EQUAL_UINT8(evening - 3 * 5, carePoints(s));
}

void test_growth_matches_bands(void) {
  // Normal, no visits: 10 h full (meter to 50), 3 h half until 8 PM, the
  // whole night at half (the meter holds at 35), 2 more half hours the next
  // morning (to 25), then paused.
  State s = hatched(at(0, 7));
  s.lastTick = at(0, 7);
  advance(s, at(2, 7), Pace::Normal, false);
  TEST_ASSERT_UINT32_WITHIN(10, (10 * 2 + 3 + 11 + 2) * 3600, s.growthHalfSec);
  TEST_ASSERT_EQUAL(Stage::Baby, s.stage);
}

void test_sick_pauses_growth(void) {
  State s = hatched(at(0, 7));
  advance(s, at(0, 12), Pace::Easy, true);
  TEST_ASSERT_EQUAL_UINT32(0, s.growthHalfSec);
}

void test_catch_up_equals_live_ticks(void) {
  // One big advance after a power-off equals minute-by-minute ticks.
  State a = hatched(at(0, 9)), b = a;
  advance(a, at(3, 15), Pace::Normal, false);
  for (uint32_t t = b.lastTick; t <= at(3, 15); t += 60) advance(b, t, Pace::Normal, false);
  TEST_ASSERT_UINT32_WITHIN(2, a.growthHalfSec, b.growthHalfSec);
  TEST_ASSERT_UINT32_WITHIN(5 * 60, a.careQ, b.careQ);   // within a minute of drain
}

void test_date_round_trip(void) {
  int y, m, d;
  dateOf(localSeconds(2026, 12, 31, 23, 59, 59), y, m, d);
  TEST_ASSERT_EQUAL(2026, y); TEST_ASSERT_EQUAL(12, m); TEST_ASSERT_EQUAL(31, d);
  dateOf(localSeconds(2028, 2, 29, 0, 0, 0), y, m, d);
  TEST_ASSERT_EQUAL(2028, y); TEST_ASSERT_EQUAL(2, m); TEST_ASSERT_EQUAL(29, d);
}

void test_stages(void) {
  TEST_ASSERT_EQUAL(Stage::Baby, stageForHours(0));
  TEST_ASSERT_EQUAL(Stage::Kid, stageForHours(kBabyEndHours));
  TEST_ASSERT_EQUAL(Stage::Adult, stageForHours(kAdultHours));
}

// ── Routines from the design doc's week table ─────────────────────────────

void test_easy_one_visit_a_day_is_five_days(void) {
  const int h[] = {16};
  const float d = daysToGrowUp(Pace::Easy, h, 1);
  TEST_ASSERT_TRUE(d > 0);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 5.0f, d);
}

void test_normal_two_visits_a_day_is_five_days(void) {
  const int h[] = {7, 16};
  const float d = daysToGrowUp(Pace::Normal, h, 2);
  TEST_ASSERT_TRUE(d > 0);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 5.0f, d);
}

void test_normal_one_morning_visit_is_about_a_week(void) {
  const int h[] = {7};
  const float d = daysToGrowUp(Pace::Normal, h, 1);
  printf("normal, one 7 AM visit: %.2f days\n", d);
  TEST_ASSERT_TRUE(d > 6.0f && d < 8.0f);
}

void test_idle_player_never_grows_up(void) {
  for (Pace p : {Pace::Easy, Pace::Normal}) {
    TEST_ASSERT_EQUAL_FLOAT(-1, daysToGrowUp(p, nullptr, 0, 30));
  }
}

void test_easy_never_slower_than_normal(void) {
  const int routines[][2] = {{7, -1}, {12, -1}, {19, -1}, {7, 16}, {9, 18}};
  for (auto& r : routines) {
    const int n = r[1] < 0 ? 1 : 2;
    float e = daysToGrowUp(Pace::Easy, r, n, 30);
    float m = daysToGrowUp(Pace::Normal, r, n, 30);
    if (m < 0) continue;
    TEST_ASSERT_TRUE(e > 0 && e <= m + 0.01f);
  }
}

void test_no_routine_beats_five_days(void) {
  // Growth never runs faster than real time, so the estimate is honest.
  const int h[] = {7, 10, 13, 16, 19};
  const float d = daysToGrowUp(Pace::Easy, h, 5);
  TEST_ASSERT_TRUE(d >= kAdultHours / 24.0f - 0.05f);
}

// The first-hatch hints state these rules.
void test_hints_match_rules(void) {
  const Needs3 low{30, 30, 30};
  TEST_ASSERT_TRUE(needMet(Care::Feed, low, false, false));
  TEST_ASSERT_TRUE(needMet(Care::Clean, low, true, false));
  TEST_ASSERT_TRUE(needMet(Care::Play, low, false, false));
  // "Visit me every day": with no visit for a day the pet stops growing.
  State s = hatched(at(0, 7));
  advance(s, at(1, 20), Pace::Easy, false);
  TEST_ASSERT_EQUAL(Speed::Paused, speedNow(s, false));
  // "I grow while I sleep at night": a night adds growth and drains nothing.
  State n = hatched(at(0, 7));
  n.lastTick = at(0, 20);
  const uint32_t before = n.growthHalfSec, care = n.careQ;
  advance(n, at(1, 7), Pace::Normal, false);
  TEST_ASSERT_TRUE(n.growthHalfSec > before);
  TEST_ASSERT_EQUAL_UINT32(care, n.careQ);
  TEST_ASSERT_NOT_NULL(strstr(kHintCare, "FEED"));
  TEST_ASSERT_NOT_NULL(strstr(kHintSleep, "NIGHT"));
}

void setUp(void) {}
void tearDown(void) {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_daytime_window);
  RUN_TEST(test_speed_bands);
  RUN_TEST(test_egg_hatches_after_30_to_60_seconds_of_rubbing);
  RUN_TEST(test_pauses_between_rubs_do_not_warm);
  RUN_TEST(test_egg_does_not_grow);
  RUN_TEST(test_hatch_starts_full);
  RUN_TEST(test_care_needs_a_real_need);
  RUN_TEST(test_same_care_counts_once_per_gap);
  RUN_TEST(test_meter_drains_by_day_not_night);
  RUN_TEST(test_growth_matches_bands);
  RUN_TEST(test_sick_pauses_growth);
  RUN_TEST(test_catch_up_equals_live_ticks);
  RUN_TEST(test_stages);
  RUN_TEST(test_date_round_trip);
  RUN_TEST(test_easy_one_visit_a_day_is_five_days);
  RUN_TEST(test_normal_two_visits_a_day_is_five_days);
  RUN_TEST(test_normal_one_morning_visit_is_about_a_week);
  RUN_TEST(test_idle_player_never_grows_up);
  RUN_TEST(test_easy_never_slower_than_normal);
  RUN_TEST(test_no_routine_beats_five_days);
  RUN_TEST(test_hints_match_rules);
  return UNITY_END();
}
