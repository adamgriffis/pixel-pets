#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "../src/parent_pin_logic.h"

void setUp() {}
void tearDown() {}

void test_valid_needs_exactly_four_digits() {
  TEST_ASSERT_TRUE(parent_pin::valid("0000"));
  TEST_ASSERT_TRUE(parent_pin::valid("0427"));
  TEST_ASSERT_FALSE(parent_pin::valid("123"));
  TEST_ASSERT_FALSE(parent_pin::valid("12345"));
  TEST_ASSERT_FALSE(parent_pin::valid("12a4"));
  TEST_ASSERT_FALSE(parent_pin::valid(""));
  TEST_ASSERT_FALSE(parent_pin::valid(nullptr));
}

void test_hash_depends_on_pin_and_salt_and_is_never_zero() {
  const uint32_t a = parent_pin::hash("1234", 7);
  TEST_ASSERT_EQUAL_UINT32(a, parent_pin::hash("1234", 7));
  TEST_ASSERT_NOT_EQUAL(a, parent_pin::hash("1235", 7));
  TEST_ASSERT_NOT_EQUAL(a, parent_pin::hash("1234", 8));
  for (int i = 0; i < 10000; i += 37) {
    char p[5];
    snprintf(p, sizeof p, "%04d", i);
    TEST_ASSERT_NOT_EQUAL(0u, parent_pin::hash(p, 99));
  }
}

void test_check_accepts_right_pin_and_resets_fails() {
  parent_pin::Guard g;
  const uint32_t salt = 42, h = parent_pin::hash("2468", salt);
  TEST_ASSERT_FALSE(parent_pin::check(g, "1111", h, salt, 100));
  TEST_ASSERT_EQUAL_UINT8(1, g.fails);
  TEST_ASSERT_TRUE(parent_pin::check(g, "2468", h, salt, 101));
  TEST_ASSERT_EQUAL_UINT8(0, g.fails);
}

void test_no_stored_pin_never_matches() {
  parent_pin::Guard g;
  TEST_ASSERT_FALSE(parent_pin::check(g, "0000", 0, 0, 5));
}

void test_lock_after_max_tries_blocks_even_the_right_pin() {
  parent_pin::Guard g;
  const uint32_t salt = 3, h = parent_pin::hash("9753", salt);
  uint32_t t = 1000;
  for (int i = 0; i < parent_pin::kMaxTries; ++i) TEST_ASSERT_FALSE(parent_pin::check(g, "0000", h, salt, t));
  TEST_ASSERT_TRUE(parent_pin::locked(g, t));
  TEST_ASSERT_EQUAL_UINT32(parent_pin::kLockSec, parent_pin::lockLeft(g, t));
  TEST_ASSERT_FALSE(parent_pin::check(g, "9753", h, salt, t + 10));
  TEST_ASSERT_TRUE(parent_pin::check(g, "9753", h, salt, t + parent_pin::kLockSec));
}

void test_wait_unit_rounds_up_and_agrees_in_number() {
  uint32_t n = 0;
  TEST_ASSERT_EQUAL_STRING("MINUTES", parent_pin::waitUnit(300, n)); TEST_ASSERT_EQUAL_UINT32(5, n);
  TEST_ASSERT_EQUAL_STRING("MINUTES", parent_pin::waitUnit(61, n));  TEST_ASSERT_EQUAL_UINT32(2, n);
  TEST_ASSERT_EQUAL_STRING("MINUTE", parent_pin::waitUnit(60, n));   TEST_ASSERT_EQUAL_UINT32(1, n);
  TEST_ASSERT_EQUAL_STRING("SECONDS", parent_pin::waitUnit(59, n));  TEST_ASSERT_EQUAL_UINT32(59, n);
  TEST_ASSERT_EQUAL_STRING("SECOND", parent_pin::waitUnit(1, n));    TEST_ASSERT_EQUAL_UINT32(1, n);
}

void test_clean_makes_a_hostname() {
  char b[32];
  TEST_ASSERT_TRUE(net_name::clean("Pet of Sam!", b, sizeof b));
  TEST_ASSERT_EQUAL_STRING("pet-of-sam", b);
  net_name::clean("  --Max__2--  ", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("max-2", b);
  TEST_ASSERT_FALSE(net_name::clean("!!!", b, sizeof b));
  TEST_ASSERT_EQUAL_STRING("", b);
  net_name::clean("abcdefghijklmnopqrstuvwxyz", b, sizeof b);
  TEST_ASSERT_EQUAL_UINT32(net_name::kMaxLen, strlen(b));
  net_name::clean("abcdefghijklmnopqrs tuv", b, sizeof b);   // no hyphen at the cut
  TEST_ASSERT_NOT_EQUAL('-', b[strlen(b) - 1]);
}

void test_fallback_differs_per_device() {
  const uint8_t a[6] = {1, 2, 3, 4, 0xAB, 0x0C}, c[6] = {1, 2, 3, 4, 0xAB, 0x0D};
  char x[32], y[32];
  net_name::fallback("visu", a, x, sizeof x);
  net_name::fallback("visu", c, y, sizeof y);
  TEST_ASSERT_EQUAL_STRING("visu-ab0c", x);
  TEST_ASSERT_TRUE(strcmp(x, y) != 0);
}

void test_hotspot_adds_setup() {
  char b[32];
  net_name::hotspot("visu-ab0c", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("visu-ab0c-setup", b);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_needs_exactly_four_digits);
  RUN_TEST(test_hash_depends_on_pin_and_salt_and_is_never_zero);
  RUN_TEST(test_check_accepts_right_pin_and_resets_fails);
  RUN_TEST(test_no_stored_pin_never_matches);
  RUN_TEST(test_lock_after_max_tries_blocks_even_the_right_pin);
  RUN_TEST(test_wait_unit_rounds_up_and_agrees_in_number);
  RUN_TEST(test_clean_makes_a_hostname);
  RUN_TEST(test_fallback_differs_per_device);
  RUN_TEST(test_hotspot_adds_setup);
  return UNITY_END();
}
