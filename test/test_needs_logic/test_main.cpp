// Unit tests for src/needs_logic.{h,cpp}.
//
// Runs on the native PIO platform — no Arduino, no M5, no hardware.
// Build & execute:
//
//     pio test -e native
//
// The test_build_src=no setting in platformio.ini means we explicitly
// pull in needs_logic.cpp here via test_filter so the production sources
// don't get compiled (they pull in Arduino headers that aren't available
// on native).

#include <unity.h>
#include "../src/needs_logic.h"
// Bring the implementation into the test translation unit. test_build_src
// is no, so PIO won't compile src/ for the native env — including the .cpp
// here keeps the tests self-contained.
#include "../src/needs_logic.cpp"
#include "../src/growth_logic.h"

// ─── computeMood ──────────────────────────────────────────────────────────

void test_computeMood_returns_happiness_when_others_above_30(void) {
    // happiness alone determines mood when energy & fullness ≥ 30
    Needs n{60, 80, 80};
    TEST_ASSERT_EQUAL_UINT8(60, computeMood(n));

    n = Needs{95, 50, 100};
    TEST_ASSERT_EQUAL_UINT8(95, computeMood(n));
}

void test_computeMood_low_energy_drags_down(void) {
    // energy=15 → caps mood at 15*100/30 = 50, even with high happiness
    Needs n{90, 15, 90};
    TEST_ASSERT_EQUAL_UINT8(50, computeMood(n));
}

void test_computeMood_low_fullness_drags_down(void) {
    Needs n{90, 90, 9};
    // fullness=9 → caps at 9*100/30 = 30
    TEST_ASSERT_EQUAL_UINT8(30, computeMood(n));
}

void test_computeMood_zero_critical_need_means_zero(void) {
    Needs n{100, 0, 100};
    TEST_ASSERT_EQUAL_UINT8(0, computeMood(n));

    n = Needs{100, 100, 0};
    TEST_ASSERT_EQUAL_UINT8(0, computeMood(n));
}

void test_computeMood_takes_lower_of_critical_needs(void) {
    // both energy and fullness below 30; lower one wins
    Needs n{80, 15, 9};   // energy → 50, fullness → 30 → result 30
    TEST_ASSERT_EQUAL_UINT8(30, computeMood(n));
}

void test_computeMood_threshold_boundary(void) {
    // exactly 30 should NOT drag mood down
    Needs n{70, 30, 30};
    TEST_ASSERT_EQUAL_UINT8(70, computeMood(n));
}

// ─── decayNeeds ────────────────────────────────────────────────────────────

void test_decayNeeds_does_nothing_under_one_second(void) {
    Needs n{50, 50, 50};
    uint32_t last = 1000;
    decayNeeds(n, 1500, last, false);  // 500 ms elapsed
    TEST_ASSERT_EQUAL_UINT8(50, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(50, n.energy);
    TEST_ASSERT_EQUAL_UINT8(50, n.fullness);
    TEST_ASSERT_EQUAL_UINT32(1000, last);
}

void test_decayNeeds_first_call_sets_baseline(void) {
    // last_decay_ms = 0 → seeded to now_ms; no actual decay happens.
    Needs n{50, 50, 50};
    uint32_t last = 0;
    decayNeeds(n, 12345, last, false);
    TEST_ASSERT_EQUAL_UINT32(12345, last);
    TEST_ASSERT_EQUAL_UINT8(50, n.happiness);
}

void test_decayNeeds_awake_decays_at_documented_rates(void) {
    // One hour awake: happiness empties (60 min), energy loses 2/3 (90 min),
    // fullness loses half (2 h).
    // Seed time is deliberately non-zero: needs_logic.cpp uses
    // `last_decay_ms == 0` as the "not yet seeded" sentinel.
    Needs n{100, 100, 100};
    uint32_t last = 0;
    decayNeeds(n, 1000, last, false);              // seed at t=1 s
    decayNeeds(n, 1000 + 3600000, last, false);    // 3600 ticks elapsed
    TEST_ASSERT_EQUAL_UINT8(100 - 3600 / kAwakeHappinessSec, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(100 - 3600 / kAwakeEnergySec,    n.energy);
    TEST_ASSERT_EQUAL_UINT8(100 - 3600 / kAwakeFullnessSec,  n.fullness);
    TEST_ASSERT_EQUAL_UINT8(0,  n.happiness);
    TEST_ASSERT_EQUAL_UINT8(34, n.energy);
    TEST_ASSERT_EQUAL_UINT8(50, n.fullness);
}

void test_decayNeeds_sleeping_only_regenerates_energy(void) {
    // 20 ticks of 1 s while sleeping:
    //   energy: +1 every 2 s → +10
    //   happiness, fullness: frozen
    Needs n{50, 50, 50};
    uint32_t last = 0;
    decayNeeds(n, 1000, last, true);            // seed at t=1 s
    decayNeeds(n, 21000, last, true);           // 20 ticks elapsed
    TEST_ASSERT_EQUAL_UINT8(50 + 10, n.energy);
    TEST_ASSERT_EQUAL_UINT8(50, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(50, n.fullness);
}

void test_decayNeeds_clamps_at_floor_zero(void) {
    Needs n{0, 0, 0};
    uint32_t last = 0;
    decayNeeds(n, 0, last, false);
    decayNeeds(n, 60000, last, false);
    TEST_ASSERT_EQUAL_UINT8(0, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(0, n.energy);
    TEST_ASSERT_EQUAL_UINT8(0, n.fullness);
}

void test_decayNeeds_clamps_at_ceiling_100(void) {
    // sleeping pet at 100 energy stays at 100
    Needs n{50, 100, 50};
    uint32_t last = 0;
    decayNeeds(n, 0, last, true);
    decayNeeds(n, 60000, last, true);
    TEST_ASSERT_EQUAL_UINT8(100, n.energy);
}

// ─── catchUpNeeds (device off) ─────────────────────────────────────────────

static constexpr uint32_t kDay0 = 20000u * 86400u;     // some midnight, local
static uint32_t at(uint32_t day, uint32_t h, uint32_t m = 0) {
    return kDay0 + day * 86400u + h * 3600u + m * 60u;
}

void test_catchUp_school_day(void) {
    // Off 8 AM to 3 PM (7 h of daytime).
    Needs n{100, 100, 100};
    catchUpNeeds(n, at(0, 8), at(0, 15));
    TEST_ASSERT_EQUAL_UINT8(100 - 7 * 3600 / kOffHappinessSec, n.happiness);
    // 468 s doesn't divide the hour, so the count can be one off by alignment.
    TEST_ASSERT_UINT8_WITHIN(1, 100 - 7 * 3600 / kOffFullnessSec, n.fullness);
    TEST_ASSERT_EQUAL_UINT8(100 - 7 * 3600 / kOffEnergySec,    n.energy);
    TEST_ASSERT_EQUAL_UINT8(30, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(65, n.energy);
}

void test_catchUp_overnight_refills_energy_only(void) {
    // Off 8 PM to 7 AM: night only.
    Needs n{40, 20, 50};
    catchUpNeeds(n, at(0, 20), at(1, 7));
    TEST_ASSERT_EQUAL_UINT8(40, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(50, n.fullness);
    TEST_ASSERT_EQUAL_UINT8(100, n.energy);
}

void test_catchUp_night_refill_rate(void) {
    Needs n{50, 0, 50};
    catchUpNeeds(n, at(0, 21), at(0, 22));       // 1 h of night
    TEST_ASSERT_EQUAL_UINT8(3600 / kOffEnergyRegenSec, n.energy);
}

void test_catchUp_two_days_empties_happiness_and_fullness(void) {
    Needs n{100, 100, 100};
    catchUpNeeds(n, at(0, 18), at(2, 18));
    TEST_ASSERT_EQUAL_UINT8(0, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(0, n.fullness);
}

void test_catchUp_short_spans_add_up_like_one_long_one(void) {
    // The simulator catches up a hidden tab in small pieces.
    Needs a{100, 60, 100}, b{100, 60, 100};
    catchUpNeeds(a, at(0, 6), at(0, 22));
    for (uint32_t t = at(0, 6); t < at(0, 22); t += 37) {
        uint32_t e = t + 37 > at(0, 22) ? at(0, 22) : t + 37;
        catchUpNeeds(b, t, e);
    }
    TEST_ASSERT_EQUAL_UINT8(a.happiness, b.happiness);
    TEST_ASSERT_EQUAL_UINT8(a.fullness,  b.fullness);
    TEST_ASSERT_EQUAL_UINT8(a.energy,    b.energy);
}

void test_catchUp_ignores_empty_or_backwards_span(void) {
    Needs n{70, 70, 70};
    catchUpNeeds(n, at(0, 12), at(0, 12));
    catchUpNeeds(n, at(0, 13), at(0, 12));
    TEST_ASSERT_EQUAL_UINT8(70, n.happiness);
    TEST_ASSERT_EQUAL_UINT8(70, n.energy);
    TEST_ASSERT_EQUAL_UINT8(70, n.fullness);
}

void test_catchUp_day_hours_match_growth_meter(void) {
    // Off-time day/night must match the growth care meter's hours.
    TEST_ASSERT_EQUAL_UINT8(growth::kDayStartHour, kOffDayStartHour);
    TEST_ASSERT_EQUAL_UINT8(growth::kDayEndHour,   kOffDayEndHour);
}

// ─── Unity entry point ─────────────────────────────────────────────────────

void setUp(void)    {}
void tearDown(void) {}


// ─── Energy rules ─────────────────────────────────────────────────────────

void test_activities_never_push_pet_into_a_nap(void) {
    const energy::Activity acts[] = {energy::kPlay, energy::kGame, energy::kGather};
    for (const auto& a : acts) {
        TEST_ASSERT_TRUE(a.minEnergy - a.cost >= energy::kNapBelow);
        TEST_ASSERT_TRUE(energy::canDo(a, a.minEnergy));
        TEST_ASSERT_FALSE(energy::canDo(a, a.minEnergy - 1));
    }
}

void test_full_pet_can_play_for_minutes(void) {
    // One play about every 4 s, plus normal decay of 1 per 10 s.
    Needs n{50, 100, 100};
    uint32_t last = 0, now = 1;
    int plays = 0;
    decayNeeds(n, now, last, false);
    while (energy::canDo(energy::kPlay, n.energy)) {
        n.energy -= energy::kPlay.cost;
        ++plays;
        now += 4000;
        decayNeeds(n, now, last, false);
    }
    TEST_ASSERT_TRUE(plays * 4 >= 120);   // at least two minutes of play
    TEST_ASSERT_TRUE(n.energy >= energy::kNapBelow);
}

void test_nap_lasts_until_recovered(void) {
    TEST_ASSERT_TRUE(energy::napping(false, energy::kNapBelow - 1));
    TEST_ASSERT_FALSE(energy::napping(false, energy::kNapBelow));
    TEST_ASSERT_TRUE(energy::napping(true, energy::kNapUntil - 1));
    TEST_ASSERT_FALSE(energy::napping(true, energy::kNapUntil));
}

int main(int /*argc*/, char** /*argv*/) {
    UNITY_BEGIN();
    RUN_TEST(test_computeMood_returns_happiness_when_others_above_30);
    RUN_TEST(test_computeMood_low_energy_drags_down);
    RUN_TEST(test_computeMood_low_fullness_drags_down);
    RUN_TEST(test_computeMood_zero_critical_need_means_zero);
    RUN_TEST(test_computeMood_takes_lower_of_critical_needs);
    RUN_TEST(test_computeMood_threshold_boundary);
    RUN_TEST(test_decayNeeds_does_nothing_under_one_second);
    RUN_TEST(test_decayNeeds_first_call_sets_baseline);
    RUN_TEST(test_decayNeeds_awake_decays_at_documented_rates);
    RUN_TEST(test_decayNeeds_sleeping_only_regenerates_energy);
    RUN_TEST(test_decayNeeds_clamps_at_floor_zero);
    RUN_TEST(test_decayNeeds_clamps_at_ceiling_100);
    RUN_TEST(test_catchUp_school_day);
    RUN_TEST(test_catchUp_overnight_refills_energy_only);
    RUN_TEST(test_catchUp_night_refill_rate);
    RUN_TEST(test_catchUp_two_days_empties_happiness_and_fullness);
    RUN_TEST(test_catchUp_short_spans_add_up_like_one_long_one);
    RUN_TEST(test_catchUp_ignores_empty_or_backwards_span);
    RUN_TEST(test_catchUp_day_hours_match_growth_meter);

    RUN_TEST(test_activities_never_push_pet_into_a_nap);
    RUN_TEST(test_full_pet_can_play_for_minutes);
    RUN_TEST(test_nap_lasts_until_recovered);
    return UNITY_END();
}
