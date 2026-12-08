#include "pixel_internal.h"
#include "../pets.h"
#include "../step_goal.h"
#include "../games_logic.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;
using packs::PetState;

namespace {

constexpr int kW = 240, kH = 320;
constexpr int kNavH = 44;
constexpr int kStripY = kH - kNavH - kStripH;   // 263
constexpr int kFeet = 252;                      // pet's feet on the floor
constexpr int kPetScale = 2;
constexpr int kInfoH = 166;      // Info panel: name, growth, needs, food, steps, my pets

// ── Router + pixel-wipe transition ────────────────────────────────────────
Screen   g_screen = Screen::Home;
Screen   g_wipeTo = Screen::Home;
uint32_t g_wipeStart = 0;
bool     g_wiping = false;
constexpr uint32_t kWipeMs = 420;

// ── Home state ────────────────────────────────────────────────────────────
enum class Open : uint8_t { None, Menu, Care, Info };
Open     g_open = Open::None;
uint32_t g_openMs = 0;
Open     g_closing = Open::None;
uint32_t g_closeMs = 0;
int      g_closingPressed = -1;
Nav      g_navDown = Nav::None;
uint32_t g_navDownMs = 0;

char     g_say[40] = "";
uint32_t g_sayUntil = 0;

char     g_factTitle[40] = "";
char     g_factText[200] = "";
uint32_t g_factStart = 0, g_factUntil = 0;
constexpr uint32_t kFactMs = 15000;

int      g_lastHapp = -1;
int      g_burst = 0;
uint32_t g_burstUntil = 0;
uint32_t g_happyUntil = 0;

Anim     g_anim = Anim::None;
uint32_t g_animStart = 0;
int      g_animItem = 0;

float    g_petX = kW / 2, g_targetX = kW / 2;
uint32_t g_nextWanderMs = 4000, g_lastFrameMs = 0;
bool     g_facingLeft = false;

int16_t  g_cleanPiles[8];
uint8_t  g_cleanPileCount = 0;
int16_t  g_lastPiles[8];
uint8_t  g_lastPileCount = 0;

uint32_t g_nextZzzMs = 0, g_nextBubbleMs = 0;
const shop::Loadout* g_outfit = nullptr;   // while drawing the home pet: what it wears
int      g_scaleQ = kPetScale * 4;   // the pet's size for its stage

// ── Particles ─────────────────────────────────────────────────────────────
struct Particle {
  uint32_t born = 0, life = 0;
  float x, y, vx, vy, g;
  Item it;
  uint8_t scale;
};
Particle g_parts[40];

// Feed and Play run at this fraction of real time; at full speed they read as a blur.
constexpr uint32_t kSlowNum = 10, kSlowDen = 17;
uint32_t animTime(Anim a, uint32_t ms) {
  return (a == Anim::Feed || a == Anim::Play) ? ms * kSlowNum / kSlowDen : ms;
}

uint32_t animLength(Anim a) {
  switch (a) {
    case Anim::Feed:   return 2700 * kSlowDen / kSlowNum;
    case Anim::Play:   return 3400 * kSlowDen / kSlowNum;
    case Anim::Clean:  return 3000;
    case Anim::Tickle: return 1500;
    case Anim::Greet:  return 900;
    case Anim::Gather: return 4400;
    case Anim::Wake:   return 1400;
    case Anim::Refuse: return 700;
    case Anim::Hatch:  return 1800;
    case Anim::GrowUp: return 2200;
    case Anim::Warm:   return 600;
    default:           return 0;
  }
}

// Particle scatter. Hashing the frame clock repeats with the frame period,
// which lined particles up, so they get a real generator.
uint32_t g_rng = 0x2545F491u;
int rnd(int lo, int hi) {
  g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
  return lo + (int)(g_rng % (uint32_t)(hi - lo + 1));
}

float easeOut(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return 1 - (1 - t) * (1 - t); }
float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }

int heartsFilled(const Needs& n) {
  const int avg = (n.happiness + n.energy + n.fullness) / 3;
  return (avg * 16 + 50) / 100;
}

const char* stripText(const View& v) {
  if (v.bedtime)                              return "BEDTIME. SEE YOU TOMORROW!";
  if (g_anim == Anim::Gather && v.now - g_animStart < 3800) return "LOOKING FOR FOOD...";
  if ((int32_t)(g_sayUntil - v.now) > 0 && g_say[0]) return g_say;
  if (v.sleeping)                             return "SHH... ZZZ";
  if (v.sick)                                 return "I DON'T FEEL GOOD";
  if (v.needs.fullness < 30)                  return "I'M HUNGRY";
  if (v.pileCount > 0)                        return "IT'S STINKY IN HERE";
  if (v.needs.energy < energy::kTiredBelow)   return "I'M SLEEPY";
  if (v.needs.happiness < 30)                 return "PLAY WITH ME!";
  if (v.needs.happiness > 80)                 return "I LOVE YOU!";
  return v.petName && v.petName[0] ? "HI THERE!" : "HI THERE!";
}

PetState idleState(const View& v) {
  if (v.sleeping || v.bedtime)       return PetState::Sleeping;
  if (v.sick)                        return PetState::Sick;
  if ((int32_t)(g_happyUntil - v.now) > 0) return PetState::Happy;
  if (v.needs.fullness < 25)         return PetState::Hungry;
  if (v.needs.happiness < 25 || v.needs.energy < 15) return PetState::Sad;
  return PetState::Idle;
}

// ── Tiles ─────────────────────────────────────────────────────────────────
constexpr int kCareCount = 6;
constexpr int kMenuCount = 6;

void careTiles(const View& v, Tile* t) {
  const bool food = v.apples + v.berries + v.fish > 0;
  t[0] = {Icon::Feed,  "FEED",  food && !v.sleeping};
  t[1] = {Icon::Play,  "PLAY",  !v.sleeping && energy::canDo(energy::kPlay, v.needs.energy)};
  t[2] = {Icon::Clean, "CLEAN", v.pileCount > 0};
  t[3] = v.sleeping ? Tile{Icon::Sleep, "WAKE", true} : Tile{Icon::Sleep, "SLEEP", true};
  t[4] = {Icon::Basket, "GATHER", !v.sleeping && energy::canDo(energy::kGather, v.needs.energy)};
  t[5] = {Icon::Heart, "TICKLE", !v.sleeping};
}
Cmd careCmd(const View& v, int i) {
  static const Cmd k[kCareCount] = {Cmd::Feed, Cmd::Play, Cmd::Clean, Cmd::Sleep, Cmd::Gather, Cmd::Tickle};
  if (i == 3 && v.sleeping) return Cmd::Wake;
  return k[i];
}
void menuTiles(const View& v, Tile* t) {
  t[0] = {Icon::Games,    "GAMES",   !v.sleeping && energy::canDo(energy::kGame, v.needs.energy)};
  t[1] = {Icon::Friends,  "FRIENDS", !v.sleeping};
  t[2] = {Icon::Camera,   "CAMERA",  !v.sleeping};
  t[3] = {Icon::Timer,    "TIMER",   true};
  t[4] = {Icon::Travel,   "TRAVEL",  !v.sleeping};
  t[5] = {Icon::Settings, "SETUP",   true};
}

float openProgress(uint32_t now) { return easeOut((now - g_openMs) / 180.0f); }

// ── Drawing pieces ────────────────────────────────────────────────────────
void drawPiles(M5Canvas& c, const int16_t* xs, uint8_t n, uint32_t now, bool stink) {
  for (int i = 0; i < n && xs; ++i) {
    const int px = 16 + (xs[i] * (kW - 32)) / 320;
    const int py = kFeet - 4 + (i % 2) * 5;
    pixel_art::drawItem(c, Item::Poop, px, py, 1);
    if (stink) pixel_art::drawItem(c, Item::Stink, px, py - 14 - (int)((now / 300 + i) % 3), 1);
  }
}

void thoughtBubble(M5Canvas& c, int x, int y, Item it) {
  c.fillRoundRect(x - 15, y - 15, 30, 26, 6, kWhite);
  c.drawRoundRect(x - 15, y - 15, 30, 26, 6, kInk);
  c.fillCircle(x - 12, y + 15, 3, kWhite);
  c.drawCircle(x - 12, y + 15, 3, kInk);
  c.fillCircle(x - 17, y + 21, 2, kWhite);
  c.drawCircle(x - 17, y + 21, 2, kInk);
  pixel_art::drawItem(c, it, x, y - 2, 2);
}

void drawLightsOffMoon(M5Canvas& c, uint32_t now) {
  // A few twinkles over the tinted scene.
  static const uint8_t stars[][2] = {{20,50},{60,34},{104,62},{150,40},{196,70},{222,30},{40,96},{178,104}};
  for (auto& s : stars)
    if (((now / 500) + s[0]) % 5) c.fillRect(s[0], s[1], 2, 2, kCream);
}

void drawWipe(M5Canvas& c, float cover);

// ── Home ──────────────────────────────────────────────────────────────────
void updateWander(const View& v, uint32_t now) {
  float dt = g_lastFrameMs ? (now - g_lastFrameMs) / 1000.0f : 0;
  if (dt > 0.2f) dt = 0.2f;
  g_lastFrameMs = now;
  const bool frozen = v.sleeping || v.bedtime || g_anim != Anim::None || g_open != Open::None;
  if (!frozen && (int32_t)(now - g_nextWanderMs) >= 0) {
    g_targetX = 64 + (float)((now * 2654435761u >> 7) % 113);
    g_nextWanderMs = now + 3500 + (now * 40503u >> 5) % 5000;
  }
  if (frozen && g_anim == Anim::None) g_targetX = g_petX;
  const float d = g_targetX - g_petX;
  if (fabsf(d) > 1.0f) {
    const float step = 34.0f * dt;
    g_petX += d > 0 ? fminf(step, d) : fmaxf(-step, d);
    g_facingLeft = d < 0;
  }
}

void drawHomePet(M5Canvas& c, const View& v, uint32_t now) {
  const uint32_t t = animTime(g_anim, now - g_animStart);
  int x = (int)g_petX, feet = kFeet;
  PetState st = idleState(v);
  bool flip = false;
  bool walking = fabsf(g_targetX - g_petX) > 1.0f && g_anim == Anim::None;

  switch (g_anim) {
    case Anim::Feed: {
      const float in = easeOut(t / 350.0f), out = clamp01(((int)t - 2400) / 300.0f);
      // The pets face the viewer, so the bowl stops centred in front of the
      // pet's feet (drawn after the pet), where its mouth comes down to eat.
      const int bx = (int)(kW + 24 - (kW + 24 - x) * in + out * 120);
      st = (t > 350 && t < 2300) ? PetState::Eating : PetState::Happy;
      if (st == PetState::Eating && !packs::hasState(PetState::Eating)) feet += (t / 180) % 2 ? 2 : 0;
      drawPetAtQ(c, x, feet, st, now, g_scaleQ, flip);
      const bool full = t < 2100;
      pixel_art::drawItem(c, full ? Item::BowlFull : Item::BowlEmpty, bx, kFeet - 6, 2);
      if (t < 1500) pixel_art::drawItem(c, (Item)g_animItem, bx, kFeet - 20 + (t < 350 ? 0 : (int)((t / 180) % 2)), 1);
      return;
    }
    case Anim::Play: {
      const float ph = t / 560.0f;
      const int ballX = kW / 2 + (int)(78 * sinf(ph * 3.14159f));
      const int bounce = (int)(fabsf(sinf(t / 280.0f * 3.14159f)) * 70);
      const float follow = clamp01(t / 400.0f);
      x = (int)(g_petX + (ballX - g_petX) * 0.55f * follow);
      const int jump = (int)(fabsf(sinf(t / 280.0f * 3.14159f + 1.2f)) * 16);
      st = t < 3000 ? PetState::Playing : PetState::Happy;
      flip = cosf(ph * 3.14159f) < 0;
      drawPetAtQ(c, x, feet - (t < 3000 ? jump : 0), st, now, g_scaleQ, flip);
      if (t < 3000) {
        // Shop toys come as kShopToy + item index; the rest are icons.
        if (g_animItem >= kShopToy) drawShopArt(c, g_animItem - kShopToy, ballX, kFeet - 10 - bounce, 1);
        else pixel_art::drawItem(c, (Item)g_animItem, ballX, kFeet - 10 - bounce, 2);
      }
      return;
    }
    case Anim::Clean: {
      st = t < 2500 ? PetState::Bath : PetState::Happy;
      drawPetAtQ(c, x, feet, st, now, g_scaleQ);
      if (t < 2500) {
        const float a = t / 160.0f;
        pixel_art::drawItem(c, Item::Sponge, x + (int)(cosf(a) * 34), kFeet - 64 + (int)(sinf(a * 1.3f) * 34), 2);
      }
      return;
    }
    case Anim::Tickle: {
      st = PetState::Laughing;
      const int wob = (int)(sinf(t / 60.0f) * 3);
      drawPetAtQ(c, x + wob, feet - (int)(fabsf(sinf(t / 120.0f)) * 6), st, now, g_scaleQ);
      return;
    }
    case Anim::Greet: {
      const int hop = (int)(sinf(clamp01(t / 500.0f) * 3.14159f) * 18);
      drawPetAtQ(c, x, feet - hop, PetState::Happy, now, g_scaleQ);
      return;
    }
    case Anim::Wake: {
      const int hop = t > 500 ? (int)(sinf(clamp01((t - 500) / 500.0f) * 3.14159f) * 14) : 0;
      drawPetAtQ(c, x, feet - hop, t < 500 ? PetState::Sleeping : PetState::Happy, now, g_scaleQ);
      return;
    }
    case Anim::Refuse: {
      const int shake = (int)(sinf(t / 45.0f) * 4);
      drawPetAtQ(c, x + shake, feet, PetState::Sad, now, g_scaleQ);
      return;
    }
    case Anim::Hatch: {
      // The shell shakes, bursts, and the baby pops up.
      if (t < 700) {
        const pets::Pet* p = pets::active();
        const int dx = ((t / 50) % 2) ? 3 : -3;
        packs::drawEgg(c, p ? p->species : "", x + dx, kFeet - 64 + 2, 8);
      } else {
        const float k = clamp01((t - 700) / 400.0f);
        drawPetAtQ(c, x, feet - (int)(sinf(k * 3.14159f) * 20), PetState::Happy, now, g_scaleQ);
      }
      return;
    }
    case Anim::GrowUp: {
      // Flickers between the old and new size, then a happy hop.
      const int oldQ = g_scaleQ <= 6 ? g_scaleQ - 1 : 6;
      const int q = t < 1200 ? (((t / 150) % 2) ? g_scaleQ : oldQ) : g_scaleQ;
      const int hop = t > 1200 ? (int)(sinf(clamp01((t - 1200) / 500.0f) * 3.14159f) * 16) : 0;
      drawPetAtQ(c, x, feet - hop, PetState::Happy, now, q);
      return;
    }
    case Anim::Warm: {
      drawPetAtQ(c, x, feet, PetState::Happy, now, g_scaleQ);
      return;
    }
    case Anim::Gather: {
      if (t < 1500) {
        x = (int)(g_petX + (kW + 70 - g_petX) * (t / 1500.0f));
        drawPetAtQ(c, x, feet, PetState::Walk, now, g_scaleQ, false);
      } else if (t < 2300) {
        // Off-screen: rustling bushes on the right edge.
        if ((t / 150) % 2) pixel_art::drawItem(c, Item::Leaf, kW - 10, kFeet - 30 - (int)((t / 75) % 6), 1);
      } else if (t < 3800) {
        const float p = (t - 2300) / 1500.0f;
        x = (int)(kW + 70 - (kW + 70 - kW / 2) * p);
        drawPetAtQ(c, x, feet, PetState::Walk, now, g_scaleQ, true);
        pixel_art::drawItem(c, (Item)g_animItem, x, kFeet - 140 - (int)((t / 150) % 2) * 2, 2);
      } else {
        x = kW / 2;
        drawPetAtQ(c, x, feet, PetState::Happy, now, g_scaleQ);
        const int lift = (int)(easeOut((t - 3800) / 300.0f) * 20);
        pixel_art::drawItem(c, (Item)g_animItem, x, kFeet - 140 - lift, 2);
      }
      return;
    }
    default: break;
  }

  if (walking) {
    st = packs::hasState(PetState::Walk) ? PetState::Walk : st;
    flip = g_facingLeft;
    if (st != PetState::Walk) feet -= (now / 150) % 2;
  }
  drawPetAtQ(c, x, feet, st, now, g_scaleQ, flip);

  // Hungry: a thought bubble every few seconds.
  if (!v.sleeping && v.needs.fullness < 30 && (now % 6000) < 2200) {
    thoughtBubble(c, x + 52, kFeet - 140, Item::Apple);
  }
}

// Side effects tied to animation time (particles), run once per frame.
void animEffects(const View& v, uint32_t now) {
  static uint32_t lastT = 0;
  const uint32_t t = animTime(g_anim, now - g_animStart);
  auto crossed = [&](uint32_t mark) { return lastT < mark && t >= mark; };
  const int x = (int)g_petX;
  switch (g_anim) {
    case Anim::Feed:
      if (crossed(2300)) burst(Item::Heart, x, kFeet - 110, 5, now);
      break;
    case Anim::Play:
      if (crossed(3000)) { burst(Item::Heart, x, kFeet - 110, 6, now); burst(Item::Star, x, kFeet - 80, 3, now); }
      break;
    case Anim::Clean:
      if (t < 2500 && (t / 110) != (lastT / 110))
        spawn(Item::Soap, x + rnd(-44, 44), kFeet - 30 - rnd(0, 80), (float)rnd(-16, 16), (float)rnd(-50, -20),
              now, 900 + rnd(0, 500), 1, (float)rnd(-10, 10));
      if (crossed(2500)) burst(Item::Sparkle, x, kFeet - 64, 6, now);
      break;
    case Anim::Tickle:
      if ((t / 200) != (lastT / 200)) spawn(Item::Heart, x + rnd(-30, 30), kFeet - 120 - rnd(0, 10), (float)rnd(-8, 8), -50, now, 800);
      break;
    case Anim::Greet:
      if (crossed(250)) spawn(Item::Heart, x, kFeet - 130, 0, -40, now, 900);
      break;
    case Anim::Wake:
      if (crossed(500)) burst(Item::Sparkle, x, kFeet - 90, 5, now);
      break;
    case Anim::Gather:
      if (crossed(3800)) burst(Item::Sparkle, kW / 2, kFeet - 150, 6, now);
      break;
    case Anim::Hatch:
      if (crossed(700)) { burst(Item::Sparkle, x, kFeet - 60, 8, now, 2); burst(Item::Star, x, kFeet - 90, 4, now); }
      if (crossed(1100)) burst(Item::Heart, x, kFeet - 100, 5, now);
      break;
    case Anim::GrowUp:
      if ((t / 300) != (lastT / 300) && t < 1200)
        spawn(Item::Sparkle, x + rnd(-40, 40), kFeet - 20 - rnd(0, 110), (float)rnd(-6, 6), -20, now, 700, 1);
      if (crossed(1200)) { burst(Item::Star, x, kFeet - 110, 6, now); burst(Item::Heart, x, kFeet - 90, 4, now); }
      break;
    default: break;
  }
  lastT = t;
  if (g_anim != Anim::None && now - g_animStart >= animLength(g_anim)) {
    if (g_anim == Anim::Gather) { g_petX = g_targetX = kW / 2; }
    if (g_anim == Anim::Play)   { g_targetX = g_petX; }
    g_anim = Anim::None;
    lastT = 0;
  }
}

void drawFactCard(M5Canvas& c, uint32_t now);

// ── Step goal ring (top right) ────────────────────────────────────────────
// Fills clockwise from the top with today's steps toward the parent's goal,
// and turns gold once the goal is met. Hidden when the goal is off.
constexpr int kRingR = 13, kRingIn = 8;             // outer / inner radius
constexpr int kRingCx = kW - 17, kRingCy = kStatusH + 18;
constexpr uint16_t kGold = lgfx::color565(255, 190, 60);
float    g_ringShown = -1;      // the fill drawn, eases toward the real value
uint32_t g_goalFlashUntil = 0;

bool ringShown(const View& v) { return v.stepGoal > 0; }

void drawStepRing(M5Canvas& c, const View& v, uint32_t now) {
  if (!ringShown(v)) return;
  const float target = step_goal::permille(v.stepsToday, v.stepGoal) / 1000.0f;
  if (g_ringShown < 0 || g_ringShown > target) g_ringShown = target;
  else g_ringShown += (target - g_ringShown) * 0.12f + 0.002f;
  if (g_ringShown > target) g_ringShown = target;
  const bool done = step_goal::reached(v.stepsToday, v.stepGoal);
  const bool flash = (int32_t)(g_goalFlashUntil - now) > 0 && (now / 150) % 2;
  const uint16_t fill = flash ? kWhite : done ? kGold : kBattery;
  constexpr float kTwoPi = 6.2831853f;
  const float outer = (kRingR + 0.5f) * (kRingR + 0.5f), edge = (kRingR + 1.5f) * (kRingR + 1.5f);
  const float inner = (kRingIn + 0.5f) * (kRingIn + 0.5f), hole = (kRingIn - 0.5f) * (kRingIn - 0.5f);
  for (int dy = -kRingR - 1; dy <= kRingR + 1; ++dy)
    for (int dx = -kRingR - 1; dx <= kRingR + 1; ++dx) {
      const float d2 = (float)(dx * dx + dy * dy);
      if (d2 > edge) continue;
      uint16_t col;
      if (d2 > outer || (d2 < inner && d2 >= hole)) {
        col = kInk;
      } else if (d2 < hole) {
        col = kBar;
      } else {
        float a = atan2f((float)dx, (float)-dy);   // 0 at the top, clockwise
        if (a < 0) a += kTwoPi;
        col = a / kTwoPi < g_ringShown ? fill : kTrack;
      }
      c.drawPixel(kRingCx + dx, kRingCy + dy, col);
    }
  icon(c, done ? Icon::Trophy : Icon::Steps, kRingCx - 4, kRingCy - 4, done ? kHeart : kInk);
  if (v.stepStreak >= 2) {
    char s[12];
    snprintf(s, sizeof s, "%u DAYS", (unsigned)v.stepStreak);
    setFont(c);
    shadowText(c, s, kRingCx + kRingR + 1, kRingCy + kRingR + 4, kWhite, kInk, top_right);
  }
}

// "New note" envelope under the heart meter while a parent's note is unread.
constexpr int kNoteX = 6, kNoteY = kStatusH + kMeterH + 8, kNoteW = 96, kNoteH = 18;
bool noteShown(const View& v) { return v.noteUnread && v.note && v.note[0]; }
void drawNoteBadge(M5Canvas& c, const View& v, uint32_t now) {
  if (!noteShown(v) || factShowing(now)) return;
  const int bob = (now / 400) % 2;
  c.fillRect(kNoteX + 2, kNoteY + 2 + bob, kNoteW, kNoteH, kInk);
  c.fillRect(kNoteX, kNoteY + bob, kNoteW, kNoteH, kWhite);
  c.drawRect(kNoteX, kNoteY + bob, kNoteW, kNoteH, kInk);
  // Envelope: a box with a V flap.
  const int ex = kNoteX + 4, ey = kNoteY + 4 + bob;
  c.drawRect(ex, ey, 14, 10, kHeart);
  for (int i = 0; i < 7; ++i) { c.drawPixel(ex + i, ey + i / 2 + 1, kHeart); c.drawPixel(ex + 13 - i, ey + i / 2 + 1, kHeart); }
  setFont(c, true);
  c.setTextDatum(middle_left);
  c.setTextColor(kInk);
  c.drawString("NEW NOTE!", ex + 18, kNoteY + kNoteH / 2 + bob + 1);
}

bool ringHit(const View& v, int x, int y) {
  const int dx = x - kRingCx, dy = y - kRingCy;
  return ringShown(v) && dx * dx + dy * dy <= (kRingR + 6) * (kRingR + 6);
}

void sayStepProgress(const View& v, uint32_t now) {
  char msg[40];
  if (step_goal::reached(v.stepsToday, v.stepGoal))
    snprintf(msg, sizeof msg, "GOAL MET! %lu STEPS", (unsigned long)v.stepsToday);
  else
    snprintf(msg, sizeof msg, "%lu OF %lu STEPS", (unsigned long)v.stepsToday, (unsigned long)v.stepGoal);
  say(msg, now, 3000);
}

void drawHome(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  if (drawNursery(c, v)) { drawNameCard(c, v); return; }
  g_scaleQ = v.petScaleQ > 0 ? v.petScaleQ : kPetScale * 4;
  updateWander(v, now);

  if (g_lastHapp >= 0 && v.needs.happiness > g_lastHapp) {
    g_burst = ((int32_t)(g_burstUntil - now) > 0 ? g_burst : 0) + (v.needs.happiness - g_lastHapp);
    g_burstUntil = now + 1800;
    g_happyUntil = now + 1500;
  }
  g_lastHapp = v.needs.happiness;

  // Care actions happen in their own room; sleeping happens in the bedroom.
  const char* scene = sceneFor(v);
  pixel_art::Tint tint = tintFor(v);
  switch (g_anim) {
    case Anim::Feed:  scene = "room_kitchen"; tint = pixel_art::Tint::Day; break;
    case Anim::Clean: scene = "room_bathroom"; tint = pixel_art::Tint::Day; break;
    case Anim::Play:  scene = "playground"; tint = pixel_art::Tint::Day; break;
    case Anim::Wake:  scene = "room_bedroom"; tint = pixel_art::Tint::Day; break;
    default: if (v.sleeping || v.bedtime) scene = "room_bedroom"; break;
  }
  static char lastScene[25] = "";
  static uint32_t roomWipe = 0;
  if (strcmp(lastScene, scene) != 0) {
    if (lastScene[0]) roomWipe = now;
    strncpy(lastScene, scene, sizeof lastScene - 1);
  }
  pixel_art::drawScene(c, scene, tint);
  if (tint == pixel_art::Tint::Night) drawLightsOffMoon(c, now);

  // The kid's furniture stands in the pet's own room, not in the care rooms.
  if (scene == sceneFor(v)) drawRoomFurniture(c, v.look, kFeet);
  if (scene == sceneFor(v)) drawPiles(c, v.pileX, v.pileCount, now, true);
  g_lastPileCount = v.pileCount < 8 ? v.pileCount : 8;
  if (v.pileX) memcpy(g_lastPiles, v.pileX, g_lastPileCount * sizeof(int16_t));

  if (scene == sceneFor(v)) drawRoomToys(c, v.look, kFeet, (int)g_petX);
  animEffects(v, now);
  g_outfit = &v.look;
  drawHomePet(c, v, now);
  g_outfit = nullptr;
  drawGiftArrival(c, v, (int)g_petX, kFeet);
  {
    static uint32_t lastGift = 0;
    static bool celebrated = false;
    if (v.giftKind && v.giftStartMs != lastGift) {
      lastGift = v.giftStartMs;
      g_happyUntil = now + 1200;
    }
    if (v.giftCelebrate && !celebrated) {
      celebrated = true;
      burst(Item::Heart, (int)g_petX, kFeet - 100, 8, now);
      burst(Item::Star, (int)g_petX, kFeet - 130, 4, now);
      say("THANK YOU, FRIEND!", now);
      animate(Anim::Greet, now);
    }
    if (!v.giftCelebrate) celebrated = false;
  }

  if ((v.sleeping || v.bedtime) && g_anim == Anim::None && (int32_t)(now - g_nextZzzMs) >= 0) {
    spawn(Item::Zzz, (int)g_petX + 30, kFeet - 110, 14, -22, now, 1800, 1);
    g_nextZzzMs = now + 900;
  }
  drawParticles(c, now);

  statusBar(c, v.timeText, v.battery, v.charging);
  heartMeter(c, 6, kStatusH + 3, heartsFilled(v.needs));
  drawStepRing(c, v, now);
  drawNoteBadge(c, v, now);
  timerBadge(c, v, ringShown(v) ? kRingCx - kRingR - 5 : kW - 4, kStatusH + 2);
  if ((int32_t)(g_burstUntil - now) > 0) {
    char b[8];
    snprintf(b, sizeof b, "+%d", g_burst);
    const int rise = (int)((1800 - (g_burstUntil - now)) / 300);
    bubble(c, 8, kStatusH + kMeterH + 12 - (rise > 3 ? 3 : rise), b, true);
  }

  if (roomWipe && now - roomWipe < 300) {
    c.setClipRect(0, kStatusH, kW, kStripY - kStatusH);
    drawWipe(c, 1.0f - (now - roomWipe) / 300.0f);
    c.clearClipRect();
  }
  messageStrip(c, kStripY, stripText(v));
  drawFactCard(c, now);

  Tile t[6];
  const Open shown = g_open != Open::None ? g_open : g_closing;
  float prog = g_open != Open::None ? openProgress(now) : 1.0f - easeOut((now - g_closeMs) / 160.0f);
  if (g_open == Open::None && g_closing != Open::None && now - g_closeMs >= 160) g_closing = Open::None;
  const int pressed = g_open == Open::None ? g_closingPressed : -1;
  if (shown == Open::Care) {
    careTiles(v, t);
    panel(c, "CARE", t, kCareCount, prog, pressed);
  } else if (shown == Open::Menu) {
    menuTiles(v, t);
    panel(c, "MENU", t, kMenuCount, prog, pressed);
  } else if (shown == Open::Info) {
    const int h = kInfoH;
    int y = kH - kNavH - (int)(h * prog);
    c.setClipRect(0, 0, kW, kH - kNavH);
    c.fillRect(0, y, kW, h, kBar);
    c.drawFastHLine(0, y, kW, kInk);
    setFont(c, true);
    c.setTextDatum(top_left);
    c.setTextColor(kInk);
    char title[40];
    snprintf(title, sizeof title, "%s", v.petName && v.petName[0] ? v.petName : "MY PET");
    for (char* p = title; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32;
    c.drawString(title, 6, y + 5);
    icon(c, Icon::Back, kW - 16, y + 4, kInk);
    setFont(c);
    c.setTextDatum(top_right);
    c.drawString(stageLabel(v.petStage), kW - 24, y + 6);
    c.setTextDatum(top_left);
    char gl[48];
    growthLine(v, gl, sizeof gl);
    sprout(c, 6, y + 19, v.growSpeed);
    c.drawString(gl, 20, y + 20);
    y += 16;
    struct { const char* l; int v; uint16_t col; } bars[3] = {
      {"HAPPY", v.needs.happiness, kHeart}, {"ENERGY", v.needs.energy, kBattery},
      {"FULL", v.needs.fullness, lgfx::color565(255, 190, 60)}};
    setFont(c);
    for (int i = 0; i < 3; ++i) {
      const int by = y + 22 + i * 14;
      c.drawString(bars[i].l, 8, by + 1);
      const int bx = 70, bw = kW - bx - 12;
      c.fillRect(bx, by, bw, 9, kTrack);
      // Bars fill up as the sheet slides in.
      c.fillRect(bx + 1, by + 1, (int)((bw - 2) * bars[i].v / 100 * prog), 7, bars[i].col);
    }
    const int iy = y + 70;
    pixel_art::drawItem(c, Item::Apple, 14, iy + 8, 1);
    pixel_art::drawItem(c, Item::Berries, 58, iy + 8, 1);
    pixel_art::drawItem(c, Item::Fish, 102, iy + 8, 1);
    char n[8];
    snprintf(n, sizeof n, "X%u", (unsigned)v.apples);  c.drawString(n, 24, iy + 5);
    snprintf(n, sizeof n, "X%u", (unsigned)v.berries); c.drawString(n, 68, iy + 5);
    snprintf(n, sizeof n, "X%u", (unsigned)v.fish);    c.drawString(n, 112, iy + 5);
    coinBadge(c, v.coins, kW - 8, iy + 2);
    setFont(c);
    // Daily walks: progress toward the next treat.
    const int sy = y + 94;
    char st[24];
    if (v.stepGoal) snprintf(st, sizeof st, "STEPS %lu/%lu", (unsigned long)v.stepsToday, (unsigned long)v.stepGoal);
    else snprintf(st, sizeof st, "STEPS %lu", (unsigned long)v.stepsToday);
    c.drawString(st, 8, sy + 1);
    if (v.stepsPerTreat) {
      const int bx = 8, bw = 118;
      c.fillRect(bx, sy + 12, bw, 6, kTrack);
      c.fillRect(bx + 1, sy + 13, (int)((bw - 2) * (v.stepsToday % v.stepsPerTreat) / v.stepsPerTreat * prog), 4, kBattery);
      pixel_art::drawItem(c, Item::Berries, bx + bw + 8, sy + 15, 1);
    }
    button(c, kW - 92, sy - 2, 84, 24, "FUN FACT");
    button(c, 8, sy + 24, 110, 22, "MY PETS");
    button(c, kW - 118, sy + 24, 110, 22, "ALBUM");
    if (pets::albumNewSpecies()[0]) pixel_art::drawItem(c, Item::Star, kW - 14, sy + 26, 1);
    c.clearClipRect();
  }

  Nav lit = (now - g_navDownMs < 150) ? g_navDown : Nav::None;
  if (lit == Nav::None) {
    lit = g_open == Open::Menu ? Nav::Menu : g_open == Open::Care ? Nav::Care
        : g_open == Open::Info ? Nav::Info : Nav::None;
  }
  navBar(c, lit);
  drawNameCard(c, v);
}

}  // namespace

// Word-wraps `text` to `maxW` pixels. Returns the line count; with draw set,
// draws each line centred on cx starting at y.
int wrapText(M5Canvas& c, const char* text, int maxW, int cx, int y, bool draw) {
  char line[64] = "";
  int lines = 0;
  const char* p = text;
  auto flush = [&]() {
    if (!line[0]) return;
    if (draw) c.drawString(line, cx, y + lines * 11);
    ++lines;
    line[0] = 0;
  };
  while (*p) {
    while (*p == ' ') ++p;
    const char* e = p;
    while (*e && *e != ' ') ++e;
    char word[40];
    int wl = (int)(e - p) < 39 ? (int)(e - p) : 39;
    memcpy(word, p, wl); word[wl] = 0;
    for (char* q = word; *q; ++q) if (*q >= 'a' && *q <= 'z') *q -= 32;
    char trial[104];
    snprintf(trial, sizeof trial, "%s%s%s", line, line[0] ? " " : "", word);
    if (line[0] && c.textWidth(trial) > maxW) { flush(); snprintf(trial, sizeof trial, "%s", word); }
    snprintf(line, sizeof line, "%s", trial);
    p = e;
  }
  flush();
  return lines;
}

namespace {

void drawFactCard(M5Canvas& c, uint32_t now) {
  if ((int32_t)(g_factUntil - now) <= 0) return;
  const uint32_t age = now - g_factStart, left = g_factUntil - now;
  const float in = easeOut(age / 260.0f) * easeOut(left / 200.0f);
  setFont(c);
  const int x = 10, w = kW - 20;
  const int lines = wrapText(c, g_factText, w - 16, 0, 0, false);
  const int h = 26 + lines * 11 + 16;
  const int y = kStatusH + kMeterH + 8 - (int)((1 - in) * (h + 30));
  c.fillRect(x + 3, y + 3, w, h, kInk);
  c.fillRect(x, y, w, h, kCream);
  c.drawRect(x, y, w, h, kInk);
  c.drawRect(x + 1, y + 1, w - 2, h - 2, kInk);
  // Tail toward the pet.
  const int tx = (int)g_petX < x + 30 ? x + 30 : (int)g_petX > x + w - 30 ? x + w - 30 : (int)g_petX;
  for (int i = 0; i < 8; ++i) c.drawFastHLine(tx - 8 + i, y + h - 1 + i, 16 - 2 * i, kCream);
  c.drawLine(tx - 9, y + h - 1, tx, y + h + 8, kInk);
  c.drawLine(tx + 9, y + h - 1, tx, y + h + 8, kInk);
  // Title with a twinkling star.
  setFont(c, true);
  c.setTextDatum(top_center);
  c.setTextColor(kHeart);
  c.drawString(g_factTitle, kW / 2, y + 7);
  const int tw = textWidth(c, g_factTitle, true);
  const bool twinkle = (now / 300) % 2;
  pixel_art::drawItem(c, Item::Star, kW / 2 - tw / 2 - 10, y + 11, twinkle ? 1 : 1);
  pixel_art::drawItem(c, Item::Star, kW / 2 + tw / 2 + 10, y + 11, 1);
  setFont(c);
  c.setTextColor(kInk);
  wrapText(c, g_factText, w - 16, kW / 2, y + 24, true);
  c.setTextColor(lgfx::color565(0x80, 0x80, 0x98));
  c.drawString("TAP TO CLOSE", kW / 2, y + h - 13);
  c.setTextDatum(top_left);
}

void closePanel(uint32_t now, int pressed) {
  g_closing = g_open;
  g_closingPressed = pressed;
  g_open = Open::None;
  g_closeMs = now;
}

Command touchHome(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  Command out;
  if (v.bedtime) return out;
  if (touchNameCard(v, x, y, wasPressed, out)) return out;
  if (touchNursery(c, v, x, y, wasPressed, out)) return out;
  if (!wasPressed) return out;
  const uint32_t now = v.now;

  const Nav n = navHit(c, x, y);
  if (n != Nav::None) {
    g_navDown = n;
    g_navDownMs = now;
    const Open want = n == Nav::Menu ? Open::Menu : n == Nav::Care ? Open::Care : Open::Info;
    if (g_open == want) closePanel(now, -1);
    else { g_open = want; g_openMs = now; g_closing = Open::None; }
    return out;
  }

  if (g_open == Open::Care || g_open == Open::Menu) {
    const int count = g_open == Open::Care ? kCareCount : kMenuCount;
    const int hit = panelHit(c, count, x, y);
    if (hit == -2) { closePanel(now, -1); return out; }
    if (hit >= 0) {
      Tile t[6];
      if (g_open == Open::Care) careTiles(v, t); else menuTiles(v, t);
      const bool care = g_open == Open::Care;
      closePanel(now, hit);
      if (care) {
        out.cmd = careCmd(v, hit);
      } else if (!t[hit].enabled) {
        say(v.sleeping ? "SHH... SLEEPING" : "TOO TIRED. LET ME REST", now);
        animate(Anim::Refuse, now);
      } else {
        switch (hit) {
          case 0: goTo(Screen::GameMenu, now); break;
          case 1: out.cmd = Cmd::FriendsStart; goTo(Screen::Friends, now); break;
          case 2: out.cmd = Cmd::CameraOpen; goTo(Screen::Camera, now); break;
          case 3: goTo(Screen::Timer, now); break;
          case 4: goTo(Screen::Travel, now); break;
          case 5: goTo(Screen::Settings, now); break;
        }
      }
      return out;
    }
    if (y < kH - kNavH - 140) closePanel(now, -1);
    return out;
  }
  if (g_open == Open::Info) {
    const int sy = kH - kNavH - kInfoH + 16 + 94;
    if (inside(x, y, kW - 92, sy - 2, 84, 24)) out.cmd = Cmd::ShowFact;
    if (inside(x, y, 8, sy + 24, 110, 22)) { closePanel(now, -1); denReset(); goTo(Screen::Pets, now); return out; }
    if (inside(x, y, kW - 118, sy + 24, 110, 22)) { closePanel(now, -1); albumReset(); goTo(Screen::Album, now); return out; }
    closePanel(now, -1);
    return out;
  }
  if (factShowing(now)) { g_factUntil = now + 200; return out; }
  if (ringHit(v, x, y)) { sayStepProgress(v, now); return out; }
  if (noteShown(v) && inside(x, y, kNoteX, kNoteY, kNoteW, kNoteH + 2)) {
    showFact("A NOTE FROM HOME", v.note, now);
    out.cmd = Cmd::NoteRead;
    return out;
  }

  // Tap on the pet.
  if (g_anim == Anim::None && fabsf(x - g_petX) < 60 && y > kFeet - 128 && y < kFeet + 4) {
    out.cmd = v.sleeping ? Cmd::Wake : Cmd::Tickle;
  }
  return out;
}

uint32_t hash32(uint32_t v) { v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b; v ^= v >> 16; return v; }

void drawWipe(M5Canvas& c, float cover) {
  // Blocks fill in a scattered order, like a pixel dissolve.
  constexpr int B = 16, cols = kW / B, rows = kH / B;
  const uint32_t limit = (uint32_t)(cover * 1000);
  for (int by = 0; by < rows; ++by)
    for (int bx = 0; bx < cols; ++bx)
      if (hash32(by * cols + bx) % 1000 < limit) c.fillRect(bx * B, by * B, B, B, kInk);
}

}  // namespace

// ── Shared helpers ────────────────────────────────────────────────────────
void goTo(Screen s, uint32_t now) {
  if (g_wiping) return;
  g_wipeTo = s;
  g_wipeStart = now;
  g_wiping = true;
}
Screen current() { return g_screen; }

void spawn(Item it, int x, int y, float vx, float vy, uint32_t now, uint32_t lifeMs, int scale, float gravity) {
  Particle* slot = &g_parts[0];
  for (auto& p : g_parts) {
    if (now - p.born >= p.life) { slot = &p; break; }
    if (p.born < slot->born) slot = &p;
  }
  *slot = Particle{now, lifeMs, (float)x, (float)y, vx, vy, gravity, it, (uint8_t)scale};
}

void burst(Item it, int x, int y, int n, uint32_t now, int scale) {
  for (int i = 0; i < n; ++i) {
    const float a = (i + rnd(-30, 30) / 100.0f) / n * 6.2832f;
    const float sp = rnd(70, 120) / 100.0f;
    spawn(it, x + rnd(-4, 4), y + rnd(-4, 4), cosf(a) * 45 * sp, sinf(a) * 35 * sp - rnd(30, 50), now,
          800 + rnd(0, 250), scale, (float)rnd(20, 60));
  }
}

void drawParticles(M5Canvas& c, uint32_t now) {
  for (auto& p : g_parts) {
    const uint32_t age = now - p.born;
    if (!p.life || age >= p.life) continue;
    const float s = age / 1000.0f;
    const int x = (int)(p.x + p.vx * s);
    const int y = (int)(p.y + p.vy * s + 0.5f * p.g * s * s);
    // Fade out by blinking in the last quarter (no alpha on 565 sprites).
    if (age > p.life * 3 / 4 && (age / 60) % 2) continue;
    pixel_art::drawItem(c, p.it, x, y, p.scale);
  }
}

void drawPetAtQ(M5Canvas& c, int x, int feet, PetState st, uint32_t now, int scaleQ, bool flip) {
  const int cy = feet - (32 - 2) * scaleQ / 4;
  if (!packs::hasActivePet()) return;
  packs::drawActiveQ(c, x, cy, st, now, scaleQ, flip);
  if (g_outfit) drawOutfit(c, *g_outfit, x, cy, st, now, scaleQ, flip);
}

void drawPetAt(M5Canvas& c, int x, int feet, PetState st, uint32_t now, int scale, bool flip) {
  // Cells are bottom-anchored with ~2 px of padding.
  const int cy = feet - (32 - 2) * scale;
  if (packs::hasActivePet()) {
    packs::drawActive(c, x, cy, st, now, scale, flip);
  } else {
    c.fillEllipse(x, feet - 30, 22, 30, kWhite);
    c.drawEllipse(x, feet - 30, 22, 30, kInk);
  }
}

pixel_art::Tint tintFor(const View& v) {
  if (v.sleeping || v.bedtime) return pixel_art::Tint::LightsOff;
  switch (v.phase) {
    case TimePhase::Night:   return pixel_art::Tint::Night;
    case TimePhase::Evening: return pixel_art::Tint::Evening;
    default:                 return pixel_art::Tint::Day;
  }
}

const char* sceneFor(const View& v) {
  const char* s = pixel_art::chosenScene();
  return s && s[0] ? s : pixel_art::homeSceneFor(v.petId);
}

bool inside(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

void button(M5Canvas& c, int x, int y, int w, int h, const char* label, bool pressed, bool enabled) {
  const uint16_t ink = enabled ? kInk : kTileDim;
  c.fillRect(x + 2, y + 2, w, h, ink);                   // drop shadow
  const int o = pressed ? 2 : 0;
  c.fillRect(x + o, y + o, w, h, pressed ? kBarLine : kWhite);
  c.drawRect(x + o, y + o, w, h, ink);
  setFont(c, true);
  c.setTextDatum(middle_center);
  c.setTextColor(ink);
  c.drawString(label, x + o + w / 2, y + o + h / 2 + 1);
}

int header(M5Canvas& c, const char* title) {
  c.fillRect(0, 0, kW, 24, kBar);
  c.drawFastHLine(0, 24, kW, kInk);
  icon(c, Icon::Back, 8, 8, kInk, 1);
  setFont(c, true);
  c.setTextDatum(middle_center);
  c.setTextColor(kInk);
  c.drawString(title, kW / 2, 13);
  return 25;
}

bool headerBackHit(int x, int y) { return y < 30 && x < 60; }

// ── Public API ────────────────────────────────────────────────────────────
void showFact(const char* title, const char* text, uint32_t now) {
  snprintf(g_factTitle, sizeof g_factTitle, "%s", title);
  for (char* q = g_factTitle; *q; ++q) if (*q >= 'a' && *q <= 'z') *q -= 32;
  snprintf(g_factText, sizeof g_factText, "%s", text);
  if (!factShowing(now)) g_factStart = now;
  g_factUntil = now + kFactMs;
  g_happyUntil = now + 1500;
}

bool atHome() { return g_screen == Screen::Home && !g_wiping && g_open == Open::None; }

bool factShowing(uint32_t now) { return (int32_t)(g_factUntil - now) > 200; }

void say(const char* text, uint32_t now, uint32_t ms) {
  strncpy(g_say, text, sizeof g_say - 1);
  g_say[sizeof g_say - 1] = 0;
  g_sayUntil = now + ms;
}

void animate(Anim a, uint32_t now, int item) {
  if (a == Anim::Clean) {
    g_cleanPileCount = g_lastPileCount;
    memcpy(g_cleanPiles, g_lastPiles, sizeof g_cleanPiles);
  }
  g_anim = a;
  g_animStart = now;
  g_animItem = item;
  if (a == Anim::Play || a == Anim::Feed || a == Anim::Clean) g_targetX = g_petX;
}

void showReminder(const char* text, uint32_t now) {
  showFact("REMINDER", text, now);
  animate(Anim::Greet, now);
}

void showCoins(int n, uint32_t now) {
  burst(Item::Coin, (int)g_petX, kFeet - 110, n < 5 ? 4 : n > 30 ? 12 : 4 + (n - 5) / 3, now);
  g_happyUntil = now + 1200;
}

void celebrateGoal(uint32_t now) {
  g_goalFlashUntil = now + 2400;
  burst(Item::Star, kRingCx, kRingCy, 8, now);
  burst(Item::Heart, (int)g_petX, kFeet - 100, 6, now);
  g_happyUntil = now + 2000;
  animate(Anim::Greet, now);
}

bool busy(uint32_t now) { return g_anim != Anim::None && now - g_animStart < animLength(g_anim); }

void draw(M5Canvas& c, const View& v) {
  if (v.bedtime && g_screen != Screen::Home) {
    if (g_screen == Screen::MiniGame) miniLeave();
    g_screen = Screen::Home;
    g_wiping = false;
  }
  switch (g_screen) {
    case Screen::Home:     drawHome(c, v); break;
    case Screen::Game:     drawGame(c, v); break;
    case Screen::Settings: drawSettings(c, v); break;
    case Screen::Pets:     drawDen(c, v); break;
    case Screen::Adopt:    drawAdopt(c, v); break;
    case Screen::Album:    drawAlbum(c, v); break;
    case Screen::Travel:   drawTravel(c, v); break;
    case Screen::Friends:  drawFriends(c, v); break;
    case Screen::Camera:   drawCamera(c, v); break;
    case Screen::Gallery:  drawGallery(c, v); break;
    case Screen::Timer:    drawTimer(c, v); break;
    case Screen::GameMenu: drawGameMenu(c, v); break;
    case Screen::MiniGame: drawMiniGame(c, v); break;
    case Screen::Shop:     drawShop(c, v); break;
    case Screen::Stuff:    drawStuff(c, v); break;
  }
  // A friends session that ended (both done, timeout, no friend) returns home.
  static uint32_t friendsClosedMs = 0;
  if (g_screen == Screen::Friends && !v.friendsOpen && !g_wiping) {
    if (!friendsClosedMs) friendsClosedMs = v.now;
    if (v.now - friendsClosedMs > 600) { goTo(Screen::Home, v.now); friendsClosedMs = 0; }
  } else {
    friendsClosedMs = 0;
  }
  if (v.timerAlarm) drawAlarm(c, v);
  if (v.findRinging) drawFindAlarm(c, v);
  if (g_wiping) {
    const float p = (v.now - g_wipeStart) / (float)kWipeMs;
    if (p >= 0.5f && g_screen != g_wipeTo) {
      g_screen = g_wipeTo;
      g_open = g_closing = Open::None;
    }
    if (p >= 1.0f) g_wiping = false;
    else drawWipe(c, p < 0.5f ? p * 2 : (1 - p) * 2);
  }
}

Command touch(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed) {
  if (v.findRinging) return wasPressed ? Command{Cmd::FindStop, 0} : Command{};
  if (v.timerAlarm) return wasPressed ? Command{Cmd::TimerDismiss, 0} : Command{};
  if (g_wiping) return {};
  switch (g_screen) {
    case Screen::Home:     return touchHome(c, v, x, y, wasPressed);
    case Screen::Game:     return touchGame(c, v, x, y, wasPressed, pressed);
    case Screen::Settings: return touchSettings(c, v, x, y, wasPressed);
    case Screen::Pets:     return touchDen(c, v, x, y, wasPressed);
    case Screen::Adopt:    return touchAdopt(c, v, x, y, wasPressed);
    case Screen::Album:    return touchAlbum(c, v, x, y, wasPressed);
    case Screen::Travel:   return touchTravel(c, v, x, y, wasPressed);
    case Screen::Friends:  return touchFriends(c, v, x, y, wasPressed);
    case Screen::Camera:   return touchCamera(c, v, x, y, wasPressed);
    case Screen::Gallery:  return touchGallery(c, v, x, y, wasPressed);
    case Screen::Timer:    return touchTimer(c, v, x, y, wasPressed);
    case Screen::GameMenu: return touchGameMenu(c, v, x, y, wasPressed);
    case Screen::MiniGame: return touchMiniGame(c, v, x, y, wasPressed, pressed);
    case Screen::Shop:     return touchShop(c, v, x, y, wasPressed);
    case Screen::Stuff:    return touchStuff(c, v, x, y, wasPressed);
  }
  return {};
}

}  // namespace pixel_app
