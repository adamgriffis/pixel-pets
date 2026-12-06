#include "pixel_home.h"
#include "pixel_ui.h"
#include <string.h>
#include <stdio.h>

namespace pixel_home {
using namespace pixel_ui;

namespace {

enum class Open : uint8_t { None, Menu, Care, Info };
Open     g_open = Open::None;
uint32_t g_openMs = 0;
Nav      g_navDown = Nav::None;
uint32_t g_navDownMs = 0;

char     g_say[40] = "";
uint32_t g_sayUntil = 0;

// "+N" bubble when happiness goes up.
int      g_lastHapp = -1;
int      g_burst = 0;
uint32_t g_burstUntil = 0;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return lgfx::color565(r, g, b); }

// Sky bands per time of day, top to bottom.
const uint16_t kSkyDay[4]     = {rgb(98,182,255),  rgb(120,196,255), rgb(146,210,255), rgb(172,222,255)};
const uint16_t kSkyMorning[4] = {rgb(120,170,240), rgb(170,190,240), rgb(240,200,200), rgb(255,220,170)};
const uint16_t kSkyEvening[4] = {rgb(70,80,170),   rgb(150,90,170),  rgb(230,120,120), rgb(255,170,100)};
const uint16_t kSkyNight[4]   = {rgb(16,20,52),    rgb(22,28,66),    rgb(30,38,84),    rgb(40,50,100)};

int sceneBottom(const M5Canvas& c) { return c.height() - navHeight(c) - kStripH; }

void drawCloud(M5Canvas& c, int x, int y, uint16_t col) {
  c.fillRect(x, y + 4, 30, 8, col);
  c.fillRect(x + 6, y, 16, 6, col);
  c.fillRect(x - 4, y + 8, 38, 4, col);
}

void drawScene(M5Canvas& c, const View& v) {
  const int W = c.width();
  const int ground = sceneBottom(c) - 24;
  const uint16_t* sky = v.phase == TimePhase::Night   ? kSkyNight
                      : v.phase == TimePhase::Evening ? kSkyEvening
                      : v.phase == TimePhase::Morning ? kSkyMorning
                                                      : kSkyDay;
  const int band = ground / 4 + 1;
  for (int i = 0; i < 4; ++i) c.fillRect(0, i * band, W, band, sky[i]);

  // Slow drift for clouds, twinkle for stars.
  const int drift = (int)((v.now / 120) % (W + 60));
  if (v.phase == TimePhase::Night) {
    static const uint8_t stars[][2] = {{18,40},{52,70},{90,34},{140,58},{176,30},{210,80},{30,110},{120,96},{200,120}};
    for (auto& s : stars) {
      const bool on = ((v.now / 600) + s[0]) % 5 != 0;
      if (on) c.fillRect(s[0], s[1], 2, 2, kCream);
    }
    // Moon with a bite out of it.
    const int mx = W - 46, my = 52;
    c.fillCircle(mx, my, 12, rgb(250,240,190));
    c.fillCircle(mx + 6, my - 4, 10, sky[1]);
  } else {
    const int sx = W - 42, sy = 52;
    c.fillCircle(sx, sy, 12, rgb(255,214,64));
    c.drawCircle(sx, sy, 12, rgb(240,160,40));
    static const int8_t rays[][2] = {{0,-20},{0,17},{-20,0},{17,0},{-15,-15},{12,-15},{-15,12},{12,12}};
    for (auto& r : rays) c.fillRect(sx + r[0], sy + r[1], 4, 4, rgb(255,200,60));
    drawCloud(c, (26 + drift) % (W + 60) - 50, 44, kWhite);
    drawCloud(c, (W / 2 + 10 + drift / 2) % (W + 60) - 50, 78, kWhite);
  }

  // Brick wall with a stone cap.
  const int wy = ground - 30;
  const uint16_t brick = v.phase == TimePhase::Night ? rgb(110,54,48) : rgb(178,84,62);
  const uint16_t mortar = v.phase == TimePhase::Night ? rgb(70,34,34) : rgb(120,52,44);
  c.fillRect(0, wy, W, 30, brick);
  for (int r = 0; r < 30; r += 6) {
    c.drawFastHLine(0, wy + r, W, mortar);
    const int off = (r / 6) % 2 ? 6 : 0;
    for (int x = off; x < W; x += 12) c.drawFastVLine(x, wy + r, 6, mortar);
  }
  c.fillRect(0, wy - 3, W, 3, rgb(206,206,214));
  c.drawFastHLine(0, wy - 3, W, rgb(150,150,160));

  // Grass.
  const uint16_t grass = v.phase == TimePhase::Night ? rgb(50,100,50) : rgb(94,170,72);
  c.fillRect(0, ground, W, sceneBottom(c) - ground, grass);
  for (int x = 0; x < W; x += 4) {
    c.drawPixel(x, ground, rgb(130,200,90));
    c.drawPixel(x + (x / 4) % 3, ground + 2, rgb(60,130,52));
  }

  // Poop piles, mapped from the landscape layout onto the grass.
  for (int i = 0; i < v.pileCount && v.pileX; ++i) {
    const int px = 12 + (v.pileX[i] * (W - 24)) / 320;
    const int py = ground + 8 + (i % 2) * 6;
    const uint16_t brown = rgb(120,78,40);
    c.fillRect(px - 5, py + 4, 11, 3, brown);
    c.fillRect(px - 3, py + 1, 7, 3, brown);
    c.fillRect(px - 1, py - 1, 3, 2, brown);
    // Stink lines.
    if ((v.now / 300 + i) % 2) {
      c.drawPixel(px - 4, py - 4, kTileDim);
      c.drawPixel(px + 4, py - 5, kTileDim);
    }
  }
}

void drawPet(M5Canvas& c, const View& v) {
  const int W = c.width();
  const int feet = sceneBottom(c) - 10;
  const int cy = feet - 64;  // 64x64 at 2x → 128 tall, centred
  if (packs::hasActivePet()) {
    packs::drawActive(c, W / 2, cy, v.petState, v.now, 2);
  } else {
    // No pack installed: a speckled egg so the screen still makes sense.
    c.fillEllipse(W / 2, feet - 30, 22, 30, kWhite);
    c.drawEllipse(W / 2, feet - 30, 22, 30, kInk);
    c.fillRect(W / 2 - 8, feet - 40, 4, 4, kBarLine);
    c.fillRect(W / 2 + 6, feet - 26, 4, 4, kBarLine);
  }
  if (v.sleeping) {
    setFont(c, true);
    const int t = (v.now / 500) % 3;
    shadowText(c, "z", W / 2 + 40, cy - 40, kWhite);
    if (t > 0) shadowText(c, "Z", W / 2 + 50, cy - 52, kWhite);
    if (t > 1) shadowText(c, "Z", W / 2 + 62, cy - 64, kWhite);
  }
}

const char* stripText(const View& v) {
  if ((int32_t)(g_sayUntil - v.now) > 0 && g_say[0]) return g_say;
  if (v.sleeping)                return "SHH... SLEEPING";
  if (v.needs.fullness < 30)     return "I'M HUNGRY";
  if (v.pileCount > 0)           return "IT'S STINKY IN HERE";
  if (v.needs.energy < 25)       return "I'M SLEEPY";
  if (v.needs.happiness < 30)    return "PLAY WITH ME!";
  if (v.needs.happiness > 80)    return "I LOVE YOU!";
  return "HI THERE!";
}

int heartsFilled(const Needs& n) {
  const int avg = (n.happiness + n.energy + n.fullness) / 3;
  return (avg * 16 + 50) / 100;
}

const Tile kCareTiles[] = {
  {Icon::Feed,  "FEED",   true},
  {Icon::Basket, "GATHER", true},
  {Icon::Play,  "PLAY",   true},
  {Icon::Clean, "CLEAN",  true},
  {Icon::Sleep, "SLEEP",  true},
  {Icon::Heart, "TICKLE", true},
};
const Action kCareActions[] = {Action::Feed, Action::Gather, Action::Play,
                               Action::Clean, Action::Sleep, Action::PetTickle};

const Tile kMenuTiles[] = {
  {Icon::Games,    "GAMES",  true},
  {Icon::Travel,   "TRAVEL", true},
  {Icon::Trophy,   "SPORT",  true},
  {Icon::Music,    "MEDIA",  true},
  {Icon::Timer,    "TIMER",  true},
  {Icon::Settings, "SETUP",  true},
};
const Action kMenuActions[] = {Action::Games, Action::Travel, Action::Sport,
                               Action::Media, Action::Timer, Action::Settings};

float openProgress(uint32_t now) {
  const float p = (now - g_openMs) / 160.0f;
  return p > 1 ? 1 : p;
}

void bar(M5Canvas& c, int x, int y, const char* label, int pct, uint16_t col) {
  setFont(c);
  c.setTextDatum(top_left);
  c.setTextColor(kInk);
  c.drawString(label, x, y + 1);
  const int bx = x + 62, bw = c.width() - bx - 12;
  c.fillRect(bx, y, bw, 9, kTrack);
  c.fillRect(bx + 1, y + 1, (bw - 2) * pct / 100, 7, col);
}

void drawInfo(M5Canvas& c, const View& v) {
  const float p = openProgress(v.now);
  const int bottom = c.height() - navHeight(c);
  const int h = 96;
  const int y = bottom - (int)(h * p);
  c.fillRect(0, y, c.width(), h, kBar);
  c.drawFastHLine(0, y, c.width(), kInk);
  setFont(c, true);
  c.setTextDatum(top_left);
  c.setTextColor(kInk);
  c.drawString(v.petName && v.petName[0] ? v.petName : "MY PET", 6, y + 5);
  icon(c, Icon::Back, c.width() - 16, y + 4, kInk);
  bar(c, 8, y + 22, "HAPPY",  v.needs.happiness, kHeart);
  bar(c, 8, y + 36, "ENERGY", v.needs.energy,    kBattery);
  bar(c, 8, y + 50, "FULL",   v.needs.fullness,  rgb(255,190,60));
  char inv[48];
  snprintf(inv, sizeof inv, "FOOD  %u APPLE  %u BERRY  %u FISH",
           (unsigned)v.apples, (unsigned)v.berries, (unsigned)v.fish);
  setFont(c);
  c.drawString(inv, 8, y + 70);
}

}  // namespace

void say(const char* text, uint32_t now, uint32_t ms) {
  strncpy(g_say, text, sizeof g_say - 1);
  g_say[sizeof g_say - 1] = 0;
  g_sayUntil = now + ms;
}

bool panelOpen() { return g_open != Open::None; }
void closePanel() { g_open = Open::None; }

void draw(M5Canvas& c, const View& v) {
  // Track happiness gains for the "+N" bubble.
  if (g_lastHapp >= 0 && v.needs.happiness > g_lastHapp) {
    g_burst = ((int32_t)(g_burstUntil - v.now) > 0 ? g_burst : 0) + (v.needs.happiness - g_lastHapp);
    g_burstUntil = v.now + 1800;
  }
  g_lastHapp = v.needs.happiness;

  drawScene(c, v);
  drawPet(c, v);

  statusBar(c, v.timeText, v.battery, v.charging);
  heartMeter(c, 6, kStatusH + 3, heartsFilled(v.needs));
  if ((int32_t)(g_burstUntil - v.now) > 0) {
    char b[8];
    snprintf(b, sizeof b, "+%d", g_burst);
    bubble(c, 8, kStatusH + kMeterH + 12, b, true);
  }

  messageStrip(c, sceneBottom(c), stripText(v));

  if (g_open == Open::Care) {
    Tile t[6];
    memcpy(t, kCareTiles, sizeof t);
    t[0].enabled = v.hasFood;
    t[3].enabled = v.pileCount > 0;
    panel(c, "CARE", t, 6, openProgress(v.now));
  } else if (g_open == Open::Menu) {
    Tile t[6];
    memcpy(t, kMenuTiles, sizeof t);
    t[0].enabled = v.canGames;
    t[1].enabled = v.canTravel;
    panel(c, "MENU", t, 6, openProgress(v.now));
  } else if (g_open == Open::Info) {
    drawInfo(c, v);
  }

  Nav lit = (v.now - g_navDownMs < 150) ? g_navDown : Nav::None;
  if (lit == Nav::None) {
    lit = g_open == Open::Menu ? Nav::Menu
        : g_open == Open::Care ? Nav::Care
        : g_open == Open::Info ? Nav::Info : Nav::None;
  }
  navBar(c, lit);
}

Action touch(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed) {
  (void)pressed;
  if (!wasPressed) return Action::None;

  const Nav n = navHit(c, x, y);
  if (n != Nav::None) {
    g_navDown = n;
    g_navDownMs = v.now;
    const Open want = n == Nav::Menu ? Open::Menu : n == Nav::Care ? Open::Care : Open::Info;
    g_open = (g_open == want) ? Open::None : want;
    g_openMs = v.now;
    return Action::None;
  }

  if (g_open == Open::Care || g_open == Open::Menu) {
    const int hit = panelHit(c, 6, x, y);
    if (hit == -2) { g_open = Open::None; return Action::None; }
    if (hit >= 0) {
      const bool care = g_open == Open::Care;
      g_open = Open::None;
      return care ? kCareActions[hit] : kMenuActions[hit];
    }
    // Tap above the panel closes it.
    if (y < c.height() - navHeight(c) - 130) { g_open = Open::None; }
    return Action::None;
  }
  if (g_open == Open::Info) {
    g_open = Open::None;
    return Action::None;
  }

  // Tap on the pet: head pat. Anywhere else in the scene: nothing yet.
  const int feet = sceneBottom(c) - 10;
  if (x > c.width() / 2 - 64 && x < c.width() / 2 + 64 && y > feet - 128 && y < feet) {
    return Action::PetTap;
  }
  return Action::None;
}

}  // namespace pixel_home
