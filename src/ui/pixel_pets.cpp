// Hatching, growing up and the den (design doc: "Pet life cycle").
//   - Home while the pet is an egg (warm it) or the device has no pet yet.
//   - The name card after hatching.
//   - The den (Screen::Pets): every pet, bring one out, release one, adopt.
//   - The adopt nest (Screen::Adopt): pick one of three eggs.
//   - The animal album (Screen::Album): a real-animal card per species.
// Reads the roster (pets.h) to draw; changes go back to main.cpp as Commands.
#include "pixel_internal.h"
#include "../growth_logic.h"
#include "../pets.h"
#include "../owner.h"
#include "../animals.h"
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
constexpr int kStripY = kH - kNavH - kStripH;
constexpr int kFeet = 252;

char* upper(char* s) { for (char* p = s; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32; return s; }

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = top_left, bool bold = false,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

// Splits text into at most two centred lines that fit maxW.
void label2(M5Canvas& c, const char* s, int cx, int y, int maxW, bool bold = false, uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(top_center);
  c.setTextColor(col);
  if (c.textWidth(s) <= maxW) { c.drawString(s, cx, y); return; }
  char a[96];
  snprintf(a, sizeof a, "%s", s);
  // Break at the last space that keeps line one inside maxW.
  int cut = -1;
  for (int i = 0; a[i]; ++i) {
    if (a[i] != ' ') continue;
    a[i] = 0;
    if (c.textWidth(a) <= maxW) cut = i;
    a[i] = ' ';
  }
  if (cut < 0) { c.drawString(s, cx, y); return; }
  a[cut] = 0;
  c.drawString(a, cx, y);
  c.drawString(a + cut + 1, cx, y + 11);
}

const char* plural(int n, const char* one, const char* many) { return n == 1 ? one : many; }

uint32_t hash32(uint32_t v) { v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b; v ^= v >> 16; return v; }

// ── Egg drawing ───────────────────────────────────────────────────────────
// Egg + nest + cracks, centred at x with the egg's bottom at `feet`.
void drawEggAt(M5Canvas& c, const char* species, int x, int feet, int scaleQ, uint8_t warmth,
               uint32_t now, bool rubbing) {
  const int cellPx = 64 * scaleQ / 4;
  const int cy = feet - cellPx / 2 + 2 * scaleQ / 4;
  int dx = 0;
  if (rubbing)                                 dx = ((now / 70) % 2) ? 2 : -2;
  else if (warmth >= growth::kWarmthWobble && (now % 2400) < 500) dx = ((now / 110) % 2) ? 1 : -1;
  if (warmth >= growth::kWarmthCrack2 && (now % 1200) < 300) dx = ((now / 60) % 2) ? 2 : -2;
  packs::drawEgg(c, species, x + dx * scaleQ / 4, cy, scaleQ);
  // Cracks: zigzags across the shell's upper half (the egg spans about
  // 36 x 46 px of the 64 px cell, top at row 16).
  auto px = [&](int ex, int ey, int& sx, int& sy) {
    sx = x + dx * scaleQ / 4 + (ex - 32) * scaleQ / 4;
    sy = cy + (ey - 32) * scaleQ / 4;
  };
  if (warmth >= growth::kWarmthCrack) {
    static const int8_t z1[][2] = {{20, 30}, {25, 34}, {29, 29}, {33, 35}, {37, 30}, {41, 34}};
    for (int i = 0; i + 1 < 6; ++i) {
      int ax, ay, bx, by;
      px(z1[i][0], z1[i][1], ax, ay);
      px(z1[i + 1][0], z1[i + 1][1], bx, by);
      c.drawLine(ax, ay, bx, by, kInk);
      c.drawLine(ax, ay + 1, bx, by + 1, kInk);
    }
  }
  if (warmth >= growth::kWarmthCrack2) {
    static const int8_t z2[][2] = {{24, 22}, {28, 26}, {31, 21}, {35, 26}, {39, 22}};
    for (int i = 0; i + 1 < 5; ++i) {
      int ax, ay, bx, by;
      px(z2[i][0], z2[i][1], ax, ay);
      px(z2[i + 1][0], z2[i + 1][1], bx, by);
      c.drawLine(ax, ay, bx, by, kInk);
    }
  }
  packs::drawNest(c, species, x, cy, scaleQ);
}

void bottomButtons(M5Canvas& c, const char* a, bool aOn, const char* b, bool bOn) {
  c.fillRect(0, kH - kNavH, kW, kNavH, kBar);
  c.drawFastHLine(0, kH - kNavH, kW, kInk);
  button(c, 10, kH - kNavH + 8, 104, 28, a, false, aOn);
  button(c, 126, kH - kNavH + 8, 104, 28, b, false, bOn);
}

int bottomHit(int x, int y) {
  if (y < kH - kNavH) return -1;
  return x < kW / 2 ? 0 : 1;
}

uint32_t g_lastRubMs = 0;

// ── Den state ─────────────────────────────────────────────────────────────
int      g_sel = -1;           // selected pet tile
bool     g_confirmRelease = false;

// ── Adopt state ───────────────────────────────────────────────────────────
char     g_choices[3][25];
uint8_t  g_choiceCount = 0;
uint32_t g_adoptOpenedMs = 0;

constexpr int kTileW = 112, kTileH = 58, kGridX = 8, kGridY = 30;

void tileRect(int i, int& x, int& y) {
  x = kGridX + (i % 2) * kTileW;
  y = kGridY + (i / 2) * (kTileH + 2);
}

}  // namespace

// An egg in its nest with a gentle wobble (boot splash).
void drawEggWobbling(M5Canvas& c, const char* species, int x, int feet, int scaleQ, uint8_t warmth,
                     uint32_t now) {
  const int dx = (now % 1400) < 500 ? (((now / 110) % 2) ? 2 : -2) : 0;
  drawEggAt(c, species, x + dx, feet, scaleQ, warmth, now, false);
}

// ── Shared text ───────────────────────────────────────────────────────────
const char* stageLabel(uint8_t stage) {
  switch ((growth::Stage)stage) {
    case growth::Stage::Egg:   return "EGG";
    case growth::Stage::Baby:  return "BABY";
    case growth::Stage::Kid:   return "KID";
    case growth::Stage::Adult: return "ADULT";
  }
  return "";
}

void growthLine(const View& v, char* out, size_t n) {
  if (v.petStage == kNoPet) { snprintf(out, n, "NO PET YET"); return; }
  const auto stage = (growth::Stage)v.petStage;
  if (stage == growth::Stage::Egg) { snprintf(out, n, "WARM: %u%%", (unsigned)v.eggWarmth); return; }
  if (stage == growth::Stage::Adult) { snprintf(out, n, "ALL GROWN UP!"); return; }
  switch ((growth::Speed)v.growSpeed) {
    case growth::Speed::Full:
      snprintf(out, n, "GROWS UP IN ABOUT %u %s", (unsigned)v.growDays, plural(v.growDays, "DAY", "DAYS"));
      break;
    case growth::Speed::Half:
      snprintf(out, n, "GROWING SLOWLY. CARE FOR ME!");
      break;
    default:
      snprintf(out, n, v.sick ? "NOT GROWING. I FEEL SICK." : "NOT GROWING. CARE FOR ME!");
      break;
  }
}

void adoptReason(const View& v, char* out, size_t n) {
  switch ((pets::AdoptBlock)v.adoptBlock) {
    case pets::AdoptBlock::Growing:
      if (v.growingCount == 1 && v.growingName && v.growingName[0]) {
        char nm[16];
        snprintf(nm, sizeof nm, "%s", v.growingName);
        upper(nm);
        snprintf(out, n, "%s IS STILL GROWING. HELP %s GROW UP FIRST!", nm, nm);
      } else {
        snprintf(out, n, "%u PETS ARE STILL GROWING. HELP THEM GROW UP FIRST!", (unsigned)v.growingCount);
      }
      break;
    case pets::AdoptBlock::Full:
      snprintf(out, n, "YOUR DEN IS FULL: %u OF %u PETS", (unsigned)v.petCount, (unsigned)v.maxPets);
      break;
    case pets::AdoptBlock::NoSpecies:
      snprintf(out, n, "NO PETS ARE INSTALLED. ASK A PARENT.");
      break;
    default:
      out[0] = 0;
      break;
  }
}

void sprout(M5Canvas& c, int x, int y, uint8_t speed) {
  const uint16_t leaf = speed == (uint8_t)growth::Speed::Full ? lgfx::color565(0x5C, 0xC8, 0x48)
                      : speed == (uint8_t)growth::Speed::Half ? lgfx::color565(0xF0, 0xC8, 0x40)
                      : kTileDim;
  c.fillRect(x + 4, y + 3, 1, 6, kInk);         // stem
  c.fillRect(x + 1, y + 1, 3, 2, leaf);         // left leaf
  c.fillRect(x + 5, y, 3, 2, leaf);             // right leaf
  c.drawPixel(x, y + 1, kInk); c.drawPixel(x + 4, y + 2, kInk); c.drawPixel(x + 8, y, kInk);
  c.fillRect(x + 2, y + 8, 5, 1, kInk);         // ground
}

const char* adoptChoice(int i) { return i >= 0 && i < g_choiceCount ? g_choices[i] : ""; }

// ── Home: egg and no pet ──────────────────────────────────────────────────
bool drawNursery(M5Canvas& c, const View& v) {
  if (v.petStage != kNoPet && v.petStage != (uint8_t)growth::Stage::Egg) return false;
  const uint32_t now = v.now;
  pixel_art::drawScene(c, "meadow", tintFor(v));
  statusBar(c, v.timeText, v.battery, v.charging);
  const pets::Pet* p = pets::active();
  char strip[64];
  if (v.petStage == kNoPet) {
    // An empty nest and a big Adopt button.
    if (packs::count()) packs::drawNest(c, packs::info(0)->id, kW / 2, kFeet - 64 + 2, 8);
    char reason[96];
    adoptReason(v, reason, sizeof reason);
    button(c, 40, 120, 160, 36, "ADOPT AN EGG", false, reason[0] == 0);
    if (reason[0]) {
      c.fillRect(16, 164, kW - 32, 26, kCream);
      label2(c, reason, kW / 2, 166, kW - 40);
    }
    snprintf(strip, sizeof strip, "NO PET YET. ADOPT AN EGG!");
  } else {
    // Warmth meter where the heart meter usually is.
    const int y = kStatusH + 3;
    label(c, "WARM", 6, y + 1, top_left, true, kWhite);
    const int bx = 46, bw = kW - bx - 10;
    c.fillRect(bx, y, bw, 9, kTrack);
    c.fillRect(bx + 1, y + 1, (bw - 2) * v.eggWarmth / 100, 7, kHeart);
    const bool rubbing = now - g_lastRubMs < 400;
    drawEggAt(c, p ? p->species : "", kW / 2, kFeet, 8, v.eggWarmth, now, rubbing);
    if (v.eggWarmth == 0) snprintf(strip, sizeof strip, "RUB THE EGG TO WARM IT!");
    else if (v.eggWarmth < growth::kWarmthCrack) snprintf(strip, sizeof strip, "WARM %u%%. KEEP RUBBING!", (unsigned)v.eggWarmth);
    else snprintf(strip, sizeof strip, "IT'S CRACKING! %u%% WARM", (unsigned)v.eggWarmth);
  }
  drawParticles(c, now);
  messageStrip(c, kStripY, strip);
  bottomButtons(c, "MY PETS", true, "SETUP", true);
  return true;
}

bool touchNursery(M5Canvas& c, const View& v, int x, int y, bool wasPressed, Command& out) {
  (void)c;
  if (v.petStage != kNoPet && v.petStage != (uint8_t)growth::Stage::Egg) return false;
  const int b = bottomHit(x, y);
  if (b >= 0) {
    if (wasPressed) {
      if (b == 0) { denReset(); goTo(Screen::Pets, v.now); }
      else goTo(Screen::Settings, v.now);
    }
    return true;
  }
  if (v.petStage == kNoPet) {
    if (wasPressed && inside(x, y, 40, 120, 160, 36) && v.adoptBlock == (uint8_t)pets::AdoptBlock::None) {
      adoptReset(v.now);
      goTo(Screen::Adopt, v.now);
    }
    return true;
  }
  // Rubbing: any touch over the egg, a few times a second.
  if (inside(x, y, kW / 2 - 50, kFeet - 120, 100, 124) && v.now - g_lastRubMs > 250) {
    g_lastRubMs = v.now;
    out.cmd = Cmd::WarmEgg;
    if ((v.now / 250) % 3 == 0) spawn(Item::Heart, x, y - 10, 0, -40, v.now, 700);
  }
  return true;
}

// ── Name card after hatching ──────────────────────────────────────────────
void drawNameCard(M5Canvas& c, const View& v) {
  if (!v.naming) return;
  const int x = 14, y = 34, w = kW - 28, h = 132;
  c.fillRect(x + 3, y + 3, w, h, kInk);
  c.fillRect(x, y, w, h, kCream);
  c.drawRect(x, y, w, h, kInk);
  c.drawRect(x + 1, y + 1, w - 2, h - 2, kInk);
  char t[48], nm[16];
  snprintf(nm, sizeof nm, "%s", v.petName ? v.petName : "");
  upper(nm);
  snprintf(t, sizeof t, "SAY HI TO %s!", nm);
  label2(c, t, kW / 2, y + 10, w - 16, true, kHeart);
  char sp[40], line[64];
  snprintf(sp, sizeof sp, "%s", v.speciesName ? v.speciesName : "");
  upper(sp);
  char whose[24];
  owner::possessive(owner::name(), whose, sizeof whose);
  if (whose[0]) snprintf(line, sizeof line, "%s BABY %s", whose, sp);
  else snprintf(line, sizeof line, "A BABY %s", sp);
  label2(c, line, kW / 2, y + 38, w - 16);
  if (v.morphName && v.morphName[0]) {
    char m[20];
    snprintf(m, sizeof m, "%s", v.morphName);
    upper(m);
    snprintf(line, sizeof line, "COLORS: %s", m);
    label(c, line, kW / 2, y + 62, top_center);
  }
  button(c, x + 12, y + h - 40, 84, 28, "KEEP", false, true);
  button(c, x + w - 12 - 100, y + h - 40, 100, 28, "NEW NAME", false, true);
}

bool touchNameCard(const View& v, int x, int y, bool wasPressed, Command& out) {
  if (!v.naming) return false;
  if (!wasPressed) return true;
  const int cx = 14, cy = 34, w = kW - 28, h = 132;
  if (inside(x, y, cx + 12, cy + h - 40, 84, 28)) out.cmd = Cmd::KeepName;
  else if (inside(x, y, cx + w - 112, cy + h - 40, 100, 28)) out.cmd = Cmd::NewName;
  return true;
}

// ── Den ───────────────────────────────────────────────────────────────────
void denReset() { g_sel = -1; g_confirmRelease = false; }

void drawDen(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  char title[32];
  snprintf(title, sizeof title, "MY PETS  %u OF %u", (unsigned)v.petCount, (unsigned)v.maxPets);
  header(c, title);
  const int n = pets::count();
  if (g_sel >= n) g_sel = -1;
  for (int i = 0; i < n; ++i) {
    const pets::Pet* p = pets::at(i);
    int x, y;
    tileRect(i, x, y);
    const bool out = i == pets::activeIndex();
    const bool sel = i == g_sel;
    c.fillRect(x + 2, y + 2, kTileW - 4, kTileH - 4, sel ? lgfx::color565(255, 236, 170) : kWhite);
    c.drawRect(x + 2, y + 2, kTileW - 4, kTileH - 4, sel ? kHeart : kInk);
    if (sel) c.drawRect(x + 3, y + 3, kTileW - 6, kTileH - 6, kHeart);
    // Clip the sprite to the tile.
    c.setClipRect(x + 3, y + 3, kTileW - 6, kTileH - 6);
    if (p->g.stage == growth::Stage::Egg) drawEggAt(c, p->species, x + 26, y + kTileH - 4, 3, p->g.warmth, v.now, false);
    else packs::drawPetPreview(c, p->species, p->morph, p->skinSeed, x + 26, y + kTileH / 2 + 2, 3);
    c.clearClipRect();
    char nm[16];
    snprintf(nm, sizeof nm, "%s", p->name);
    upper(nm);
    label(c, nm, x + 50, y + 12, top_left, true);
    label(c, stageLabel((uint8_t)p->g.stage), x + 50, y + 26);
    if (out) icon(c, Icon::Heart, x + kTileW - 16, y + 7, kHeart, 1);
    if (p->flags & pets::kFlagNews) pixel_art::drawItem(c, Item::Star, x + kTileW - 12, y + kTileH - 14, 1);
  }
  if (n == 0) label2(c, "NO PETS YET. ADOPT AN EGG BELOW!", kW / 2, 120, kW - 40);

  // Bottom: Adopt (with the reason when it's blocked), or the selected pet's actions.
  c.fillRect(0, kH - kNavH, kW, kNavH, kBar);
  c.drawFastHLine(0, kH - kNavH, kW, kInk);
  if (g_sel >= 0) {
    const pets::Pet* p = pets::at(g_sel);
    const bool isOut = g_sel == pets::activeIndex();
    button(c, 10, kH - kNavH + 8, 104, 28, isOut ? "IS OUT" : "TAKE OUT", false, !isOut);
    button(c, 126, kH - kNavH + 8, 104, 28, "RELEASE", false, true);
    (void)p;
  } else {
    char reason[96];
    adoptReason(v, reason, sizeof reason);
    button(c, 40, kH - kNavH + 8, 160, 28, "ADOPT AN EGG", false, reason[0] == 0);
    if (reason[0]) {
      c.fillRect(0, kH - kNavH - 26, kW, 26, kCream);
      c.drawFastHLine(0, kH - kNavH - 26, kW, kInk);
      label2(c, reason, kW / 2, kH - kNavH - 24, kW - 16);
    }
  }

  if (g_confirmRelease && g_sel >= 0) {
    const pets::Pet* p = pets::at(g_sel);
    const int x = 14, y = 70, w = kW - 28, h = 150;
    c.fillRect(x + 3, y + 3, w, h, kInk);
    c.fillRect(x, y, w, h, kCream);
    c.drawRect(x, y, w, h, kInk);
    char nm[16], t[80];
    snprintf(nm, sizeof nm, "%s", p->name);
    upper(nm);
    snprintf(t, sizeof t, "LET %s GO BACK TO THE WILD?", nm);
    label2(c, t, kW / 2, y + 12, w - 16, true);
    snprintf(t, sizeof t, "%s WILL BE HAPPY THERE. YOU CAN'T BRING %s BACK.", nm, nm);
    label2(c, t, kW / 2, y + 44, w - 16);
    if (p->g.stage != growth::Stage::Egg)
      packs::drawPetPreview(c, p->species, p->morph, p->skinSeed, kW / 2, y + 86, 3);
    button(c, x + 10, y + h - 38, 96, 28, "GOODBYE", false, true);
    button(c, x + w - 106, y + h - 38, 96, 28, "KEEP", false, true);
  }
}

Command touchDen(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  const int n = pets::count();
  if (g_confirmRelease) {
    const int bx = 14, by = 70, w = kW - 28, h = 150;
    if (inside(x, y, bx + 10, by + h - 38, 96, 28) && g_sel >= 0) {
      out = {Cmd::Release, g_sel};
      g_sel = -1;
    }
    g_confirmRelease = false;
    (void)w;
    return out;
  }
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return out; }
  if (y >= kH - kNavH) {
    if (g_sel >= 0) {
      if (x < kW / 2) {
        if (g_sel != pets::activeIndex()) { out = {Cmd::BringOut, g_sel}; goTo(Screen::Home, v.now); }
      } else {
        g_confirmRelease = true;
      }
    } else if (inside(x, y, 40, kH - kNavH + 8, 160, 28) && v.adoptBlock == (uint8_t)pets::AdoptBlock::None) {
      adoptReset(v.now);
      goTo(Screen::Adopt, v.now);
    }
    return out;
  }
  for (int i = 0; i < n; ++i) {
    int tx, ty;
    tileRect(i, tx, ty);
    if (inside(x, y, tx, ty, kTileW, kTileH)) { g_sel = g_sel == i ? -1 : i; return out; }
  }
  g_sel = -1;
  return out;
}


// ── Album ─────────────────────────────────────────────────────────────────
namespace {
int      g_card = -1;           // open card (pack index), -1 = the grid
uint32_t g_cardFact = 0;        // which fact the card shows
int      g_lockedTap = -1;      // locked tile tapped: show how to unlock it
uint32_t g_lockedTapMs = 0;
int      g_albumPage = 0;       // 8 cards a page

constexpr int kAlbumPerPage = 8;
constexpr int kPageBtnW = 40;

int albumPages() { return (packs::count() + kAlbumPerPage - 1) / kAlbumPerPage; }

// The pet's shape in one colour (a locked card).
void drawSilhouette(M5Canvas& c, const char* id, int cx, int cy, int scaleQ, uint16_t col) {
  uint16_t pal[256];
  const uint8_t* px = nullptr;
  if (!packs::previewData(id, 0, 0, pal, &px)) return;
  const int out = 64 * scaleQ / 4, x0 = cx - out / 2, y0 = cy - out / 2;
  for (int oy = 0; oy < out; ++oy) {
    const uint8_t* srcRow = px + (oy * 4 / scaleQ) * 64;
    for (int ox = 0; ox < out; ++ox)
      if (srcRow[ox * 4 / scaleQ]) c.drawPixel(x0 + ox, y0 + oy, col);
  }
}

void shortDate(uint32_t t, char* out, size_t n) {
  static const char* const kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  int y, m, d;
  growth::dateOf(t, y, m, d);
  snprintf(out, n, "%s %d", kMonths[(m - 1) % 12], d);
}

void speciesUpper(uint8_t i, char* out, size_t n) {
  snprintf(out, n, "%s", packs::info(i)->name);
  upper(out);
}

constexpr int kCardBtnY = kH - kNavH + 8;

void drawCard(M5Canvas& c, const View& v, uint8_t i) {
  const packs::PackInfo* info = packs::info(i);
  const pets::AlbumEntry* e = pets::albumFind(info->id);
  c.fillScreen(kCream);
  char t[120];
  speciesUpper(i, t, sizeof t);
  header(c, t);
  const int px = 20, py = 30, pw = 200, ph = 150;
  c.fillRect(px - 3, py - 3, pw + 6, ph + 6, kInk);
  if (animals::drawPhoto(c, info->id, px, py)) {
    // Credit the photographer on a strip across the photo's foot.
    char cr[80];
    if (animals::photoCredit(info->id, cr, sizeof cr)) {
      upper(cr);
      setFont(c);
      c.fillRect(px, py + ph - 11, pw, 11, kInk);
      c.setClipRect(px, py + ph - 11, pw, 11);
      const char* line = cr;
      if (c.textWidth(line) > pw - 6 && strncmp(line, "PHOTO: ", 7) == 0) line += 7;
      c.setTextDatum(top_center);
      c.setTextColor(kWhite);
      c.drawString(line, px + pw / 2, py + ph - 9);
      c.setTextDatum(top_left);
      c.clearClipRect();
    }
  } else {
    // No photo installed: the pet itself on a sky card.
    c.fillRect(px, py, pw, ph, lgfx::color565(0xCF, 0xE6, 0xFF));
    if (e) packs::drawPetPreview(c, info->id, 0, 0, kW / 2, py + ph / 2, 8);
  }
  char nm[16], when[12];
  snprintf(nm, sizeof nm, "%s", e ? e->byName : "");
  upper(nm);
  shortDate(e ? e->unlockedAt : 0, when, sizeof when);
  snprintf(t, sizeof t, "%s UNLOCKED THIS CARD ON %s", nm, when);
  label2(c, t, kW / 2, py + ph + 6, kW - 16, false, kHeart);
  // One fact at a time.
  char f[200];
  if (animals::fact(info->id, g_cardFact, f, sizeof f)) {
    setFont(c);
    c.setTextDatum(top_center);
    c.setTextColor(kInk);
    wrapText(c, f, kW - 24, kW / 2, py + ph + 32, true);
    c.setTextDatum(top_left);
  }
  c.fillRect(0, kH - kNavH, kW, kNavH, kBar);
  c.drawFastHLine(0, kH - kNavH, kW, kInk);
  const bool many = animals::factCount(info->id) > 1;
  if (many) button(c, 10, kCardBtnY, 104, 28, "NEXT FACT");
  if (animals::hasCall(info->id)) button(c, 126, kCardBtnY, 104, 28, "HEAR IT");
  else if (animals::isExtinct(info->id)) label2(c, "NOBODY KNOWS HOW IT SOUNDED", 178, kCardBtnY + 2, 100);
  else label2(c, "NO SOUND FOR THIS ANIMAL YET", 178, kCardBtnY + 2, 100);
  (void)v;
}
}  // namespace

void albumReset() {
  g_card = -1;
  g_lockedTap = -1;
  g_albumPage = 0;
  // Open on the page that holds a newly unlocked card.
  const char* fresh = pets::albumNewSpecies();
  for (int i = 0; fresh[0] && i < packs::count(); ++i)
    if (strcmp(packs::info(i)->id, fresh) == 0) g_albumPage = i / kAlbumPerPage;
}

void drawAlbum(M5Canvas& c, const View& v) {
  if (g_card >= 0 && g_card < packs::count()) { drawCard(c, v, (uint8_t)g_card); return; }
  c.fillScreen(lgfx::color565(0xFF, 0xF1, 0xD6));
  const int n = packs::count();
  int found = 0;
  for (int i = 0; i < n; ++i) found += pets::albumFind(packs::info(i)->id) != nullptr;
  char title[40];
  snprintf(title, sizeof title, "ALBUM  %d OF %d", found, n);
  header(c, title);
  const char* fresh = pets::albumNewSpecies();
  const int pages = albumPages();
  if (g_albumPage >= pages) g_albumPage = 0;
  const int first = g_albumPage * kAlbumPerPage;
  for (int i = first; i < n && i < first + kAlbumPerPage; ++i) {
    const packs::PackInfo* info = packs::info(i);
    const bool open = pets::albumFind(info->id) != nullptr;
    int x, y;
    tileRect(i - first, x, y);
    c.fillRect(x + 2, y + 2, kTileW - 4, kTileH - 4, open ? kWhite : lgfx::color565(0xD8, 0xD2, 0xC4));
    c.drawRect(x + 2, y + 2, kTileW - 4, kTileH - 4, kInk);
    c.setClipRect(x + 3, y + 3, kTileW - 6, kTileH - 6);
    if (open) packs::drawPetPreview(c, info->id, 0, 0, x + 26, y + kTileH / 2 + 2, 3);
    else drawSilhouette(c, info->id, x + 26, y + kTileH / 2 + 2, 3, lgfx::color565(0x5A, 0x52, 0x66));
    c.clearClipRect();
    char nm[40];
    if (open) speciesUpper((uint8_t)i, nm, sizeof nm);
    else snprintf(nm, sizeof nm, "???");
    // Long names take two short lines, in the plain font if bold won't fit.
    setFont(c, true);
    const int room = kTileW - 56;
    if (c.textWidth(nm) <= room) {
      label(c, nm, x + 50, y + 20, top_left, true);
    } else {
      char* sp = strchr(nm, ' ');
      if (sp) *sp = 0;
      const char* two = sp ? sp + 1 : "";
      // One long word (VELOCIRAPTOR): break it with a hyphen where it fits.
      setFont(c);
      if (!sp && c.textWidth(nm) > room) {
        // Prefer a syllable break (vowel | consonant vowel): VELOCI-RAPTOR.
        auto vowel = [](char ch) { return strchr("AEIOUY", ch) != nullptr; };
        char head[24];
        const size_t len = strlen(nm);
        size_t cut = 0;
        for (size_t k = len - 2; k >= 2 && !cut; --k) {
          if (!vowel(nm[k - 1]) || vowel(nm[k]) || !vowel(nm[k + 1])) continue;
          snprintf(head, sizeof head, "%.*s-", (int)k, nm);
          if (c.textWidth(head) <= room && c.textWidth(nm + k) <= room) cut = k;
        }
        if (!cut) {
          for (cut = len - 1; cut > 2; --cut) {
            snprintf(head, sizeof head, "%.*s-", (int)cut, nm);
            if (c.textWidth(head) <= room) break;
          }
        }
        snprintf(head, sizeof head, "%.*s-", (int)cut, nm);
        label(c, head, x + 50, y + 13, top_left, false);
        label(c, nm + cut, x + 50, y + 25, top_left, false);
      } else {
        setFont(c, true);
        const bool bold = c.textWidth(nm) <= room && c.textWidth(two) <= room;
        label(c, nm, x + 50, y + (sp ? 13 : 20), top_left, bold);
        if (sp) label(c, two, x + 50, y + 25, top_left, bold);
      }
    }
    if (open && fresh[0] && strcmp(fresh, info->id) == 0)
      pixel_art::drawItem(c, Item::Star, x + kTileW - 12, y + kTileH - 14, 1);
  }
  c.fillRect(0, kH - kNavH, kW, kNavH, kBar);
  c.drawFastHLine(0, kH - kNavH, kW, kInk);
  const bool hint = g_lockedTap >= 0 && v.now - g_lockedTapMs < 4000;
  // More cards than fit: page arrows at the ends of the bar.
  const bool paged = pages > 1;
  if (paged) {
    button(c, 6, kH - kNavH + 8, kPageBtnW, 28, "<", false, g_albumPage > 0);
    button(c, kW - 6 - kPageBtnW, kH - kNavH + 8, kPageBtnW, 28, ">", false, g_albumPage < pages - 1);
  }
  label2(c, hint ? "GROW UP A PET THAT LOOKS LIKE THIS TO UNLOCK ITS CARD."
                 : found ? "TAP A CARD TO SEE THE REAL ANIMAL" : "GROW UP A PET TO UNLOCK ITS CARD.",
         kW / 2, kH - kNavH + 10, paged ? kW - 20 - 2 * kPageBtnW : kW - 16);
}

Command touchAlbum(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (g_card >= 0) {
    if (headerBackHit(x, y)) { g_card = -1; return {}; }
    const char* id = packs::info((uint8_t)g_card)->id;
    if (inside(x, y, 10, kCardBtnY, 104, 28) && animals::factCount(id) > 1) { ++g_cardFact; return {}; }
    if (inside(x, y, 126, kCardBtnY, 104, 28) && animals::hasCall(id)) return {Cmd::AlbumCall, g_card};
    return {};
  }
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {}; }
  const int pages = albumPages();
  if (pages > 1 && y >= kH - kNavH) {
    if (inside(x, y, 6, kH - kNavH + 8, kPageBtnW, 28) && g_albumPage > 0) --g_albumPage;
    else if (inside(x, y, kW - 6 - kPageBtnW, kH - kNavH + 8, kPageBtnW, 28) && g_albumPage < pages - 1) ++g_albumPage;
    g_lockedTap = -1;
    return {};
  }
  const int first = g_albumPage * kAlbumPerPage;
  for (int i = first; i < packs::count() && i < first + kAlbumPerPage; ++i) {
    int tx, ty;
    tileRect(i - first, tx, ty);
    if (!inside(x, y, tx, ty, kTileW, kTileH)) continue;
    if (pets::albumFind(packs::info(i)->id)) {
      g_card = i;
      g_cardFact = v.now / 1000;
      g_lockedTap = -1;
      return {Cmd::AlbumOpen, i};
    }
    g_lockedTap = i;
    g_lockedTapMs = v.now;
    return {};
  }
  return {};
}

// ── Adopt ─────────────────────────────────────────────────────────────────
void adoptReset(uint32_t seed) {
  g_choiceCount = pets::eggChoices(hash32(seed ^ 0x51ed27u), g_choices);
  g_adoptOpenedMs = seed;
}

void drawAdopt(M5Canvas& c, const View& v) {
  pixel_art::drawScene(c, "meadow", pixel_art::Tint::Day);
  header(c, "PICK AN EGG");
  for (int i = 0; i < g_choiceCount; ++i) {
    const int x = 40 + i * 80;
    // A gentle wobble, out of step between the eggs.
    const uint32_t t = v.now + i * 700;
    const int dx = (t % 2600) < 300 ? (((t / 100) % 2) ? 1 : -1) : 0;
    drawEggAt(c, g_choices[i], x + dx, 200, 4, 0, v.now, false);
  }
  messageStrip(c, kStripY, "TAP AN EGG TO TAKE IT HOME");
  c.fillRect(0, kH - kNavH, kW, kNavH, kBar);
  c.drawFastHLine(0, kH - kNavH, kW, kInk);
  label2(c, "EACH EGG'S PATTERN IS A HINT!", kW / 2, kH - kNavH + 16, kW - 16);
}

Command touchAdopt(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {}; }
  for (int i = 0; i < g_choiceCount; ++i) {
    const int ex = 40 + i * 80;
    if (inside(x, y, ex - 38, 120, 76, 90)) {
      goTo(Screen::Home, v.now);
      return {Cmd::Adopt, i};
    }
  }
  return {};
}

}  // namespace pixel_app
