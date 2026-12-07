#include <unity.h>
#include <stdio.h>
#include <string>
#include "../src/shop_logic.h"
#include "../src/stars_logic.h"
#include "../src/wear_anchors.h"

using namespace shop;

void setUp() {}
void tearDown() {}

static std::string readFile(const char* path) {
  FILE* f = fopen(path, "rb");
  std::string up = std::string("../") + path, up2 = std::string("../../") + path;
  if (!f) f = fopen(up.c_str(), "rb");
  if (!f) f = fopen(up2.c_str(), "rb");
  if (!f) return "";
  std::string s;
  char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
  fclose(f);
  return s;
}

static uint64_t bit(int i) { return 1ull << i; }
static int find(const char* id) {
  for (int i = 0; i < kCount; ++i) if (strcmp(kItems[i].id, id) == 0) return i;
  return -1;
}

// ── Catalogue ────────────────────────────────────────────────────────────
void test_ids_unique_and_original_indices_kept() {
  for (int i = 0; i < kCount; ++i)
    for (int j = i + 1; j < kCount; ++j) TEST_ASSERT_TRUE_MESSAGE(strcmp(kItems[i].id, kItems[j].id) != 0, kItems[i].id);
  // Save v1 bit indices: never reorder these.
  static const char* const v1[kV1Count] = {"party_hat", "beanie", "flower_crown", "cowboy_hat", "top_hat",
                                           "crown", "ball", "frisbee", "bone", "plush_mouse", "teddy"};
  for (int i = 0; i < kV1Count; ++i) TEST_ASSERT_EQUAL_STRING(v1[i], kItems[i].id);
}

void test_every_item_has_art_in_its_atlas() {
  static const char* const kManifest[kKinds] = {"packs/hats/hats.json", "packs/wear/eyewear.json",
                                                "packs/wear/neckwear.json", "packs/items/items.json",
                                                "packs/furniture/furniture.json"};
  for (int i = 0; i < kCount; ++i) {
    const std::string m = readFile(kManifest[(int)kItems[i].kind]);
    TEST_ASSERT_FALSE_MESSAGE(m.empty(), kManifest[(int)kItems[i].kind]);
    const std::string want = std::string("\"") + kItems[i].art + "\"";
    TEST_ASSERT_TRUE_MESSAGE(m.find(want) != std::string::npos, kItems[i].art);
    TEST_ASSERT_TRUE_MESSAGE(strlen(kItems[i].art) <= 15, kItems[i].art);   // atlas names are 16 bytes
  }
}

void test_each_tab_fits_its_grids() {
  // Shop grid holds 16 tiles, My Stuff 15.
  for (int k = 0; k < kKinds; ++k) {
    TEST_ASSERT_TRUE(countOfKind((Kind)k) >= 1);
    TEST_ASSERT_TRUE(countOfKind((Kind)k) <= 15);
  }
  // Each tab has at least one star item, so stars always have a use.
  for (int k = 0; k < kKinds; ++k) {
    bool star = false;
    for (int i = 0; i < kCount; ++i) if (kItems[i].kind == (Kind)k && kItems[i].pay == Pay::Stars) star = true;
    TEST_ASSERT_TRUE_MESSAGE(star, tabName((Kind)k));
  }
}

void test_nth_of_kind_and_owned_filter() {
  const int cap = find("baseball_cap"), crown = find("crown");
  const uint64_t owned = bit(cap) | bit(crown);
  TEST_ASSERT_EQUAL_INT(2, countOfKind(Kind::Hat, owned, true));
  TEST_ASSERT_EQUAL_INT(crown, nthOfKind(Kind::Hat, 0, owned, true));
  TEST_ASSERT_EQUAL_INT(cap, nthOfKind(Kind::Hat, 1, owned, true));
  TEST_ASSERT_EQUAL_INT(-1, nthOfKind(Kind::Hat, 2, owned, true));
}

// ── Buying ───────────────────────────────────────────────────────────────
void test_buy_block_coins_and_stars() {
  const int hat = find("party_hat"), wiz = find("wizard_hat");
  TEST_ASSERT_EQUAL_STRING("", buyBlock(hat, kItems[hat].price, 0, 0));
  TEST_ASSERT_EQUAL_STRING("NEED MORE COINS", buyBlock(hat, kItems[hat].price - 1, 999, 0));
  TEST_ASSERT_EQUAL_STRING("YOU HAVE IT", buyBlock(hat, 999, 999, bit(hat)));
  TEST_ASSERT_EQUAL_STRING("PICK SOMETHING", buyBlock(-1, 999, 999, 0));
  TEST_ASSERT_EQUAL_STRING("PICK SOMETHING", buyBlock(kCount, 999, 999, 0));
  // Star items ignore coins.
  TEST_ASSERT_EQUAL_STRING("NEED MORE STARS", buyBlock(wiz, 99999, kItems[wiz].price - 1, 0));
  TEST_ASSERT_EQUAL_STRING("", buyBlock(wiz, 0, kItems[wiz].price, 0));
}

void test_after_buy_wears_puts_out_or_places() {
  Loadout l;
  uint64_t owned = 0;
  const int cap = find("baseball_cap"), sun = find("sunglasses"), tie = find("bow_tie");
  for (int i : {cap, sun, tie}) { owned |= bit(i); afterBuy(l, owned, i); }
  TEST_ASSERT_EQUAL_INT(cap, l.hat);
  TEST_ASSERT_EQUAL_INT(sun, l.glasses);
  TEST_ASSERT_EQUAL_INT(tie, l.neck);
  // Furniture fills the middle first, then left, then right; a full room places nothing.
  const int f[4] = {find("rug"), find("cactus"), find("pet_bed"), find("trophy")};
  for (int i : f) { owned |= bit(i); afterBuy(l, owned, i); }
  TEST_ASSERT_EQUAL_INT(f[0], l.spots[1]);
  TEST_ASSERT_EQUAL_INT(f[1], l.spots[0]);
  TEST_ASSERT_EQUAL_INT(f[2], l.spots[2]);
  TEST_ASSERT_FALSE(inUse(l, f[3]));
  TEST_ASSERT_EQUAL_INT(-1, freeSpot(l));
}

// ── Wearing, toys and the room ──────────────────────────────────────────
void test_one_of_each_wearable() {
  Loadout l;
  const int a = find("round_glasses"), b = find("hero_mask"), hat = find("crown");
  const uint64_t owned = bit(a) | bit(b) | bit(hat);
  TEST_ASSERT_EQUAL_INT(-1, use(l, owned, a));
  TEST_ASSERT_EQUAL_INT(a, use(l, owned, b));      // the mask replaces the glasses
  TEST_ASSERT_EQUAL_INT(b, l.glasses);
  TEST_ASSERT_EQUAL_INT(-1, use(l, owned, hat));
  TEST_ASSERT_EQUAL_INT(b, l.glasses);              // a hat leaves the glasses on
  TEST_ASSERT_TRUE(putAway(l, b));
  TEST_ASSERT_EQUAL_INT(-1, l.glasses);
  TEST_ASSERT_FALSE(putAway(l, b));
  // Not owned: nothing happens.
  Loadout m;
  TEST_ASSERT_EQUAL_INT(-1, use(m, 0, a));
  TEST_ASSERT_EQUAL_INT(-1, m.glasses);
}

void test_toys_swap_oldest_out() {
  Loadout l;
  const int t1 = find("ball"), t2 = find("teddy"), t3 = find("toy_car");
  const uint64_t owned = bit(t1) | bit(t2) | bit(t3);
  use(l, owned, t1);
  use(l, owned, t2);
  use(l, owned, t2);                                // already out: no change
  TEST_ASSERT_EQUAL_INT(t1, l.toys[0]);
  TEST_ASSERT_EQUAL_INT(t2, l.toys[1]);
  TEST_ASSERT_EQUAL_INT(t1, use(l, owned, t3));     // full: the first one out goes back
  TEST_ASSERT_EQUAL_INT(t2, l.toys[0]);
  TEST_ASSERT_EQUAL_INT(t3, l.toys[1]);
  putAway(l, t2);
  TEST_ASSERT_EQUAL_INT(t3, l.toys[0]);
  TEST_ASSERT_EQUAL_INT(-1, l.toys[1]);
}

void test_place_moves_and_replaces() {
  Loadout l;
  const int a = find("floor_lamp"), b = find("armchair"), hat = find("crown");
  const uint64_t owned = bit(a) | bit(b) | bit(hat);
  TEST_ASSERT_EQUAL_INT(-1, place(l, owned, a, 0));
  TEST_ASSERT_EQUAL_INT(-1, place(l, owned, a, 2));  // moved, not copied
  TEST_ASSERT_EQUAL_INT(-1, l.spots[0]);
  TEST_ASSERT_EQUAL_INT(a, l.spots[2]);
  TEST_ASSERT_EQUAL_INT(a, place(l, owned, b, 2));   // replaces the lamp
  TEST_ASSERT_FALSE(inUse(l, a));
  TEST_ASSERT_EQUAL_INT(-1, place(l, owned, hat, 1)); // a hat is not furniture
  TEST_ASSERT_EQUAL_INT(-1, l.spots[1]);
  TEST_ASSERT_EQUAL_INT(-1, place(l, owned, b, kSpots));
}

void test_sanitize_drops_bad_entries() {
  Loadout l;
  const int hat = find("crown"), toy = find("ball"), sofa = find("armchair");
  const uint64_t owned = bit(hat) | bit(toy) | bit(sofa);
  l.hat = (int8_t)toy;                 // wrong kind
  l.glasses = (int8_t)find("sunglasses");  // not owned
  l.toys[0] = (int8_t)toy; l.toys[1] = (int8_t)toy;   // twice
  l.spots[0] = (int8_t)sofa; l.spots[2] = (int8_t)sofa;
  l.neck = 99;
  sanitize(l, owned);
  TEST_ASSERT_EQUAL_INT(-1, l.hat);
  TEST_ASSERT_EQUAL_INT(-1, l.glasses);
  TEST_ASSERT_EQUAL_INT(-1, l.neck);
  TEST_ASSERT_EQUAL_INT(toy, l.toys[0]);
  TEST_ASSERT_EQUAL_INT(-1, l.toys[1]);
  TEST_ASSERT_EQUAL_INT(sofa, l.spots[0]);
  TEST_ASSERT_EQUAL_INT(-1, l.spots[2]);
}

void test_v1_save_migrates() {
  uint64_t owned = 0;
  // v1: owned party hat (0), crown (5) and teddy (10), wearing the crown, teddy out.
  const Loadout l = fromV1(5, 10, (1u << 0) | (1u << 5) | (1u << 10) | (1u << 20), owned);
  TEST_ASSERT_TRUE(owns(owned, 0) && owns(owned, 5) && owns(owned, 10));
  TEST_ASSERT_FALSE(owns(owned, 20));   // v1 never had item 20
  TEST_ASSERT_EQUAL_INT(5, l.hat);
  TEST_ASSERT_EQUAL_INT(10, l.toys[0]);
  // A v1 "worn" item that wasn't owned is dropped.
  const Loadout m = fromV1(3, -1, 1u, owned);
  TEST_ASSERT_EQUAL_INT(-1, m.hat);
}

// ── Stars ────────────────────────────────────────────────────────────────
void test_step_goal_stars_once_a_day_with_streak_bonus() {
  stars::Book b;
  TEST_ASSERT_EQUAL_INT(stars::kGoalStars, stars::forStepGoal(b, 100, 1));
  TEST_ASSERT_EQUAL_INT(0, stars::forStepGoal(b, 100, 1));     // same day
  TEST_ASSERT_EQUAL_INT(0, stars::forStepGoal(b, -1, 1));      // clock unknown
  TEST_ASSERT_EQUAL_INT(stars::kGoalStars + stars::kStreakBonus, stars::forStepGoal(b, 101, stars::kStreakEvery));
  TEST_ASSERT_EQUAL_INT(stars::kGoalStars + stars::kStreakBonus, stars::forStepGoal(b, 102, 2 * stars::kStreakEvery));
  TEST_ASSERT_EQUAL_INT(stars::kGoalStars, stars::forStepGoal(b, 103, stars::kStreakEvery + 1));
  TEST_ASSERT_EQUAL_INT(stars::stepGoalWorth(stars::kStreakEvery), stars::kGoalStars + stars::kStreakBonus);
}

void test_happy_stars_once_per_part_of_day() {
  stars::Book b;
  TEST_ASSERT_EQUAL_INT(0, stars::forHappy(b, 5, 9, false));   // not happy
  TEST_ASSERT_EQUAL_INT(1, stars::forHappy(b, 5, 9, true));
  TEST_ASSERT_EQUAL_INT(0, stars::forHappy(b, 5, 11, true));   // same morning
  TEST_ASSERT_EQUAL_INT(1, stars::forHappy(b, 5, 13, true));
  TEST_ASSERT_EQUAL_INT(1, stars::forHappy(b, 5, 18, true));
  TEST_ASSERT_EQUAL_INT(0, stars::forHappy(b, 5, 23, true));   // night
  TEST_ASSERT_EQUAL_INT(0, stars::forHappy(b, 5, 3, true));
  TEST_ASSERT_EQUAL_INT(1, stars::forHappy(b, 6, 7, true));    // new day
  // Most a day can pay.
  stars::Book c;
  int total = 0;
  for (int h = 0; h < 24; ++h) total += stars::forHappy(c, 9, h, true);
  TEST_ASSERT_EQUAL_INT(stars::kParts * stars::kHappyStars, total);
}

void test_happy_needs_every_meter() {
  const int L = stars::kHappyLevel;
  TEST_ASSERT_TRUE(stars::happy(L, L, L, false));
  TEST_ASSERT_FALSE(stars::happy(L, L, L, true));
  TEST_ASSERT_FALSE(stars::happy(L - 1, 100, 100, false));
  TEST_ASSERT_FALSE(stars::happy(100, L - 1, 100, false));
  TEST_ASSERT_FALSE(stars::happy(100, 100, L - 1, false));
}

void test_growth_stars_grow_with_the_stage() {
  TEST_ASSERT_EQUAL_INT(0, stars::forGrowth(0));
  TEST_ASSERT_TRUE(stars::forGrowth(1) > 0);
  TEST_ASSERT_TRUE(stars::forGrowth(2) > stars::forGrowth(1));
  TEST_ASSERT_TRUE(stars::forGrowth(3) > stars::forGrowth(2));
  TEST_ASSERT_EQUAL_INT(0, stars::forGrowth(4));
}

// The cheapest star item is reachable in a few days of care alone.
void test_star_prices_are_reachable() {
  const int perDay = stars::kGoalStars + stars::kParts * stars::kHappyStars;
  int cheapest = 9999;
  for (int i = 0; i < kCount; ++i) if (kItems[i].pay == Pay::Stars && kItems[i].price < cheapest) cheapest = kItems[i].price;
  TEST_ASSERT_TRUE(cheapest <= perDay * 2);
  for (int i = 0; i < kCount; ++i)
    if (kItems[i].pay == Pay::Stars) TEST_ASSERT_TRUE_MESSAGE(kItems[i].price <= perDay * 7, kItems[i].id);
}

// ── Anchors ──────────────────────────────────────────────────────────────
void test_every_species_has_an_anchor() {
  const std::string sprites = readFile("packs/src/sprites.json");
  TEST_ASSERT_FALSE(sprites.empty());
  // Each pet id in sprites.json ("<id>": { "name": ...) has its own anchor.
  size_t pos = sprites.find("\"pets\"");
  TEST_ASSERT_TRUE(pos != std::string::npos);
  int found = 0;
  while ((pos = sprites.find("\"sheet\": \"", pos)) != std::string::npos) {
    pos += 10;
    const size_t end = sprites.find(".png", pos);
    const std::string sheet = sprites.substr(pos, end - pos);
    if (sheet.find('/') != std::string::npos) continue;   // morph sheets
    const wear::Anchor& a = wear::anchorFor(sheet.c_str());
    TEST_ASSERT_EQUAL_STRING_MESSAGE(sheet.c_str(), a.species, sheet.c_str());
    TEST_ASSERT_TRUE(a.eyeY < a.neckY);
    ++found;
  }
  TEST_ASSERT_TRUE(found >= 11);
  TEST_ASSERT_EQUAL_STRING("", wear::anchorFor("not_a_pet").species);
  TEST_ASSERT_EQUAL_INT(8, wear::glassesScaleQ(wear::anchorFor("gray_wolf"), 8));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ids_unique_and_original_indices_kept);
  RUN_TEST(test_every_item_has_art_in_its_atlas);
  RUN_TEST(test_each_tab_fits_its_grids);
  RUN_TEST(test_nth_of_kind_and_owned_filter);
  RUN_TEST(test_buy_block_coins_and_stars);
  RUN_TEST(test_after_buy_wears_puts_out_or_places);
  RUN_TEST(test_one_of_each_wearable);
  RUN_TEST(test_toys_swap_oldest_out);
  RUN_TEST(test_place_moves_and_replaces);
  RUN_TEST(test_sanitize_drops_bad_entries);
  RUN_TEST(test_v1_save_migrates);
  RUN_TEST(test_step_goal_stars_once_a_day_with_streak_bonus);
  RUN_TEST(test_happy_stars_once_per_part_of_day);
  RUN_TEST(test_happy_needs_every_meter);
  RUN_TEST(test_growth_stars_grow_with_the_stage);
  RUN_TEST(test_star_prices_are_reachable);
  RUN_TEST(test_every_species_has_an_anchor);
  return UNITY_END();
}
