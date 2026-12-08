// The games picker (Screen::GameMenu) and the mini-games (Screen::MiniGame):
// copy me, shells, X and O, bug pop, hop, dig, maze and tug. Rules and
// rewards live in games_logic.h; the treat-catch game is in pixel_screens.cpp.
#include "pixel_internal.h"
#include "../games_logic.h"
#include "../tug_link.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;
using packs::PetState;
using games::Id;

namespace {
constexpr int kW = 240, kH = 320, kTop = 25;

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = middle_center, bool bold = true,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

// "1 BUG" / "3 BUGS".
void plural(char* out, size_t n, int count, const char* one, const char* many) {
  snprintf(out, n, "%d %s", count, count == 1 ? one : many);
}

uint32_t g_rng = 1;
uint32_t rnd() { g_rng = g_rng * 1664525u + 1013904223u; return g_rng >> 8; }
int rndIn(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

// ── Shared frame ──────────────────────────────────────────────────────────
constexpr uint32_t kIntroMs = 1800;
struct Mini {
  Id       id = Id::CopyMe;
  uint32_t start = 0, last = 0, overAt = 0;
  bool     over = false, reported = false;
  int      score = 0;
  uint8_t  outcome = 0;       // 0 lost, 1 tie, 2 won (X and O, tug, maze)
  char     cause[32] = "";    // what ended it, for the result card
} m;

bool introShowing(uint32_t now) { return now - m.start < kIntroMs; }
bool playing(uint32_t now) { return !m.over && !introShowing(now); }
float frameDt(uint32_t now) {
  float dt = m.last ? (now - m.last) / 1000.0f : 0;
  m.last = now;
  return dt > 0.1f ? 0.1f : dt;
}
void finish(uint32_t now, int score, const char* cause, uint8_t outcome = 0) {
  if (m.over) return;
  m.over = true;
  m.overAt = now;
  m.score = score;
  m.outcome = outcome;
  snprintf(m.cause, sizeof m.cause, "%s", cause);
}

void topBar(M5Canvas& c, const char* right) {
  c.fillRect(0, 0, kW, 24, kBar);
  c.drawFastHLine(0, 24, kW, kInk);
  icon(c, Icon::Back, 8, 8, kInk, 1);
  label(c, games::info(m.id).name, kW / 2, 13);
  if (right && right[0]) label(c, right, kW - 8, 13, middle_right);
}

void secondsLeft(char* out, size_t n, uint32_t now, uint32_t lengthMs) {
  const uint32_t t = now - m.start > kIntroMs ? now - m.start - kIntroMs : 0;
  const int left = t >= lengthMs ? 0 : (int)((lengthMs - t + 999) / 1000);
  snprintf(out, n, "%d", left);
}

void intro(M5Canvas& c, uint32_t now) {
  if (!introShowing(now)) return;
  c.fillRect(14, 112, kW - 28, 72, kWhite);
  c.drawRect(14, 112, kW - 28, 72, kInk);
  c.drawRect(16, 114, kW - 32, 68, kInk);
  bigText(c, games::info(m.id).name, kW / 2, 134, 2, kHeart);
  label(c, games::info(m.id).how, kW / 2, 164, middle_center, false);
}

// ── Copy me ───────────────────────────────────────────────────────────────
const Item kCopyFoods[4] = {Item::Apple, Item::Berries, Item::Fish, Item::Meat};
const uint16_t kCopyLit[4] = {lgfx::color565(255, 150, 150), lgfx::color565(200, 170, 255),
                              lgfx::color565(150, 210, 255), lgfx::color565(255, 210, 140)};
enum class CopyPhase : uint8_t { Show, Input, Good };
struct Copy {
  uint8_t   seq[games::kCopyMax];
  int       round = 0, shown = 0, typed = 0;
  CopyPhase phase = CopyPhase::Show;
  uint32_t  phaseAt = 0, litUntil = 0;
  int       lit = -1;
} cp;

void padRect(int i, int& x, int& y, int& w, int& h) {
  w = 104; h = 84;
  x = 12 + (i % 2) * 112;
  y = 124 + (i / 2) * 94;
}
uint32_t copyOnMs() { int t = 560 - cp.round * 30; return t < 300 ? 300 : t; }

void copyStart(uint32_t now) {
  cp = Copy();
  for (auto& s : cp.seq) s = (uint8_t)(rnd() % 4);
  cp.phaseAt = now + kIntroMs + 300;
}

void copyStep(uint32_t now) {
  if (!playing(now) || (int32_t)(now - cp.phaseAt) < 0) return;
  const int len = games::copyLength(cp.round);
  if (cp.phase == CopyPhase::Show) {
    const uint32_t on = copyOnMs(), step = on + 220;
    const int i = (int)((now - cp.phaseAt) / step);
    if (i >= len) { cp.phase = CopyPhase::Input; cp.typed = 0; cp.lit = -1; return; }
    cp.lit = (now - cp.phaseAt) % step < on ? cp.seq[i] : -1;
    cp.litUntil = now + 30;
  } else if (cp.phase == CopyPhase::Good) {
    if (cp.round + 1 >= games::kCopyMax - 1) { finish(now, cp.round + 1, "YOU COPIED THEM ALL!", 2); return; }
    cp.round++;
    cp.phase = CopyPhase::Show;
    cp.phaseAt = now + 200;
  }
}

void drawCopy(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  copyStep(now);
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  const bool good = cp.phase == CopyPhase::Good;
  drawPetAt(c, kW / 2, 104, m.over ? PetState::Sad : good ? PetState::Happy : PetState::Idle, now, 1);
  const char* msg = cp.phase == CopyPhase::Show ? "WATCH ME..." : good ? "YES! MORE..." : "YOUR TURN!";
  if (playing(now)) label(c, msg, kW / 2, 34);
  for (int i = 0; i < 4; ++i) {
    int x, y, w, h;
    padRect(i, x, y, w, h);
    const bool on = cp.lit == i && (int32_t)(cp.litUntil - now) > 0;
    c.fillRect(x + 3, y + 3, w, h, kInk);
    c.fillRect(x, y, w, h, on ? kCopyLit[i] : kWhite);
    c.drawRect(x, y, w, h, kInk);
    pixel_art::drawItem(c, kCopyFoods[i], x + w / 2, y + h / 2, on ? 4 : 3);
  }
  // Progress dots for this round.
  const int len = games::copyLength(cp.round);
  for (int i = 0; i < len && cp.phase == CopyPhase::Input; ++i)
    c.fillRect(kW / 2 - len * 6 + i * 12, 112, 8, 6, i < cp.typed ? kHeart : kTrack);
  char s[16];
  snprintf(s, sizeof s, "ROUND %d", cp.round + 1);
  topBar(c, s);
}

void touchCopy(const View& v, int x, int y) {
  const uint32_t now = v.now;
  if (!playing(now) || cp.phase != CopyPhase::Input) return;
  for (int i = 0; i < 4; ++i) {
    int px, py, w, h;
    padRect(i, px, py, w, h);
    if (!inside(x, y, px, py, w, h)) continue;
    cp.lit = i;
    cp.litUntil = now + 260;
    if (cp.seq[cp.typed] != i) {
      finish(now, cp.round, "OOPS! THAT WAS A DIFFERENT FOOD");
      return;
    }
    burst(Item::Sparkle, px + w / 2, py + h / 2, 3, now);
    if (++cp.typed >= games::copyLength(cp.round)) {
      cp.phase = CopyPhase::Good;
      cp.phaseAt = now + 700;
      burst(Item::Heart, kW / 2, 60, 5, now);
    }
    return;
  }
}

// ── Shells ────────────────────────────────────────────────────────────────
enum class ShellPhase : uint8_t { Peek, Shuffle, Pick, Reveal };
struct Shells {
  int        round = 0, wins = 0, ball = 0, picked = -1;
  uint8_t    swaps[2 * 9];
  int        nSwaps = 0;
  ShellPhase phase = ShellPhase::Peek;
  uint32_t   phaseAt = 0;
} sh;

constexpr int kCupY = 236;
int slotX(int s) { return 50 + s * 70; }
uint32_t swapMs() { return 540 - sh.round * 110; }

void shellsRound(uint32_t now) {
  sh.ball = rndIn(0, 2);
  sh.picked = -1;
  sh.nSwaps = games::shellsSwapCount(sh.round);
  for (int i = 0; i < sh.nSwaps; ++i) {
    const int a = rndIn(0, 2);
    int b = rndIn(0, 1);
    if (b >= a) ++b;
    sh.swaps[2 * i] = (uint8_t)a;
    sh.swaps[2 * i + 1] = (uint8_t)b;
  }
  sh.phase = ShellPhase::Peek;
  sh.phaseAt = now;
}

void shellsStart(uint32_t now) {
  sh = Shells();
  shellsRound(now + kIntroMs);
}

void drawCup(M5Canvas& c, int cx, int bottom, int lift) {
  const uint16_t brown = lgfx::color565(196, 120, 60), dark = lgfx::color565(140, 80, 40);
  const int y0 = bottom - 48 - lift;
  for (int r = 0; r < 48; ++r) {
    const int half = 14 + r * 8 / 48;
    c.fillRect(cx - half, y0 + r, half * 2, 1, (r > 30 && r < 36) ? dark : brown);
    c.drawPixel(cx - half - 1, y0 + r, kInk);
    c.drawPixel(cx + half, y0 + r, kInk);
  }
  c.drawFastHLine(cx - 14, y0 - 1, 28, kInk);
  c.drawFastHLine(cx - 22, y0 + 48, 44, kInk);
  c.fillRect(cx - 10, y0 + 4, 3, 22, lgfx::color565(230, 170, 110));   // shine
}

void drawShells(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  int pos[3] = {slotX(0), slotX(1), slotX(2)};   // cup x by slot during a swap
  int lift[3] = {0, 0, 0}, hop[3] = {0, 0, 0};
  int ballSlot = sh.ball;
  if (playing(now) || m.over) {
    const uint32_t t = now - sh.phaseAt;
    switch (sh.phase) {
      case ShellPhase::Peek:
        if ((int32_t)(now - sh.phaseAt) < 0) break;
        lift[sh.ball] = t < 1300 ? 34 : t < 1700 ? (int)(34 * (1700 - t) / 400) : 0;
        if (t >= 1800) { sh.phase = ShellPhase::Shuffle; sh.phaseAt = now; }
        break;
      case ShellPhase::Shuffle: {
        const int i = (int)(t / swapMs());
        if (i >= sh.nSwaps) { sh.phase = ShellPhase::Pick; sh.phaseAt = now; break; }
        ballSlot = games::shellsFollow(sh.ball, sh.swaps, i);
        const float f = (t % swapMs()) / (float)swapMs();
        const int a = sh.swaps[2 * i], b = sh.swaps[2 * i + 1];
        pos[a] = (int)(slotX(a) + (slotX(b) - slotX(a)) * f);
        pos[b] = (int)(slotX(b) + (slotX(a) - slotX(b)) * f);
        hop[a] = (int)(sinf(f * 3.1416f) * 14);
        hop[b] = -(int)(sinf(f * 3.1416f) * 6);
        break;
      }
      case ShellPhase::Pick:
        ballSlot = games::shellsFollow(sh.ball, sh.swaps, sh.nSwaps);
        break;
      case ShellPhase::Reveal: {
        ballSlot = games::shellsFollow(sh.ball, sh.swaps, sh.nSwaps);
        const int up = t < 300 ? (int)(34 * t / 300) : 34;
        lift[ballSlot] = up;
        if (sh.picked >= 0) lift[sh.picked] = up;
        if (t >= 1600 && !m.over) {
          if (++sh.round >= games::kShellRounds) {
            finish(now, sh.wins, sh.wins == games::kShellRounds ? "YOU FOUND IT EVERY TIME!" : "THE ROUNDS ARE OVER",
                   sh.wins * 3 >= games::kShellRounds * 2 ? 2 : 0);
          } else {
            shellsRound(now);
          }
        }
        break;
      }
    }
  }
  const bool showBall = lift[ballSlot] > 8;
  if (showBall) pixel_art::drawItem(c, Item::Ball, slotX(ballSlot), kCupY - 14, 2);
  for (int s = 0; s < 3; ++s) drawCup(c, pos[s], kCupY - hop[s], lift[s]);
  const bool happy = sh.phase == ShellPhase::Reveal && sh.picked == ballSlot;
  drawPetAt(c, kW / 2, 150, sh.phase == ShellPhase::Reveal ? (happy ? PetState::Happy : PetState::Sad) : PetState::Idle,
            now, 1);
  if (playing(now)) {
    const char* msg = sh.phase == ShellPhase::Peek ? "THE BALL IS HERE..." : sh.phase == ShellPhase::Shuffle ? "WATCH CLOSELY!"
                    : sh.phase == ShellPhase::Pick ? "WHERE IS THE BALL?" : happy ? "YOU FOUND IT!" : "NOT THIS ONE!";
    c.fillRect(0, 280, kW, 18, kInk);
    label(c, msg, kW / 2, 290, middle_center, true, kCream);
  }
  char s[16];
  snprintf(s, sizeof s, "%d/%d", sh.round < games::kShellRounds ? sh.round + 1 : games::kShellRounds, games::kShellRounds);
  topBar(c, s);
}

void touchShells(const View& v, int x, int y) {
  if (!playing(v.now) || sh.phase != ShellPhase::Pick || y < 150) return;
  for (int s = 0; s < 3; ++s) {
    if (abs(x - slotX(s)) > 32) continue;
    sh.picked = s;
    sh.phase = ShellPhase::Reveal;
    sh.phaseAt = v.now;
    if (s == games::shellsFollow(sh.ball, sh.swaps, sh.nSwaps)) {
      sh.wins++;
      burst(Item::Star, slotX(s), kCupY - 30, 6, v.now);
    }
    return;
  }
}

// ── X and O ───────────────────────────────────────────────────────────────
struct Ttt { uint8_t b[9]; bool petTurn = false; uint32_t petAt = 0, endAt = 0; } tt;
constexpr int kTx = 30, kTy = 64, kTc = 60;

void tttStart(uint32_t now) {
  tt = Ttt();
  memset(tt.b, 0, 9);
  (void)now;
}

void tttCheck(const View& v, uint32_t now) {
  const uint8_t r = games::tttResult(tt.b);
  if (!r || tt.endAt) return;
  tt.endAt = now + 1100;
  if (r == 1) burst(Item::Star, kW / 2, 150, 8, now);
}

void drawTtt(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  if (playing(now) && tt.petTurn && (int32_t)(now - tt.petAt) >= 0 && !tt.endAt) {
    const int mv = games::tttPetMove(tt.b, rnd(), 40);
    if (mv >= 0) tt.b[mv] = 2;
    tt.petTurn = false;
    tttCheck(v, now);
  }
  if (tt.endAt && (int32_t)(now - tt.endAt) >= 0 && !m.over) {
    const uint8_t r = games::tttResult(tt.b);
    char who[40];
    snprintf(who, sizeof who, "%s WINS THIS TIME", v.petName && v.petName[0] ? v.petName : "YOUR PET");
    for (char* p = who; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32;
    if (r == 1) finish(now, 2, "YOU MADE A LINE!", 2);
    else if (r == 2) finish(now, 0, who, 0);
    else finish(now, 1, "NO MORE SPACES", 1);
  }
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  c.fillRect(kTx, kTy, kTc * 3, kTc * 3, kWhite);
  for (int i = 1; i < 3; ++i) {
    c.fillRect(kTx + i * kTc - 2, kTy, 4, kTc * 3, kInk);
    c.fillRect(kTx, kTy + i * kTc - 2, kTc * 3, 4, kInk);
  }
  const uint16_t blue = lgfx::color565(60, 110, 220);
  for (int i = 0; i < 9; ++i) {
    const int cx = kTx + (i % 3) * kTc + kTc / 2, cy = kTy + (i / 3) * kTc + kTc / 2;
    if (tt.b[i] == 1) {
      for (int k = -16; k <= 16; ++k) {
        c.fillRect(cx + k - 2, cy + k - 2, 5, 5, blue);
        c.fillRect(cx + k - 2, cy - k - 2, 5, 5, blue);
      }
    } else if (tt.b[i] == 2) {
      for (int a = 0; a < 48; ++a) {
        const float t = a / 48.0f * 6.2832f;
        c.fillRect(cx + (int)(cosf(t) * 16) - 2, cy + (int)(sinf(t) * 16) - 2, 5, 5, kHeart);
      }
    }
  }
  const int line = games::tttWinLine(tt.b);
  if (line >= 0 && (now / 200) % 2) {
    const uint8_t* l = games::kLines[line];
    for (int k = 0; k < 3; ++k)
      c.drawRect(kTx + (l[k] % 3) * kTc + 3, kTy + (l[k] / 3) * kTc + 3, kTc - 6, kTc - 6, kHeart);
  }
  const uint8_t r = games::tttResult(tt.b);
  PetState st = r == 2 ? PetState::Happy : r == 1 ? PetState::Sad : tt.petTurn ? PetState::Idle : PetState::Idle;
  drawPetAt(c, 50, 312, st, now, 1);
  if (playing(now) && !r) {
    char s[40];
    if (tt.petTurn) snprintf(s, sizeof s, "HMM, LET ME THINK...");
    else snprintf(s, sizeof s, "YOUR TURN: YOU ARE X");
    label(c, s, 150, 270, middle_center, true);
  }
  topBar(c, "");
}

void touchTtt(const View& v, int x, int y) {
  const uint32_t now = v.now;
  if (!playing(now) || tt.petTurn || tt.endAt) return;
  if (!inside(x, y, kTx, kTy, kTc * 3, kTc * 3)) return;
  const int i = (y - kTy) / kTc * 3 + (x - kTx) / kTc;
  if (i < 0 || i > 8 || tt.b[i]) return;
  tt.b[i] = 1;
  tttCheck(v, now);
  if (!tt.endAt) { tt.petTurn = true; tt.petAt = now + 650; }
}

// ── Bug pop ───────────────────────────────────────────────────────────────
constexpr uint32_t kBugMs = 30000;
struct Bug { int hole = -1; uint32_t born = 0, life = 0; bool popped = false; };
struct BugGame { Bug bugs[3]; uint32_t nextAt = 0; int score = 0; } bg;
int holeX(int h) { return 50 + (h % 3) * 70; }
int holeY(int h) { return 104 + (h / 3) * 72; }

void bugStart(uint32_t now) { bg = BugGame(); bg.nextAt = now + kIntroMs + 400; }

void drawBugs(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  const uint32_t t = now - m.start > kIntroMs ? now - m.start - kIntroMs : 0;
  if (playing(now) && t >= kBugMs) finish(now, bg.score, "TIME'S UP!");
  const float f = t / (float)kBugMs;
  if (playing(now) && (int32_t)(now - bg.nextAt) >= 0) {
    for (auto& b : bg.bugs) {
      if (b.hole >= 0 && now - b.born < b.life) continue;
      int h = rndIn(0, 8);
      for (auto& o : bg.bugs) if (o.hole == h && now - o.born < o.life) h = (h + 4) % 9;
      b = Bug{h, now, (uint32_t)(1150 - f * 500), false};
      break;
    }
    bg.nextAt = now + (uint32_t)(820 - f * 420) + rndIn(0, 200);
  }
  for (int h = 0; h < 9; ++h) {
    c.fillEllipse(holeX(h), holeY(h) + 22, 26, 9, kInk);
    c.fillEllipse(holeX(h), holeY(h) + 21, 23, 7, lgfx::color565(90, 60, 40));
  }
  for (auto& b : bg.bugs) {
    if (b.hole < 0 || now - b.born >= b.life || b.popped) continue;
    const uint32_t a = now - b.born;
    const int up = a < 150 ? (int)(a * 20 / 150) : a > b.life - 150 ? (int)((b.life - a) * 20 / 150) : 20;
    c.setClipRect(holeX(b.hole) - 30, 0, 60, holeY(b.hole) + 22);
    pixel_art::drawItem(c, Item::Bug, holeX(b.hole), holeY(b.hole) + 24 - up, 3);
    c.clearClipRect();
  }
  drawParticles(c, now);
  char s[16];
  secondsLeft(s, sizeof s, now, kBugMs);
  topBar(c, s);
  char sc[16];
  snprintf(sc, sizeof sc, "%d", bg.score);
  c.fillRect(0, 300, kW, 20, kInk);
  label(c, sc, kW / 2, 310, middle_center, true, kCream);
}

void touchBugs(const View& v, int x, int y) {
  const uint32_t now = v.now;
  if (!playing(now)) return;
  for (auto& b : bg.bugs) {
    if (b.hole < 0 || b.popped || now - b.born >= b.life) continue;
    if (abs(x - holeX(b.hole)) < 32 && abs(y - holeY(b.hole)) < 34) {
      b.popped = true;
      bg.score++;
      burst(Item::Sparkle, holeX(b.hole), holeY(b.hole), 5, now);
      return;
    }
  }
}

// ── Hop ───────────────────────────────────────────────────────────────────
constexpr int kGround = 262, kHopX = 64;
struct Log { float x; bool alive, passed; };
struct HopGame { float y = 0, vy = 0, speed = 110, gap = 0; Log logs[4]; int score = 0; } hp;

void hopStart(uint32_t now) { hp = HopGame(); hp.gap = 120; (void)now; }

void drawLog(M5Canvas& c, int x) {
  const uint16_t bark = lgfx::color565(150, 90, 50), wood = lgfx::color565(230, 180, 120);
  c.fillRect(x - 13, kGround - 18, 26, 18, bark);
  c.drawRect(x - 13, kGround - 18, 26, 18, kInk);
  c.fillEllipse(x + 11, kGround - 9, 5, 8, wood);
  c.drawEllipse(x + 11, kGround - 9, 5, 8, kInk);
  c.drawPixel(x + 11, kGround - 9, kInk);
}

void drawHop(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  const float dt = frameDt(now);
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  c.fillRect(0, kGround, kW, kH - kGround, lgfx::color565(120, 180, 80));
  c.drawFastHLine(0, kGround, kW, kInk);
  if (playing(now)) {
    hp.speed += 5.0f * dt;
    if (hp.speed > 260) hp.speed = 260;
    hp.vy += 1300.0f * dt;
    hp.y += hp.vy * dt;
    if (hp.y > 0) { hp.y = 0; hp.vy = 0; }
    hp.gap -= hp.speed * dt;
    if (hp.gap <= 0) {
      for (auto& l : hp.logs) if (!l.alive) { l = Log{(float)kW + 20, true, false}; break; }
      hp.gap = (float)rndIn(150, 280) + hp.speed * 0.4f;
    }
    for (auto& l : hp.logs) {
      if (!l.alive) continue;
      l.x -= hp.speed * dt;
      if (l.x < -20) l.alive = false;
      if (!l.passed && l.x < kHopX - 16) { l.passed = true; hp.score++; }
      if (fabsf(l.x - kHopX) < 26 && hp.y > -18) {
        finish(now, hp.score, "BONK! YOU HIT A LOG");
        burst(Item::Star, kHopX, kGround - 40, 6, now);
      }
    }
  }
  for (auto& l : hp.logs) if (l.alive) drawLog(c, (int)l.x);
  const PetState st = m.over ? PetState::Sad : hp.y < 0 ? PetState::Happy : playing(now) ? PetState::Walk : PetState::Idle;
  drawPetAt(c, kHopX, kGround + 4 + (int)hp.y, st, now, 1);
  drawParticles(c, now);
  char s[16];
  snprintf(s, sizeof s, "%d", hp.score);
  topBar(c, s);
}

void touchHop(const View& v, int y) {
  if (!playing(v.now) || y < 30) return;
  if (hp.y >= 0) hp.vy = -470;
}

// ── Dig ───────────────────────────────────────────────────────────────────
constexpr uint32_t kDigMs = 20000;
const Item kFinds[] = {Item::Bone, Item::Coin, Item::Fish, Item::Star, Item::Gift, Item::Apple, Item::Ball};
struct Clod { float x, y, vx, vy; uint32_t born; };
struct DigGame {
  int progress = 0, finds = 0;
  bool high = false;
  uint32_t lastShake = 0, lastDig = 0, foundAt = 0;
  Item found = Item::Bone;
  Clod clods[16];
  int nextClod = 0;
} dg;

void digStart(uint32_t now) { dg = DigGame(); (void)now; }

void dig(uint32_t now, int amount) {
  dg.progress += amount;
  dg.lastDig = now;
  for (int k = 0; k < 2; ++k) {
    dg.clods[dg.nextClod] = Clod{(float)(kW / 2 + rndIn(-20, 20)), 214.0f, (float)rndIn(-90, 90), (float)rndIn(-220, -140), now};
    dg.nextClod = (dg.nextClod + 1) % 16;
  }
  if (dg.progress >= 100) {
    dg.progress = 0;
    dg.finds++;
    dg.found = kFinds[rnd() % (sizeof kFinds / sizeof kFinds[0])];
    dg.foundAt = now;
    burst(Item::Sparkle, kW / 2, 180, 6, now);
  }
}

void drawDig(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  const uint32_t t = now - m.start > kIntroMs ? now - m.start - kIntroMs : 0;
  if (playing(now) && t >= kDigMs) finish(now, dg.finds, "TIME'S UP!");
  // A shake: the raw acceleration jumps over 1.7 g (with a short rest).
  if (playing(now) && v.hasImu) {
    if (!dg.high && v.accelMag > 1.7f && now - dg.lastShake > 140) { dg.high = true; dg.lastShake = now; dig(now, 9); }
    else if (dg.high && v.accelMag < 1.25f) dg.high = false;
  }
  const uint16_t dirt = lgfx::color565(140, 95, 60), dirtDark = lgfx::color565(100, 65, 40);
  c.fillEllipse(kW / 2, 232, 70, 26, kInk);
  c.fillEllipse(kW / 2, 231, 68, 24, dirt);
  c.fillEllipse(kW / 2, 236, 30 + dg.progress / 4, 8 + dg.progress / 12, dirtDark);
  for (auto& k : dg.clods) {
    const float a = (now - k.born) / 1000.0f;
    if (!k.born || a > 0.7f) continue;
    c.fillRect((int)(k.x + k.vx * a), (int)(k.y + k.vy * a + 400 * a * a), 4, 4, dirt);
  }
  const bool digging = now - dg.lastDig < 300;
  drawPetAt(c, 54, 250, digging ? PetState::Playing : PetState::Idle, now, 1, false);
  if (dg.foundAt && now - dg.foundAt < 1400) {
    const int rise = (int)((now - dg.foundAt) / 14);
    pixel_art::drawItem(c, dg.found, kW / 2, 210 - (rise > 60 ? 60 : rise), 3);
  }
  drawParticles(c, now);
  // Progress to the next find.
  c.fillRect(40, 280, kW - 80, 10, kInk);
  c.fillRect(41, 281, (kW - 82) * dg.progress / 100, 8, lgfx::color565(255, 190, 60));
  char s[24];
  secondsLeft(s, sizeof s, now, kDigMs);
  topBar(c, s);
  plural(s, sizeof s, dg.finds, "FIND", "FINDS");
  label(c, s, kW / 2, 302);
  if (playing(now)) label(c, v.hasImu ? "SHAKE ME OR TAP THE DIRT!" : "TAP THE DIRT FAST!", kW / 2, 40);
}

void touchDig(const View& v, int y) {
  if (playing(v.now) && y > 150) dig(v.now, 10);
}

// ── Maze ──────────────────────────────────────────────────────────────────
constexpr int kMw = 6, kMh = 7, kMc = 36, kMx = 12, kMy = 34;
constexpr uint32_t kMazeMs = 60000;
struct MazeGame { uint8_t cells[kMw * kMh]; float x, y, vx = 0, vy = 0; bool held = false; int hx = 0, hy = 0; } mz;

void mazeStart(uint32_t now) {
  mz = MazeGame();
  games::mazeGen(mz.cells, kMw, kMh, now * 2654435761u);
  mz.x = kMx + kMc / 2;
  mz.y = kMy + kMc / 2;
}

void mazeMove(float dx, float dy) {
  constexpr float r = 7, gap = 2;
  // One axis at a time, kept inside the walls of the cell the ball is in.
  mz.x += dx;
  int cx = (int)((mz.x - kMx) / kMc), cy = (int)((mz.y - kMy) / kMc);
  cx = cx < 0 ? 0 : cx >= kMw ? kMw - 1 : cx;
  cy = cy < 0 ? 0 : cy >= kMh ? kMh - 1 : cy;
  uint8_t w = mz.cells[cy * kMw + cx];
  float left = kMx + cx * kMc, top = kMy + cy * kMc;
  if ((w & games::kWallE) && mz.x + r > left + kMc - gap) { mz.x = left + kMc - gap - r; mz.vx *= -0.3f; }
  if ((w & games::kWallW) && mz.x - r < left + gap)       { mz.x = left + gap + r;       mz.vx *= -0.3f; }
  mz.y += dy;
  cx = (int)((mz.x - kMx) / kMc); cy = (int)((mz.y - kMy) / kMc);
  cx = cx < 0 ? 0 : cx >= kMw ? kMw - 1 : cx;
  cy = cy < 0 ? 0 : cy >= kMh ? kMh - 1 : cy;
  w = mz.cells[cy * kMw + cx];
  left = kMx + cx * kMc; top = kMy + cy * kMc;
  if ((w & games::kWallS) && mz.y + r > top + kMc - gap) { mz.y = top + kMc - gap - r; mz.vy *= -0.3f; }
  if ((w & games::kWallN) && mz.y - r < top + gap)       { mz.y = top + gap + r;       mz.vy *= -0.3f; }
}

void drawMaze(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  const float dt = frameDt(now);
  const uint32_t t = now - m.start > kIntroMs ? now - m.start - kIntroMs : 0;
  if (playing(now)) {
    float ax = 0, ay = 0;
    if (v.hasImu) { ax = v.tiltX * 900; ay = v.tiltY * 900; }
    if (mz.held) {
      const float dx = mz.hx - mz.x, dy = mz.hy - mz.y, d = sqrtf(dx * dx + dy * dy);
      if (d > 4) { ax = dx / d * 700; ay = dy / d * 700; }
    }
    mz.vx = (mz.vx + ax * dt) * 0.97f;
    mz.vy = (mz.vy + ay * dt) * 0.97f;
    const float cap = 220;
    if (mz.vx > cap) mz.vx = cap; if (mz.vx < -cap) mz.vx = -cap;
    if (mz.vy > cap) mz.vy = cap; if (mz.vy < -cap) mz.vy = -cap;
    // Small sub-steps so a fast ball can't jump a wall.
    for (int k = 0; k < 4; ++k) mazeMove(mz.vx * dt / 4, mz.vy * dt / 4);
    const int gx = kMx + (kMw - 1) * kMc + kMc / 2, gy = kMy + (kMh - 1) * kMc + kMc / 2;
    if (fabsf(mz.x - gx) < 12 && fabsf(mz.y - gy) < 12) {
      const int left = (int)((kMazeMs - t) / 1000);
      finish(now, left < 1 ? 1 : left, "YOU ROLLED IT HOME!", 2);
      burst(Item::Heart, gx, gy - 10, 8, now);
    } else if (t >= kMazeMs) {
      finish(now, 0, "OUT OF TIME", 0);
    }
  }
  c.fillScreen(lgfx::color565(170, 215, 130));
  for (int i = 0; i < kMw * kMh; ++i) {
    const int x = kMx + (i % kMw) * kMc, y = kMy + (i / kMw) * kMc;
    const uint8_t w = mz.cells[i];
    if (w & games::kWallN) c.fillRect(x - 2, y - 2, kMc + 4, 4, kInk);
    if (w & games::kWallS) c.fillRect(x - 2, y + kMc - 2, kMc + 4, 4, kInk);
    if (w & games::kWallW) c.fillRect(x - 2, y - 2, 4, kMc + 4, kInk);
    if (w & games::kWallE) c.fillRect(x + kMc - 2, y - 2, 4, kMc + 4, kInk);
  }
  const int gx = kMx + (kMw - 1) * kMc + kMc / 2, gy = kMy + (kMh - 1) * kMc + kMc / 2;
  drawPetAtQ(c, gx, gy + 16, m.over && m.outcome == 2 ? PetState::Happy : PetState::Idle, now, 2);
  pixel_art::drawItem(c, Item::Ball, (int)mz.x, (int)mz.y, 1);
  drawParticles(c, now);
  char s[16];
  secondsLeft(s, sizeof s, now, kMazeMs);
  topBar(c, s);
  if (playing(now)) {
    c.fillRect(0, 296, kW, 24, kInk);
    label(c, v.hasImu ? "TILT ME, OR HOLD A FINGER WHERE IT GOES" : "HOLD A FINGER WHERE THE BALL GOES",
          kW / 2, 308, middle_center, false, kCream);
  }
}

// ── Tug ───────────────────────────────────────────────────────────────────
constexpr uint32_t kTugCountMs = 3000, kTugPullMs = 10000, kTugSettleMs = 1200;
enum class TugPhase : uint8_t { Looking, Countdown, Pull, Settle };
struct TugGame {
  TugPhase phase = TugPhase::Looking;
  bool     solo = false, radio = false;
  uint32_t phaseAt = 0;
  int      mine = 0, theirs = 0;
  float    bot = 0, botRate = 5;
} tg;

void tugStart(uint32_t now) {
  tg = TugGame();
  tg.phaseAt = now;
  tg.botRate = 3.0f + rndIn(0, 12) / 10.0f;   // taps a second: a young kid can beat it
  tug::begin();
  tg.radio = true;
}

void tugGo(uint32_t now, bool solo) {
  tg.solo = solo;
  tg.phase = TugPhase::Countdown;
  tg.phaseAt = now;
  if (solo && tg.radio) { tug::end(); tg.radio = false; }
}

void drawTug(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  const float dt = frameDt(now);
  if (tg.radio) tug::tick(now);
  const uint32_t t = now - tg.phaseAt;
  if (!introShowing(now) && !m.over) {
    switch (tg.phase) {
      case TugPhase::Looking:
        if (tg.radio && tug::partnerFound()) tugGo(now, false);
        break;
      case TugPhase::Countdown:
        if (t >= kTugCountMs) { tg.phase = TugPhase::Pull; tg.phaseAt = now; }
        break;
      case TugPhase::Pull:
        if (tg.solo) { tg.bot += tg.botRate * dt; tg.theirs = (int)tg.bot; }
        if (t >= kTugPullMs) { tg.phase = TugPhase::Settle; tg.phaseAt = now; }
        break;
      case TugPhase::Settle:
        if (t >= (tg.solo ? 300u : kTugSettleMs)) {
          char line[32];
          const char* who = tg.solo ? (v.petName && v.petName[0] ? v.petName : "YOUR PET") : "YOUR FRIEND";
          if (tg.mine > tg.theirs) finish(now, 2, "YOU PULLED HARDER!", 2);
          else if (tg.mine == tg.theirs) finish(now, 1, "A PERFECT TIE!", 1);
          else { snprintf(line, sizeof line, "%s PULLED HARDER", who); finish(now, 0, line, 0); }
          for (char* p = m.cause; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32;
        }
        break;
    }
    if (tg.radio && tug::partnerFound()) {
      tug::sendTaps((uint16_t)tg.mine);
      tg.theirs = tug::partnerTaps();
    }
  }
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  const int pull = tg.mine - tg.theirs;
  const int knot = kW / 2 - (pull * 3 > 70 ? 70 : pull * 3 < -70 ? -70 : pull * 3);
  const uint16_t rope = lgfx::color565(220, 180, 110);
  c.fillRect(20, 196, kW - 40, 5, rope);
  c.drawFastHLine(20, 195, kW - 40, kInk);
  c.drawFastHLine(20, 201, kW - 40, kInk);
  c.fillRect(kW / 2 - 1, 210, 2, 14, kInk);   // middle line
  const bool pulling = tg.phase == TugPhase::Pull;
  drawPetAt(c, 36, 236, pulling ? PetState::Playing : PetState::Idle, now, 1, false);
  drawPetAt(c, kW - 36, 236, pulling ? PetState::Playing : PetState::Idle, now, 1, true);
  c.fillRect(knot - 3, 188, 6, 20, kHeart);   // the flag in the middle of the rope
  c.drawRect(knot - 3, 188, 6, 20, kInk);
  label(c, "YOU", 36, 250);
  label(c, tg.solo ? "PET" : tg.phase == TugPhase::Looking ? "?" : "FRIEND", kW - 36, 250);
  char s[40];
  if (!introShowing(now) && !m.over) {
    if (tg.phase == TugPhase::Looking) {
      c.fillRect(14, 50, kW - 28, 110, kWhite);
      c.drawRect(14, 50, kW - 28, 110, kInk);
      label(c, "LOOKING FOR A FRIEND", kW / 2, 66);
      label(c, "ON ANOTHER PET NEARBY...", kW / 2, 80, middle_center, false);
      label(c, "BOTH OPEN TUG TO PLAY", kW / 2, 94, middle_center, false);
      button(c, 30, 112, kW - 60, 34, "PLAY MY PET");
    } else if (tg.phase == TugPhase::Countdown) {
      snprintf(s, sizeof s, "%d", 3 - (int)(t * 3 / kTugCountMs));
      bigText(c, s, kW / 2, 110, 5, kWhite);
      label(c, "GET READY TO TAP!", kW / 2, 150, middle_center, true, kWhite);
    } else {
      bigText(c, "TAP! TAP!", kW / 2, 110, 2, kWhite);
    }
  }
  snprintf(s, sizeof s, "%d - %d", tg.mine, tg.theirs);
  c.fillRect(0, 290, kW, 30, kInk);
  label(c, s, kW / 2, 305, middle_center, true, kCream);
  if (pulling) {
    const int left = (int)((kTugPullMs - (t > kTugPullMs ? kTugPullMs : t) + 999) / 1000);
    snprintf(s, sizeof s, "%d", left);
  } else {
    s[0] = 0;
  }
  topBar(c, s);
}

void touchTug(const View& v, int x, int y) {
  const uint32_t now = v.now;
  if (introShowing(now) || m.over) return;
  if (tg.phase == TugPhase::Looking && inside(x, y, 30, 112, kW - 60, 34)) { tugGo(now, true); return; }
  if (tg.phase == TugPhase::Pull && y > 30) {
    tg.mine++;
    spawn(Item::Sparkle, x, y, 0, -40, now, 300);
  }
}

// ── Picker ────────────────────────────────────────────────────────────────
constexpr int kTiles = games::kCount + 2;   // every game, then the shop and My Stuff
constexpr int kTileH = 42;
void tileRect(int i, int& x, int& y) { x = 8 + (i % 2) * 116; y = 30 + (i / 2) * 48; }
Item tileItem(int i) {
  static const Item k[games::kCount] = {Item::Apple, Item::Berries, Item::Gift, Item::Star, Item::Bug,
                                        Item::Frisbee, Item::Bone, Item::Ball, Item::Heart};
  return i < games::kCount ? k[i] : i == games::kCount ? Item::Coin : Item::Teddy;
}

void miniStart(Id id, uint32_t now) {
  m = Mini();
  m.id = id;
  m.start = now;
  g_rng = now | 1;
  switch (id) {
    case Id::CopyMe:    copyStart(now); break;
    case Id::Shells:    shellsStart(now); break;
    case Id::TicTacToe: tttStart(now); break;
    case Id::BugPop:    bugStart(now); break;
    case Id::Hop:       hopStart(now); break;
    case Id::Dig:       digStart(now); break;
    case Id::Maze:      mazeStart(now); break;
    case Id::Tug:       tugStart(now); break;
    default: break;
  }
}

void resultCard(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  if (!m.over || now - m.overAt < 500) return;
  const int y = 70;
  c.fillRect(16, y, kW - 32, 178, kBar);
  c.drawRect(16, y, kW - 32, 178, kInk);
  const char* title = m.outcome == 2 ? "YOU WIN!" : m.outcome == 1 ? "IT'S A TIE!" : "GOOD TRY!";
  if (m.id == Id::CopyMe || m.id == Id::BugPop || m.id == Id::Hop || m.id == Id::Dig || m.id == Id::Shells)
    title = m.outcome == 2 ? "AMAZING!" : "NICE PLAYING!";
  bigText(c, title, kW / 2, y + 18, 2, kHeart);
  label(c, m.cause, kW / 2, y + 44, middle_center, false);
  char s[40];
  switch (m.id) {
    case Id::CopyMe: plural(s, sizeof s, m.score, "ROUND COPIED", "ROUNDS COPIED"); break;
    case Id::Shells: snprintf(s, sizeof s, "FOUND IT %d OF %d TIMES", m.score, games::kShellRounds); break;
    case Id::BugPop: plural(s, sizeof s, m.score, "BUG POPPED", "BUGS POPPED"); break;
    case Id::Hop:    plural(s, sizeof s, m.score, "LOG JUMPED", "LOGS JUMPED"); break;
    case Id::Dig:    plural(s, sizeof s, m.score, "THING FOUND", "THINGS FOUND"); break;
    case Id::Maze:   if (m.score) plural(s, sizeof s, m.score, "SECOND TO SPARE", "SECONDS TO SPARE");
                     else snprintf(s, sizeof s, "TRY A NEW MAZE"); break;
    case Id::Tug:    snprintf(s, sizeof s, "YOUR TAPS %d, THEIRS %d", tg.mine, tg.theirs); break;
    default:         s[0] = 0; break;
  }
  label(c, s, kW / 2, y + 62);
  const int coins = games::coinsFor(m.id, m.score);
  if (coins) {
    pixel_art::drawItem(c, Item::Coin, kW / 2 - 40, y + 92, 2);
    plural(s, sizeof s, coins, "COIN", "COINS");
    char plus[44];
    snprintf(plus, sizeof plus, "+%s", s);
    label(c, plus, kW / 2 - 20, y + 92, middle_left);
  } else {
    label(c, "NO COINS THIS TIME", kW / 2, y + 92, middle_center, false);
  }
  const bool canAgain = v.needs.energy >= 10;
  button(c, 28, y + 122, 84, 34, canAgain ? "AGAIN" : "TOO TIRED", false, canAgain);
  button(c, kW - 112, y + 122, 84, 34, "DONE");
}

}  // namespace

void miniLeave() {
  tug::end();
  tg.radio = false;
}

// ── Picker ────────────────────────────────────────────────────────────────
void drawGameMenu(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  header(c, "GAMES");
  coinBadge(c, v.coins, kW - 6, 6);
  for (int i = 0; i < kTiles; ++i) {
    int x, y;
    tileRect(i, x, y);
    c.fillRect(x + 2, y + 2, 108, kTileH, kInk);
    c.fillRect(x, y, 108, kTileH, i >= games::kCount ? lgfx::color565(255, 236, 170) : kWhite);
    c.drawRect(x, y, 108, kTileH, kInk);
    pixel_art::drawItem(c, tileItem(i), x + 22, y + kTileH / 2, 2);
    label(c, i < games::kCount ? games::info((Id)i).name : i == games::kCount ? "SHOP" : "MY STUFF",
          x + 42, y + kTileH / 2, middle_left);
  }
}

Command touchGameMenu(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return out; }
  for (int i = 0; i < kTiles; ++i) {
    int tx, ty;
    tileRect(i, tx, ty);
    if (!inside(x, y, tx, ty, 108, kTileH)) continue;
    if (i == games::kCount) { shopReset(); goTo(Screen::Shop, v.now); return out; }
    if (i == games::kCount + 1) { stuffReset(shop::Kind::Hat, -1, false); goTo(Screen::Stuff, v.now); return out; }
    if (v.needs.energy < 10) { say("TOO TIRED. LET ME REST", v.now); goTo(Screen::Home, v.now); return out; }
    out.cmd = Cmd::GameStart;
    out.arg = i;
    if ((Id)i == Id::Catch) { gameReset(v.now); goTo(Screen::Game, v.now); }
    else { miniStart((Id)i, v.now); goTo(Screen::MiniGame, v.now); }
    return out;
  }
  return out;
}

// ── A running mini-game ──────────────────────────────────────────────────
void drawMiniGame(M5Canvas& c, const View& v) {
  switch (m.id) {
    case Id::CopyMe:    drawCopy(c, v); break;
    case Id::Shells:    drawShells(c, v); break;
    case Id::TicTacToe: drawTtt(c, v); break;
    case Id::BugPop:    drawBugs(c, v); break;
    case Id::Hop:       drawHop(c, v); break;
    case Id::Dig:       drawDig(c, v); break;
    case Id::Maze:      drawMaze(c, v); break;
    case Id::Tug:       drawTug(c, v); break;
    default: break;
  }
  if (m.id != Id::BugPop && m.id != Id::Hop && m.id != Id::Dig) drawParticles(c, v.now);
  intro(c, v.now);
  resultCard(c, v);
  if (m.over && m.id == Id::Tug && tg.radio) miniLeave();
}

Command touchMiniGame(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed) {
  (void)c;
  Command out;
  const uint32_t now = v.now;
  if (m.id == Id::Maze) {
    mz.held = pressed && y > 30;
    mz.hx = x; mz.hy = y;
  }
  if (!wasPressed) return out;
  if (!m.over && headerBackHit(x, y)) {
    miniLeave();
    m.over = m.reported = true;
    goTo(Screen::GameMenu, now);
    out.cmd = Cmd::GameEnd;
    out.arg = -1;
    out.arg2 = (int)m.id;
    return out;
  }
  if (m.over) {
    if (now - m.overAt < 500 || m.reported) return out;
    const int y0 = 70 + 122;
    const bool again = inside(x, y, 28, y0, 84, 34) && v.needs.energy >= 10;
    const bool done = inside(x, y, kW - 112, y0, 84, 34) || headerBackHit(x, y);
    if (!again && !done) return out;
    m.reported = true;
    out.cmd = Cmd::GameEnd;
    out.arg = m.score;
    out.arg2 = (int)m.id;
    if (again) miniStart(m.id, now);
    else goTo(Screen::GameMenu, now);
    return out;
  }
  switch (m.id) {
    case Id::CopyMe:    touchCopy(v, x, y); break;
    case Id::Shells:    touchShells(v, x, y); break;
    case Id::TicTacToe: touchTtt(v, x, y); break;
    case Id::BugPop:    touchBugs(v, x, y); break;
    case Id::Hop:       touchHop(v, y); break;
    case Id::Dig:       touchDig(v, y); break;
    case Id::Tug:       touchTug(v, x, y); break;
    default: break;
  }
  return out;
}

}  // namespace pixel_app
