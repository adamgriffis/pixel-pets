#include <unity.h>
#include <stdio.h>
#include <string>
#include <ctype.h>
#include "../src/games_logic.h"

using namespace games;

void setUp() {}
void tearDown() {}

// ── X and O ───────────────────────────────────────────────────────────────
void test_ttt_result_and_lines() {
  uint8_t b[9] = {1, 1, 1, 2, 2, 0, 0, 0, 0};
  TEST_ASSERT_EQUAL_UINT8(1, tttResult(b));
  TEST_ASSERT_EQUAL_INT(0, tttWinLine(b));
  uint8_t full[9] = {1, 2, 1, 1, 2, 2, 2, 1, 1};
  TEST_ASSERT_EQUAL_UINT8(3, tttResult(full));
  TEST_ASSERT_EQUAL_INT(-1, tttWinLine(full));
  uint8_t empty[9] = {};
  TEST_ASSERT_EQUAL_UINT8(0, tttResult(empty));
}

void test_ttt_pet_takes_a_win_and_only_plays_free_cells() {
  uint8_t b[9] = {2, 2, 0, 1, 1, 0, 0, 0, 0};
  for (uint32_t r = 0; r < 200; ++r) TEST_ASSERT_EQUAL_INT(2, tttPetMove(b, r * 2654435761u, 40));
  // Over many random games every pet move is a legal free cell.
  uint32_t seed = 7;
  for (int g = 0; g < 300; ++g) {
    uint8_t s[9] = {};
    uint8_t turn = 1;
    while (!tttResult(s)) {
      seed = seed * 1664525u + 1013904223u;
      int mv;
      if (turn == 1) { int f[9], n = 0; for (int i = 0; i < 9; ++i) if (!s[i]) f[n++] = i; mv = f[(seed >> 8) % n]; }
      else mv = tttPetMove(s, seed, 40);
      TEST_ASSERT_TRUE(mv >= 0 && mv < 9);
      TEST_ASSERT_EQUAL_UINT8(0, s[mv]);
      s[mv] = turn;
      turn = turn == 1 ? 2 : 1;
    }
  }
}

// A careful kid (takes wins, blocks) beats or ties the pet in a real share of games.
void test_ttt_pet_is_beatable() {
  uint32_t seed = 99;
  int kidWins = 0, games_ = 400;
  for (int g = 0; g < games_; ++g) {
    uint8_t s[9] = {};
    uint8_t turn = 1;
    while (!tttResult(s)) {
      seed = seed * 1664525u + 1013904223u;
      int mv = turn == 1 ? tttPetMove(s, seed, 0) /* plays like the pet with no mistakes, as X */ : tttPetMove(s, seed, 40);
      if (turn == 1) {
        // tttPetMove plays for 2; mirror the board so it plays for the kid.
        uint8_t m[9];
        for (int i = 0; i < 9; ++i) m[i] = s[i] == 1 ? 2 : s[i] == 2 ? 1 : 0;
        mv = tttPetMove(m, seed, 0);
      }
      s[mv] = turn;
      turn = turn == 1 ? 2 : 1;
    }
    if (tttResult(s) == 1) ++kidWins;
  }
  TEST_ASSERT_TRUE(kidWins > games_ / 10);
}

// ── Shells ────────────────────────────────────────────────────────────────
void test_shells_follow_tracks_the_ball() {
  const uint8_t swaps[] = {0, 1, 1, 2, 0, 2};
  TEST_ASSERT_EQUAL_INT(2, shellsFollow(0, swaps, 1) == 1 ? shellsFollow(0, swaps, 2) : -1);
  TEST_ASSERT_EQUAL_INT(0, shellsFollow(0, swaps, 3));   // 0→1→2→0
  TEST_ASSERT_EQUAL_INT(1, shellsFollow(1, swaps, 0));
  TEST_ASSERT_TRUE(shellsSwapCount(kShellRounds - 1) > shellsSwapCount(0));
}

// ── Maze ─────────────────────────────────────────────────────────────────
void test_maze_every_cell_reachable_and_walls_match() {
  for (uint32_t seed = 1; seed < 60; ++seed) {
    const int w = 6, h = 7;
    uint8_t c[w * h];
    mazeGen(c, w, h, seed * 977);
    // Walls agree between neighbours; the edge is closed.
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const uint8_t v = c[y * w + x];
        if (x == 0) TEST_ASSERT_TRUE(v & kWallW);
        if (x == w - 1) TEST_ASSERT_TRUE(v & kWallE);
        if (y == 0) TEST_ASSERT_TRUE(v & kWallN);
        if (y == h - 1) TEST_ASSERT_TRUE(v & kWallS);
        if (x < w - 1) TEST_ASSERT_EQUAL(!!(v & kWallE), !!(c[y * w + x + 1] & kWallW));
        if (y < h - 1) TEST_ASSERT_EQUAL(!!(v & kWallS), !!(c[(y + 1) * w + x] & kWallN));
      }
    // Flood fill from the start reaches all cells (so the goal too).
    bool seen[w * h] = {};
    int q[w * h], head = 0, tail = 0;
    q[tail++] = 0; seen[0] = true;
    while (head < tail) {
      const int i = q[head++], x = i % w, y = i / w;
      const int nb[4] = {i - w, i + 1, i + w, i - 1};
      const uint8_t wall[4] = {kWallN, kWallE, kWallS, kWallW};
      const bool ok[4] = {y > 0, x < w - 1, y < h - 1, x > 0};
      for (int d = 0; d < 4; ++d)
        if (ok[d] && !(c[i] & wall[d]) && !seen[nb[d]]) { seen[nb[d]] = true; q[tail++] = nb[d]; }
    }
    TEST_ASSERT_EQUAL_INT(w * h, tail);
  }
}

// ── Coins and the shop ───────────────────────────────────────────────────
void test_coins_are_capped_and_abandoning_pays_nothing() {
  for (int g = 0; g < kCount; ++g) {
    TEST_ASSERT_EQUAL_INT(0, coinsFor((Id)g, -1));
    for (int s = 0; s < 500; s += 7) {
      const int c = coinsFor((Id)g, s);
      TEST_ASSERT_TRUE(c >= 0 && c <= kMaxCoinsPerGame);
      TEST_ASSERT_TRUE(coinsFor((Id)g, s + 1) >= c);   // a better score never pays less
    }
  }
  TEST_ASSERT_TRUE(coinsFor(Id::TicTacToe, 2) > coinsFor(Id::TicTacToe, 1));
  TEST_ASSERT_TRUE(coinsFor(Id::TicTacToe, 1) > coinsFor(Id::TicTacToe, 0));
}

void test_buy_block_reasons() {
  TEST_ASSERT_EQUAL_STRING("", buyBlock(0, kShop[0].price, 0));
  TEST_ASSERT_EQUAL_STRING("NEED MORE COINS", buyBlock(0, kShop[0].price - 1, 0));
  TEST_ASSERT_EQUAL_STRING("YOU HAVE IT", buyBlock(0, 999, 1u));
  TEST_ASSERT_EQUAL_STRING("PICK SOMETHING", buyBlock(-1, 999, 0));
  // Every hat has art in hats.json order (0..5), every toy is a real item.
  for (int i = 0; i < kShopCount; ++i) {
    if (kShop[i].kind == Kind::Hat) TEST_ASSERT_TRUE(kShop[i].art < 6);
    else TEST_ASSERT_TRUE(kShop[i].art >= 6 && kShop[i].art <= 10);
  }
}

// ── Streaks and reminders ────────────────────────────────────────────────
void test_streak() {
  TEST_ASSERT_EQUAL_UINT16(0, streak(0, false));
  TEST_ASSERT_EQUAL_UINT16(1, streak(0, true));
  TEST_ASSERT_EQUAL_UINT16(3, streak(0b0111, false));
  TEST_ASSERT_EQUAL_UINT16(4, streak(0b0111, true));
  TEST_ASSERT_EQUAL_UINT16(0, streak(0b0110, false));   // yesterday missed
}

void test_chore_window_and_days() {
  const uint16_t at = 19 * 60;          // 7 PM
  const uint8_t weekdays = 0b0111110;   // Mon..Fri
  TEST_ASSERT_TRUE(choreDue(at, weekdays, 1, at));
  TEST_ASSERT_TRUE(choreDue(at, weekdays, 1, at + kChoreWindowMin - 1));
  TEST_ASSERT_FALSE(choreDue(at, weekdays, 1, at + kChoreWindowMin));
  TEST_ASSERT_FALSE(choreDue(at, weekdays, 1, at - 1));
  TEST_ASSERT_FALSE(choreDue(at, weekdays, 0, at));   // Sunday is off
}

// ── Player text: numbers come from game state, never typed into a string ──
// Upper-case string literals in the game screens are player text. They may
// hold printf fields (%d) but no digits or number words.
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

void test_player_text_has_no_typed_numbers() {
  static const char* const kFiles[] = {"src/ui/pixel_games.cpp", "src/ui/pixel_shop.cpp", "src/games_logic.h"};
  static const char* const kWords[] = {" ONE ", " TWO ", " THREE ", " FOUR ", " FIVE ", " TEN "};
  for (const char* path : kFiles) {
    const std::string raw = readFile(path);
    TEST_ASSERT_TRUE_MESSAGE(!raw.empty(), path);
    // Drop // comments (outside strings and char literals).
    std::string src;
    bool str = false, chr = false;
    for (size_t i = 0; i < raw.size(); ++i) {
      const char ch = raw[i];
      if (!str && !chr && ch == '/' && i + 1 < raw.size() && raw[i + 1] == '/') {
        while (i < raw.size() && raw[i] != '\n') ++i;
        src += '\n';
        continue;
      }
      if (!chr && ch == '"' && (i == 0 || raw[i - 1] != '\\')) str = !str;
      else if (!str && ch == '\'' && (i == 0 || raw[i - 1] != '\\')) chr = !chr;
      src += ch;
    }
    for (size_t i = 0; i < src.size(); ++i) {
      if (src[i] != '"' || (i && (src[i - 1] == '\\' || src[i - 1] == '\''))) continue;
      const size_t j = src.find('"', i + 1);
      if (j == std::string::npos) break;
      std::string lit = src.substr(i + 1, j - i - 1);
      i = j;
      bool upper = false;
      for (char ch : lit) if (isupper((unsigned char)ch)) upper = true;
      for (char ch : lit) if (islower((unsigned char)ch)) upper = false;
      if (!upper) continue;
      for (size_t k = 0; k < lit.size(); ++k) {
        if (lit[k] == '%') { while (k < lit.size() && !isalpha((unsigned char)lit[k])) ++k; continue; }
        TEST_ASSERT_FALSE_MESSAGE(isdigit((unsigned char)lit[k]), lit.c_str());
      }
      std::string padded = " " + lit + " ";
      for (const char* w : kWords) TEST_ASSERT_TRUE_MESSAGE(padded.find(w) == std::string::npos, lit.c_str());
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ttt_result_and_lines);
  RUN_TEST(test_ttt_pet_takes_a_win_and_only_plays_free_cells);
  RUN_TEST(test_ttt_pet_is_beatable);
  RUN_TEST(test_shells_follow_tracks_the_ball);
  RUN_TEST(test_maze_every_cell_reachable_and_walls_match);
  RUN_TEST(test_coins_are_capped_and_abandoning_pays_nothing);
  RUN_TEST(test_buy_block_reasons);
  RUN_TEST(test_streak);
  RUN_TEST(test_chore_window_and_days);
  RUN_TEST(test_player_text_has_no_typed_numbers);
  return UNITY_END();
}
