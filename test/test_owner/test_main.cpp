#include <unity.h>
#include "../src/owner_text.h"

void setUp() {}
void tearDown() {}

void test_addressed_uses_the_name_when_set() {
  char b[48];
  owner::addressed("GOOD MORNING", "Sam", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("GOOD MORNING, SAM!", b);
  owner::addressed("GOOD MORNING", "", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("GOOD MORNING!", b);
}

void test_possessive_follows_the_last_letter() {
  char b[24];
  owner::possessive("Sam", b, sizeof b);   TEST_ASSERT_EQUAL_STRING("SAM'S", b);
  owner::possessive("James", b, sizeof b); TEST_ASSERT_EQUAL_STRING("JAMES'", b);
  owner::possessive("", b, sizeof b);      TEST_ASSERT_EQUAL_STRING("", b);
}

void test_clean_keeps_safe_ascii_and_length() {
  char b[owner::kMaxLen];
  owner::clean("  Mary   Jo<script>  ", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("Mary Joscript", b);
  owner::clean("Zo\xC3\xAB O'Neil-Smith Longname", b, sizeof b);
  TEST_ASSERT_TRUE(strlen(b) <= owner::kMaxLen - 1);
  TEST_ASSERT_EQUAL_STRING("Zo O'Neil-Smith", b);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_addressed_uses_the_name_when_set);
  RUN_TEST(test_possessive_follows_the_last_letter);
  RUN_TEST(test_clean_keeps_safe_ascii_and_length);
  return UNITY_END();
}
