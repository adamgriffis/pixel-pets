// Unit tests for src/skins.{h,cpp} and src/pet_names.{h,cpp}.
//
//     pio test -e native -f test_skins_names

#include <unity.h>
#include <string.h>
#include <ctype.h>
#include "../src/skins.h"
#include "../src/skins.cpp"
#include "../src/pet_names.h"
#include "../src/pet_names.cpp"

void test_pick_morph_follows_weights(void) {
  const uint8_t w[] = {60, 30, 10};
  int hits[3] = {};
  for (uint32_t s = 1; s <= 10000; ++s) hits[skins::pickMorph(w, 3, s)]++;
  TEST_ASSERT_INT_WITHIN(400, 6000, hits[0]);
  TEST_ASSERT_INT_WITHIN(400, 3000, hits[1]);
  TEST_ASSERT_INT_WITHIN(300, 1000, hits[2]);
}

void test_pick_morph_avoids_taken(void) {
  const uint8_t w[] = {60, 30, 10};
  const bool avoid[] = {true, false, true};
  for (uint32_t s = 1; s < 500; ++s) TEST_ASSERT_EQUAL(1, skins::pickMorph(w, 3, s, avoid));
  const bool all[] = {true, true, true};
  for (uint32_t s = 1; s < 50; ++s) {
    const int m = skins::pickMorph(w, 3, s, all);
    TEST_ASSERT_TRUE(m >= 0 && m < 3);
  }
}

void test_jitter_is_deterministic_and_small(void) {
  uint16_t in[64], a[64], b[64];
  for (int i = 0; i < 64; ++i) in[i] = (uint16_t)(i * 1021 + 7);
  skins::jitter(in, a, 64, 1234);
  skins::jitter(in, b, 64, 1234);
  TEST_ASSERT_EQUAL_MEMORY(a, b, sizeof a);
  for (int i = 0; i < 64; ++i) {
    float h1, s1, v1, h2, s2, v2;
    skins::toHsv(in[i], h1, s1, v1);
    skins::toHsv(a[i], h2, s2, v2);
    TEST_ASSERT_FLOAT_WITHIN(0.09f, v1, v2);
  }
}

void test_jitter_keeps_outline(void) {
  const uint16_t navy = (uint16_t)(((0x1E >> 3) << 11) | ((0x28 >> 2) << 5) | (0x50 >> 3));
  uint16_t out;
  for (uint32_t s = 1; s < 200; ++s) { skins::jitter(&navy, &out, 1, s); TEST_ASSERT_EQUAL_HEX16(navy, out); }
}

void test_jitter_seed_zero_is_identity(void) {
  uint16_t in[3] = {0xF800, 0x07E0, 0x1234}, out[3];
  skins::jitter(in, out, 3, 0);
  TEST_ASSERT_EQUAL_MEMORY(in, out, sizeof in);
}

void test_names_fit_and_are_unique_in_list(void) {
  TEST_ASSERT_TRUE(pet_names::count() >= 150);
  for (int i = 0; i < pet_names::count(); ++i) {
    TEST_ASSERT_TRUE(strlen(pet_names::at(i)) <= 9);
    for (int j = i + 1; j < pet_names::count(); ++j)
      TEST_ASSERT_TRUE(strcasecmp(pet_names::at(i), pet_names::at(j)) != 0);
  }
}

void test_pick_skips_taken_names(void) {
  char a[pet_names::kMaxLen], b[pet_names::kMaxLen];
  pet_names::pick(42, nullptr, 0, a, sizeof a);
  const char* taken[] = {a};
  pet_names::pick(42, taken, 1, b, sizeof b);
  TEST_ASSERT_TRUE(strcasecmp(a, b) != 0);
}

void test_some_names_have_titles(void) {
  int titled = 0;
  for (uint32_t s = 1; s <= 2000; ++s) {
    char n[pet_names::kMaxLen];
    pet_names::pick(s, nullptr, 0, n, sizeof n);
    TEST_ASSERT_TRUE(strlen(n) > 0 && strlen(n) < pet_names::kMaxLen);
    if (strchr(n, ' ')) ++titled;
  }
  TEST_ASSERT_INT_WITHIN(50, 100, titled);   // about 1 in 20
}

void setUp(void) {}
void tearDown(void) {}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_pick_morph_follows_weights);
  RUN_TEST(test_pick_morph_avoids_taken);
  RUN_TEST(test_jitter_is_deterministic_and_small);
  RUN_TEST(test_jitter_keeps_outline);
  RUN_TEST(test_jitter_seed_zero_is_identity);
  RUN_TEST(test_names_fit_and_are_unique_in_list);
  RUN_TEST(test_pick_skips_taken_names);
  RUN_TEST(test_some_names_have_titles);
  return UNITY_END();
}
