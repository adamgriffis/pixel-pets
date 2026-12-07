#pragma once
// Pure game rules for the mini-games, the coin shop and step streaks. No
// hardware or drawing, so native tests include this header directly.
#include <stdint.h>
#include <string.h>

namespace games {

// ── The games ──────────────────────────────────────────────────────────────
enum class Id : uint8_t { Catch, CopyMe, Shells, TicTacToe, BugPop, Hop, Dig, Maze, Tug, Count };
constexpr int kCount = (int)Id::Count;

struct Info {
  const char* name;      // picker label, upper case for the pixel font
  const char* how;       // one line shown before the game starts
};
inline const Info& info(Id id) {
  static const Info k[kCount] = {
    {"CATCH",    "CATCH TREATS. DODGE POOP!"},
    {"COPY ME",  "WATCH, THEN TAP THE SAME FOODS"},
    {"SHELLS",   "KEEP YOUR EYE ON THE BALL"},
    {"X AND O",  "MAKE A LINE OF X MARKS TO WIN"},
    {"BUG POP",  "TAP THE BUGS BEFORE THEY HIDE"},
    {"HOP",      "TAP TO JUMP OVER THE LOGS"},
    {"DIG",      "SHAKE OR TAP TO DIG"},
    {"MAZE",     "TILT TO ROLL THE BALL HOME"},
    {"TUG",      "TAP FAST TO PULL THE ROPE"},
  };
  return k[(int)id];
}

// Coins a finished game pays. `score` is the game's own result:
//   Catch, BugPop: points; CopyMe: rounds copied; Shells: rounds won of kShellRounds;
//   TicTacToe and Tug: 2 win, 1 draw, 0 loss; Hop: logs jumped;
//   Dig: things found; Maze: seconds left on the clock (0 = ran out).
constexpr int kMaxCoinsPerGame = 10;
inline int coinsFor(Id id, int score) {
  if (score < 0) return 0;                 // abandoned
  int c = 0;
  switch (id) {
    case Id::Catch:     c = score / 3; break;
    case Id::BugPop:    c = score / 3; break;
    case Id::CopyMe:    c = score; break;
    case Id::Shells:    c = score * 2; break;
    case Id::TicTacToe: c = score == 2 ? 5 : score == 1 ? 3 : 1; break;
    case Id::Tug:       c = score == 2 ? 5 : score == 1 ? 3 : 2; break;
    case Id::Hop:       c = score / 2; break;
    case Id::Dig:       c = score; break;
    case Id::Maze:      c = score > 0 ? 3 + score / 10 : 1; break;
    default: break;
  }
  return c < 0 ? 0 : c > kMaxCoinsPerGame ? kMaxCoinsPerGame : c;
}

// ── X and O (tic-tac-toe) ──────────────────────────────────────────────────
// Board cells 0..8, row by row: 0 empty, 1 kid (X), 2 pet (O).
constexpr uint8_t kLines[8][3] = {
  {0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};

// 0 nobody yet, 1 or 2 a winner, 3 a draw (board full).
inline uint8_t tttResult(const uint8_t b[9]) {
  for (const auto& l : kLines)
    if (b[l[0]] && b[l[0]] == b[l[1]] && b[l[1]] == b[l[2]]) return b[l[0]];
  for (int i = 0; i < 9; ++i) if (!b[i]) return 0;
  return 3;
}
// The winning line's index into kLines, or -1.
inline int tttWinLine(const uint8_t b[9]) {
  for (int i = 0; i < 8; ++i) {
    const auto& l = kLines[i];
    if (b[l[0]] && b[l[0]] == b[l[1]] && b[l[1]] == b[l[2]]) return i;
  }
  return -1;
}

// A move that wins now for `who`, else -1.
inline int tttWinningMove(const uint8_t b[9], uint8_t who) {
  for (int i = 0; i < 9; ++i) {
    if (b[i]) continue;
    uint8_t t[9];
    memcpy(t, b, 9);
    t[i] = who;
    if (tttResult(t) == who) return i;
  }
  return -1;
}

// The pet's move. It always takes a win and blocks the kid's win; otherwise
// it plays a random free cell `mistakes` percent of the time (so a kid can
// beat it), else centre, a corner, then an edge. -1 when the board is full.
inline int tttPetMove(const uint8_t b[9], uint32_t rnd, int mistakes) {
  int m = tttWinningMove(b, 2);
  if (m >= 0) return m;
  m = tttWinningMove(b, 1);
  if (m >= 0 && (int)(rnd % 100) >= mistakes / 2) return m;
  int freeCells[9], n = 0;
  for (int i = 0; i < 9; ++i) if (!b[i]) freeCells[n++] = i;
  if (!n) return -1;
  if ((int)((rnd >> 8) % 100) < mistakes) return freeCells[(rnd >> 16) % n];
  static const int kPref[9] = {4, 0, 2, 6, 8, 1, 3, 5, 7};
  for (int p : kPref) if (!b[p]) return p;
  return freeCells[0];
}

// ── Shells ─────────────────────────────────────────────────────────────────
// Where the ball ends up after swapping the cups at positions (a, b) in turn.
inline int shellsFollow(int ball, const uint8_t* swaps, int n) {
  for (int i = 0; i < n; ++i) {
    const int a = swaps[2 * i], b = swaps[2 * i + 1];
    if (ball == a) ball = b;
    else if (ball == b) ball = a;
  }
  return ball;
}
constexpr int kShellRounds = 3;
// Swaps for round `round` (0..kShellRounds-1): more swaps each round.
inline int shellsSwapCount(int round) { return 3 + round * 2; }

// ── Copy me ───────────────────────────────────────────────────────────────
// The sequence grows by one food each round, from 2 foods up to kCopyMax.
constexpr int kCopyMax = 12;
inline int copyLength(int round) { int n = 2 + round; return n > kCopyMax ? kCopyMax : n; }

// ── Maze ──────────────────────────────────────────────────────────────────
// Cells row by row; each holds its walls: 1 north, 2 east, 4 south, 8 west.
// A depth-first maze: every cell reachable, exactly one path between two cells.
constexpr int kMazeMaxCells = 64;
enum : uint8_t { kWallN = 1, kWallE = 2, kWallS = 4, kWallW = 8 };
inline void mazeGen(uint8_t* cells, int w, int h, uint32_t seed) {
  const int n = w * h;
  for (int i = 0; i < n; ++i) cells[i] = kWallN | kWallE | kWallS | kWallW;
  if (n <= 0 || n > kMazeMaxCells) return;
  bool seen[kMazeMaxCells] = {};
  int stack[kMazeMaxCells], top = 0;
  stack[top++] = 0;
  seen[0] = true;
  uint32_t r = seed | 1;
  while (top) {
    const int c = stack[top - 1], cx = c % w, cy = c / w;
    int opts[4], k = 0;
    if (cy > 0 && !seen[c - w])     opts[k++] = 0;
    if (cx < w - 1 && !seen[c + 1]) opts[k++] = 1;
    if (cy < h - 1 && !seen[c + w]) opts[k++] = 2;
    if (cx > 0 && !seen[c - 1])     opts[k++] = 3;
    if (!k) { --top; continue; }
    r = r * 1664525u + 1013904223u;
    const int d = opts[(r >> 16) % k];
    static const int kDx[4] = {0, 1, 0, -1}, kDy[4] = {-1, 0, 1, 0};
    static const uint8_t kOut[4] = {kWallN, kWallE, kWallS, kWallW}, kIn[4] = {kWallS, kWallW, kWallN, kWallE};
    const int nb = (cy + kDy[d]) * w + cx + kDx[d];
    cells[c] &= (uint8_t)~kOut[d];
    cells[nb] &= (uint8_t)~kIn[d];
    seen[nb] = true;
    stack[top++] = nb;
  }
}

// ── Coin shop ─────────────────────────────────────────────────────────────
enum class Kind : uint8_t { Hat, Toy };
struct ShopItem {
  const char* id;        // stable id (saves keep the bit index, see below)
  const char* name;
  Kind        kind;
  uint16_t    price;
  uint8_t     art;       // hat index in /fs/hats.pxit, or a pixel_art::Item for toys
};
// Item art indices for toys, matching pixel_art::Item (Ball=6, PlushMouse=7,
// Teddy=8, Bone=9, Frisbee=10).
constexpr ShopItem kShop[] = {
  {"party_hat",    "PARTY HAT",    Kind::Hat, 15, 0},
  {"beanie",       "BEANIE",       Kind::Hat, 20, 3},
  {"flower_crown", "FLOWER CROWN", Kind::Hat, 25, 4},
  {"cowboy_hat",   "COWBOY HAT",   Kind::Hat, 30, 5},
  {"top_hat",      "TOP HAT",      Kind::Hat, 35, 2},
  {"crown",        "CROWN",        Kind::Hat, 50, 1},
  {"ball",         "BALL",         Kind::Toy, 8,  6},
  {"frisbee",      "FRISBEE",      Kind::Toy, 10, 10},
  {"bone",         "BONE",         Kind::Toy, 10, 9},
  {"plush_mouse",  "TOY MOUSE",    Kind::Toy, 12, 7},
  {"teddy",        "TEDDY",        Kind::Toy, 18, 8},
};
constexpr int kShopCount = sizeof kShop / sizeof kShop[0];
static_assert(kShopCount <= 32, "owned items are a 32-bit mask");

// Why an item can't be bought right now, or "" when it can.
inline const char* buyBlock(int item, uint32_t coins, uint32_t ownedMask) {
  if (item < 0 || item >= kShopCount) return "PICK SOMETHING";
  if (ownedMask & (1u << item)) return "YOU HAVE IT";
  if (coins < kShop[item].price) return "NEED MORE COINS";
  return "";
}

// ── Step streaks ───────────────────────────────────────────────────────────
// `metMask` bit i = history day i (0 = yesterday) met the goal it had then.
// The streak is the run of met days back from yesterday, plus today once
// today's goal is met.
constexpr uint32_t kNoRecord = 0xFFFFFFFFu;
inline uint16_t pastRun(uint32_t metMask) {
  uint16_t n = 0;
  while (n < 32 && ((metMask >> n) & 1u)) ++n;
  return n;
}
inline uint16_t streak(uint32_t metMask, bool todayMet) {
  return pastRun(metMask) + (todayMet ? 1 : 0);
}

// ── Chore reminders ────────────────────────────────────────────────────────
// A reminder rings from its minute of the day for kChoreWindowMin minutes
// (so a device that was asleep at that minute still reminds), on its
// weekdays (bit 0 = Sunday ... bit 6 = Saturday). The caller rings it once a day.
constexpr int kChoreWindowMin = 30;
inline bool choreDue(uint16_t choreMinute, uint8_t days, int weekday, int minuteOfDay) {
  if (weekday < 0 || weekday > 6 || !(days & (1u << weekday))) return false;
  return minuteOfDay >= choreMinute && minuteOfDay < choreMinute + kChoreWindowMin;
}

}  // namespace games
