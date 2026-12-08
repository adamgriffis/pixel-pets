#include <unity.h>
#include "../src/step_goal.h"

void setUp() {}
void tearDown() {}

void test_clamp_keeps_goal_in_range_and_zero_turns_it_off() {
  TEST_ASSERT_EQUAL_UINT32(0, step_goal::clamp(0));
  TEST_ASSERT_EQUAL_UINT32(0, step_goal::clamp(-200));
  TEST_ASSERT_EQUAL_UINT32(step_goal::kMin, step_goal::clamp(1));
  TEST_ASSERT_EQUAL_UINT32(4000, step_goal::clamp(4000));
  TEST_ASSERT_EQUAL_UINT32(step_goal::kMax, step_goal::clamp(999999));
  TEST_ASSERT_EQUAL_UINT32(step_goal::kDefault, step_goal::clamp(step_goal::kDefault));
}

void test_permille_fills_and_caps() {
  TEST_ASSERT_EQUAL_UINT16(0, step_goal::permille(0, 3000));
  TEST_ASSERT_EQUAL_UINT16(500, step_goal::permille(1500, 3000));
  TEST_ASSERT_EQUAL_UINT16(1000, step_goal::permille(3000, 3000));
  TEST_ASSERT_EQUAL_UINT16(1000, step_goal::permille(9000, 3000));
  TEST_ASSERT_EQUAL_UINT16(0, step_goal::permille(9000, 0));   // goal off
  // Never decreases as steps go up.
  uint16_t last = 0;
  for (uint32_t s = 0; s <= 31000; s += 7) {
    const uint16_t p = step_goal::permille(s, step_goal::kMax);
    TEST_ASSERT_TRUE(p >= last);
    last = p;
  }
}

// The ring turns gold (reached) exactly when the cheer fires (justReached).
void test_goal_cheer_fires_once_when_crossing() {
  const uint32_t goal = 3000;
  int cheers = 0;
  uint32_t total = 0;
  for (int i = 0; i < 1000; ++i) {
    const uint16_t added = (uint16_t)(1 + i % 13);
    const bool before = step_goal::reached(total, goal);
    total += added;
    if (step_goal::justReached(total, added, goal)) {
      ++cheers;
      TEST_ASSERT_FALSE(before);
      TEST_ASSERT_TRUE(step_goal::reached(total, goal));
    }
  }
  TEST_ASSERT_EQUAL_INT(1, cheers);
  TEST_ASSERT_FALSE(step_goal::justReached(5000, 10, 0));   // no goal, no cheer
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_clamp_keeps_goal_in_range_and_zero_turns_it_off);
  RUN_TEST(test_permille_fills_and_caps);
  RUN_TEST(test_goal_cheer_fires_once_when_crossing);
  return UNITY_END();
}
