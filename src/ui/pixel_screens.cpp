// Secondary portrait screens: the treat-catch game, settings, pet picker
// and travel (scene) picker.
#include "pixel_internal.h"
#include "../pets.h"
#include "../parent_pin_logic.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;
using packs::PetState;

namespace {
constexpr int kW = 240, kH = 320;

char* upper(char* s) { for (char* p = s; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32; return s; }

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = top_left, bool bold = false,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

// ── Treat catch ───────────────────────────────────────────────────────────
constexpr uint32_t kGameMs = 30000, kCountdownMs = 1500;
constexpr int kGameFeet = 300;

struct Drop { float x, y, vy; Item it; bool alive; };
struct Game {
  uint32_t start = 0, last = 0, nextSpawn = 0, reactUntil = 0;
  float    petX = kW / 2, targetX = kW / 2;
  int      score = 0;
  bool     sad = false, over = false, reported = false;
  Drop     drops[10];
} g;

const Item kGood[] = {Item::Apple, Item::Berries, Item::Fish, Item::Meat, Item::Coin, Item::Star};

uint32_t rnd(uint32_t& s) { s = s * 1664525u + 1013904223u; return s >> 8; }
uint32_t g_seed = 1;

bool gameRunning(uint32_t now) { return !g.over && now - g.start >= kCountdownMs; }

void stepGame(uint32_t now) {
  float dt = g.last ? (now - g.last) / 1000.0f : 0;
  if (dt > 0.1f) dt = 0.1f;
  g.last = now;
  if (g.over || !gameRunning(now)) return;
  if (now - g.start >= kGameMs + kCountdownMs) { g.over = true; return; }

  const float d = g.targetX - g.petX;
  const float step = 260.0f * dt;
  g.petX += fabsf(d) < step ? d : (d > 0 ? step : -step);

  const float elapsed = (now - g.start - kCountdownMs) / (float)kGameMs;
  if ((int32_t)(now - g.nextSpawn) >= 0) {
    for (auto& dr : g.drops) if (!dr.alive) {
      const bool bad = rnd(g_seed) % 100 < 22;
      dr = Drop{(float)(20 + rnd(g_seed) % (kW - 40)), 40.0f, 70.0f + elapsed * 110 + rnd(g_seed) % 40,
                bad ? Item::Poop : kGood[rnd(g_seed) % 6], true};
      break;
    }
    g.nextSpawn = now + (uint32_t)(800 - elapsed * 420);
  }
  for (auto& dr : g.drops) {
    if (!dr.alive) continue;
    dr.y += dr.vy * dt;
    const float catchY = kGameFeet - 70;
    if (dr.y >= catchY && dr.y < catchY + 24 && fabsf(dr.x - g.petX) < 36) {
      dr.alive = false;
      if (dr.it == Item::Poop) {
        g.score = g.score > 0 ? g.score - 1 : 0;
        g.sad = true;
        burst(Item::Drop, (int)dr.x, (int)dr.y, 5, now);
      } else {
        g.score++;
        g.sad = false;
        burst(Item::Sparkle, (int)dr.x, (int)dr.y, 4, now);
        spawn(Item::Heart, (int)g.petX, kGameFeet - 140, 0, -60, now, 700);
      }
      g.reactUntil = now + 450;
    } else if (dr.y > kH + 10) {
      dr.alive = false;
    }
  }
}

int stars(int score) { return score >= 18 ? 3 : score >= 10 ? 2 : score >= 4 ? 1 : 0; }

// ── Settings ──────────────────────────────────────────────────────────────
constexpr int kVolSteps = 5;
int volStep(uint8_t v) { return (v * kVolSteps + 127) / 255; }

struct Row { int y; };
constexpr int kRowSound = 40, kRowBright = 92, kRowParent = 144, kRowWifi = 222;

void stepper(M5Canvas& c, int y, const char* name, int val, int max) {
  label(c, name, 12, y + 2, top_left, true);
  button(c, 12, y + 16, 30, 26, "-", false, val > 0);
  button(c, kW - 44, y + 16, 30, 26, "+", false, val < max);
  const int x0 = 52, w = kW - 52 - 54;
  const int seg = (w - (max - 1) * 3) / max;
  for (int i = 0; i < max; ++i)
    c.fillRect(x0 + i * (seg + 3), y + 20, seg, 18, i < val ? kHeart : kTrack);
}

uint32_t g_pressFlashMs = 0;
int      g_pressFlashId = -1;

// ── Parent PIN pad ────────────────────────────────────────────────────────
// Opens over Setup when a locked control is tapped (PARENT PAGE on, WIFI
// SET UP / RETRY). Four digits send Cmd::PinTry; pinResult() closes it or
// shakes it.
struct Pad {
  bool     open = false;
  Cmd      pending = Cmd::None;
  char     digits[parent_pin::kLen + 1] = "";
  uint8_t  n = 0;
  uint32_t shakeUntil = 0;
} g_pad;

constexpr int kPadKeyW = 64, kPadKeyH = 42, kPadGap = 8;
constexpr int kPadX = (kW - 3 * kPadKeyW - 2 * kPadGap) / 2, kPadY = 118, kPadStepY = kPadKeyH + kPadGap;
// Key under (x, y): 0-9, 10 = DEL, -1 = none.
int padKeyAt(int x, int y) {
  for (int r = 0; r < 4; ++r)
    for (int col = 0; col < 3; ++col) {
      if (!inside(x, y, kPadX + col * (kPadKeyW + kPadGap), kPadY + r * kPadStepY, kPadKeyW, kPadKeyH)) continue;
      if (r < 3) return r * 3 + col + 1;
      return col == 0 ? 10 : col == 1 ? 0 : -1;
    }
  return -1;
}

void padOpen(Cmd pending) {
  g_pad = Pad();
  g_pad.open = true;
  g_pad.pending = pending;
}

void drawPad(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  header(c, "PARENT PIN");
  const bool waiting = v.pinWaitSec > 0;
  if (waiting) {
    uint32_t amount = 0;
    const char* unit = parent_pin::waitUnit(v.pinWaitSec, amount);
    char s[40];
    snprintf(s, sizeof s, "WAIT %lu %s", (unsigned long)amount, unit);
    label(c, "TOO MANY WRONG TRIES", kW / 2, 44, middle_center, true, kHeart);
    label(c, s, kW / 2, 60, middle_center);
  } else {
    label(c, "FOR GROWN-UPS ONLY", kW / 2, 44, middle_center, true);
    label(c, "TYPE THE 4-DIGIT PIN", kW / 2, 60, middle_center);
  }
  const bool shaking = (int32_t)(g_pad.shakeUntil - v.now) > 0;
  const int dx = shaking ? ((v.now / 40) % 2 ? 4 : -4) : 0;
  const int box = 30, gap = 10, x0 = (kW - parent_pin::kLen * box - (parent_pin::kLen - 1) * gap) / 2 + dx;
  for (int i = 0; i < parent_pin::kLen; ++i) {
    const int bx = x0 + i * (box + gap), by = 74;
    c.fillRect(bx, by, box, box, kWhite);
    c.drawRect(bx, by, box, box, shaking ? kHeart : kInk);
    if (i < g_pad.n) c.fillCircle(bx + box / 2, by + box / 2, 6, kInk);
  }
  for (int r = 0; r < 4; ++r)
    for (int col = 0; col < 3; ++col) {
      const int kx = kPadX + col * (kPadKeyW + kPadGap), ky = kPadY + r * kPadStepY;
      char k[4];
      if (r < 3)        snprintf(k, sizeof k, "%d", r * 3 + col + 1);
      else if (col == 0) snprintf(k, sizeof k, "DEL");
      else if (col == 1) snprintf(k, sizeof k, "0");
      else continue;
      button(c, kx, ky, kPadKeyW, kPadKeyH, k, false, !waiting);
    }
}

Command touchPad(const View& v, int x, int y) {
  if (headerBackHit(x, y)) { g_pad.open = false; return {}; }
  if (v.pinWaitSec > 0) return {};
  const int k = padKeyAt(x, y);
  if (k == 10) { if (g_pad.n) g_pad.digits[--g_pad.n] = '\0'; return {}; }
  if (k < 0 || g_pad.n >= parent_pin::kLen) return {};
  g_pad.digits[g_pad.n++] = (char)('0' + k);
  g_pad.digits[g_pad.n] = '\0';
  if (g_pad.n < parent_pin::kLen) return {};
  return {Cmd::PinTry, atoi(g_pad.digits), (int)g_pad.pending};
}

}  // namespace

void pinResult(bool ok, uint32_t now) {
  if (ok) { g_pad.open = false; return; }
  g_pad.n = 0;
  g_pad.digits[0] = '\0';
  g_pad.shakeUntil = now + 400;
}

// ── Game ──────────────────────────────────────────────────────────────────
void gameReset(uint32_t now) {
  g = Game();
  g.start = now;
  g.nextSpawn = now + kCountdownMs;
  g_seed = now | 1;
}

void drawGame(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  stepGame(now);
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);

  for (auto& dr : g.drops) if (dr.alive) pixel_art::drawItem(c, dr.it, (int)dr.x, (int)dr.y, 2);

  PetState st = PetState::Idle;
  bool flip = false;
  const bool moving = fabsf(g.targetX - g.petX) > 2;
  if ((int32_t)(g.reactUntil - now) > 0) st = g.sad ? PetState::Sad : PetState::Happy;
  else if (moving) { st = PetState::Walk; flip = g.targetX < g.petX; }
  if (g.over) st = stars(g.score) ? PetState::Happy : PetState::Sad;
  drawPetAt(c, (int)g.petX, kGameFeet, st, now, 2, flip);
  drawParticles(c, now);

  // Top bar: score and time left.
  c.fillRect(0, 0, kW, 24, kBar);
  c.drawFastHLine(0, 24, kW, kInk);
  icon(c, Icon::Back, 8, 8, kInk, 1);
  char s[24];
  snprintf(s, sizeof s, "SCORE %d", g.score);
  label(c, s, kW / 2, 13, middle_center, true);
  const uint32_t played = now - g.start > kCountdownMs ? now - g.start - kCountdownMs : 0;
  const int left = played >= kGameMs ? 0 : (int)((kGameMs - played + 999) / 1000);
  snprintf(s, sizeof s, "%d", left);
  label(c, s, kW - 10, 13, middle_right, true, left <= 5 && (now / 250) % 2 ? kHeart : kInk);

  if (now - g.start < kCountdownMs) {
    const int n = 3 - (int)((now - g.start) * 3 / kCountdownMs);
    snprintf(s, sizeof s, "%d", n);
    c.setTextSize(4);
    setFont(c, true);
    c.setTextSize(5);
    c.setTextDatum(middle_center);
    c.setTextColor(kInk);
    c.drawString(s, kW / 2 + 3, 133);
    c.setTextColor(kWhite);
    c.drawString(s, kW / 2, 130);
    c.setTextSize(1);
    label(c, "CATCH THE TREATS!", kW / 2, 176, middle_center, true, kWhite);
    label(c, "DODGE THE POOP!", kW / 2, 192, middle_center, true, kWhite);
  }

  if (g.over) {
    const int y = 80;
    c.fillRect(20, y, kW - 40, 150, kBar);
    c.drawRect(20, y, kW - 40, 150, kInk);
    label(c, "TIME'S UP!", kW / 2, y + 16, middle_center, true);
    snprintf(s, sizeof s, "SCORE %d", g.score);
    label(c, s, kW / 2, y + 34, middle_center, true);
    const int st3 = stars(g.score);
    for (int i = 0; i < 3; ++i) {
      const bool on = i < st3 && now - g.start > kGameMs + kCountdownMs + 300 * (i + 1);
      pixel_art::drawItem(c, on ? Item::Star : Item::Coin, kW / 2 - 40 + i * 40, y + 66, 2);
      if (!on) c.fillRect(kW / 2 - 52 + i * 40, y + 54, 24, 24, kBar);
      if (!on) c.drawRect(kW / 2 - 50 + i * 40, y + 56, 20, 20, kTileDim);
    }
    button(c, kW / 2 - 50, y + 100, 100, 32, "OK");
  }
}

Command touchGame(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed) {
  (void)c;
  Command out;
  if (wasPressed && headerBackHit(x, y) && !g.over) {
    g.over = true;
    g.score = 0;
    goTo(Screen::Home, v.now);
    out.cmd = Cmd::GameEnd;
    out.arg = -1;            // abandoned: no reward
    return out;
  }
  if (g.over) {
    if (wasPressed && inside(x, y, kW / 2 - 50, 180, 100, 32) && !g.reported) {
      g.reported = true;
      goTo(Screen::Home, v.now);
      out.cmd = Cmd::GameEnd;
      out.arg = g.score;
    }
    return out;
  }
  if (pressed && y > 30) g.targetX = x < 30 ? 30 : x > kW - 30 ? kW - 30 : x;
  return out;
}

// ── Settings ──────────────────────────────────────────────────────────────
void drawSettings(M5Canvas& c, const View& v) {
  if (g_pad.open) { drawPad(c, v); return; }
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  header(c, "SETUP");
  stepper(c, kRowSound, "SOUND", volStep(v.volume), kVolSteps);
  stepper(c, kRowBright, "SCREEN", v.brightness + 1, 4);

  label(c, "PARENT PAGE", 12, kRowParent + 2, top_left, true);
  const bool on = v.parentState == 1 || v.parentState == 2;
  button(c, kW - 76, kRowParent - 2, 62, 24, on ? "ON" : "OFF", on);
  char s[64];
  switch (v.parentState) {
    case 1: snprintf(s, sizeof s, "CONNECTING..."); break;
    case 2: snprintf(s, sizeof s, "OPEN %s", v.parentIp && v.parentIp[0] ? v.parentIp : "..."); break;
    case 3: snprintf(s, sizeof s, "NO WIFI. SET IT UP BELOW"); break;
    default: snprintf(s, sizeof s, "FOR GROWN-UPS: LIMITS, PETS"); break;
  }
  label(c, s, 12, kRowParent + 30);
  if (v.parentState == 2 && v.hostName) {
    snprintf(s, sizeof s, "OR %s.LOCAL", v.hostName);
    label(c, upper(s), 12, kRowParent + 44);
  }

  c.drawFastHLine(10, kRowWifi - 12, kW - 20, kBarLine);
  label(c, "WIFI", 12, kRowWifi + 2, top_left, true);
  switch (v.wifiState) {
    case 0:
      button(c, kW - 96, kRowWifi - 2, 82, 24, "SET UP");
      label(c, "CONNECT THE PET TO WIFI", 12, kRowWifi + 30);
      break;
    case 1: case 2:
      button(c, kW - 96, kRowWifi - 2, 82, 24, "CANCEL");
      label(c, "ON A PHONE, JOIN WIFI:", 12, kRowWifi + 30);
      snprintf(s, sizeof s, "%s", v.apName ? v.apName : "");
      label(c, upper(s), 12, kRowWifi + 46, top_left, true, kHeart);
      break;
    case 3:
      label(c, "CONNECTING...", 12, kRowWifi + 30);
      break;
    case 4:
      button(c, kW - 96, kRowWifi - 2, 82, 24, "DONE");
      label(c, "CONNECTED!", 12, kRowWifi + 30, top_left, true, lgfx::color565(40, 150, 60));
      break;
    default:
      button(c, kW - 96, kRowWifi - 2, 82, 24, "RETRY");
      label(c, "THAT DIDN'T WORK", 12, kRowWifi + 30, top_left, true, kHeart);
      break;
  }
  button(c, 12, 284, kW - 24, 28, "MY PETS");
  if ((int32_t)(g_pressFlashMs - v.now) > 0 && g_pressFlashId >= 0) {
    // Flash the stepper button that was just pressed.
    const int ry = g_pressFlashId / 2 == 0 ? kRowSound : kRowBright;
    const int bx = g_pressFlashId % 2 == 0 ? 12 : kW - 44;
    button(c, bx, ry + 16, 30, 26, g_pressFlashId % 2 ? "+" : "-", true);
  }
}

Command touchSettings(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  if (g_pad.open) return touchPad(v, x, y);
  if (headerBackHit(x, y)) {
    if (v.wifiState == 1 || v.wifiState == 2) out.cmd = Cmd::WifiCancel;
    goTo(Screen::Home, v.now);
    return out;
  }
  auto flash = [&](int id) { g_pressFlashId = id; g_pressFlashMs = v.now + 150; };
  if (inside(x, y, 12, 284, kW - 24, 28)) { denReset(); goTo(Screen::Pets, v.now); return out; }
  const int vs = volStep(v.volume);
  if (inside(x, y, 12, kRowSound + 16, 30, 26) && vs > 0)          { flash(0); return {Cmd::SetVolume, (vs - 1) * 255 / kVolSteps}; }
  if (inside(x, y, kW - 44, kRowSound + 16, 30, 26) && vs < kVolSteps) { flash(1); return {Cmd::SetVolume, (vs + 1) * 255 / kVolSteps}; }
  if (inside(x, y, 12, kRowBright + 16, 30, 26) && v.brightness > 0) { flash(2); return {Cmd::SetBrightness, v.brightness - 1}; }
  if (inside(x, y, kW - 44, kRowBright + 16, 30, 26) && v.brightness < 3) { flash(3); return {Cmd::SetBrightness, v.brightness + 1}; }
  if (inside(x, y, kW - 76, kRowParent - 2, 62, 24)) {
    out.cmd = (v.parentState == 1 || v.parentState == 2) ? Cmd::ParentOff : Cmd::ParentOn;
    if (out.cmd == Cmd::ParentOn && v.pinLocked) { padOpen(out.cmd); return {}; }
    return out;
  }
  if (inside(x, y, kW - 96, kRowWifi - 2, 82, 24)) {
    if (v.wifiState == 1 || v.wifiState == 2 || v.wifiState == 4) out.cmd = Cmd::WifiCancel;
    else if (v.wifiState != 3) out.cmd = Cmd::WifiStart;
    if (out.cmd == Cmd::WifiStart && v.pinLocked) { padOpen(out.cmd); return {}; }
  }
  return out;
}

// ── Pet picker ────────────────────────────────────────────────────────────
void drawPets(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  header(c, "CHOOSE A PET");
  const int n = packs::count();
  const int cols = 2, cw = 112, ch = 72;
  for (int i = 0; i < n && i < 8; ++i) {
    const int x = 8 + (i % cols) * (cw + 0), y = 30 + (i / cols) * (ch + 0);
    const packs::PackInfo* inf = packs::info(i);
    const bool active = inf && v.petId && strcmp(inf->id, v.petId) == 0;
    c.fillRect(x + 2, y + 2, cw - 4, ch - 4, active ? lgfx::color565(255, 236, 170) : kWhite);
    c.drawRect(x + 2, y + 2, cw - 4, ch - 4, active ? kHeart : kInk);
    if (active) c.drawRect(x + 3, y + 3, cw - 6, ch - 6, kHeart);
    char name[33];
    snprintf(name, sizeof name, "%s", inf ? inf->name : "?");
    label(c, upper(name), x + cw / 2, y + ch - 12, middle_center);
    if (active) drawPetAt(c, x + cw / 2, y + ch - 20, PetState::Happy, v.now, 1);
    else        packs::drawPreview(c, i, x + cw / 2, y + ch - 20 - 30, 1);
  }
}

Command touchPets(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (headerBackHit(x, y)) { goTo(Screen::Settings, v.now); return {}; }
  const int cols = 2, cw = 112, ch = 72;
  if (x < 8 || y < 30) return {};
  const int i = ((y - 30) / ch) * cols + (x - 8) / cw;
  if ((x - 8) / cw >= cols || i >= packs::count()) return {};
  return {Cmd::ChoosePet, i};
}

// ── Travel ────────────────────────────────────────────────────────────────
namespace {
constexpr int kTravelPerPage = 6;
constexpr int kTravelBtnY = 262, kTravelBtnW = 40;
int g_travelPage = 0;
int travelPages() { return (pixel_art::sceneCount() + kTravelPerPage - 1) / kTravelPerPage; }
}  // namespace

void drawTravel(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(0xE4, 0xEE, 0xFF));
  header(c, "WHERE TO?");
  const int n = pixel_art::sceneCount();
  const char* cur = sceneFor(v);
  const int pages = travelPages();
  if (g_travelPage >= pages) g_travelPage = 0;
  const int first = g_travelPage * kTravelPerPage;
  for (int i = first; i < n && i < first + kTravelPerPage; ++i) {
    const int k = i - first;
    const int x = 12 + (k % 3) * 74, y = 34 + (k / 3) * 112;
    const bool here = strcmp(pixel_art::sceneId(i), cur) == 0;
    c.fillRect(x + 2, y + 2, 64, 84, kInk);
    pixel_art::drawSceneThumb(c, pixel_art::sceneId(i), x - 2, y - 2, 4);
    c.drawRect(x - 3, y - 3, 62, 82, here ? kHeart : kInk);
    if (here) c.drawRect(x - 4, y - 4, 64, 84, kHeart);
    label(c, pixel_art::sceneName(i), x + 28, y + 90, top_center, here);
    if (strcmp(pixel_art::sceneId(i), pixel_art::homeSceneFor(v.petId)) == 0)
      icon(c, Icon::Heart, x + 44, y + 1, kHeart, 1);
  }
  if (pages > 1) {
    button(c, 8, kTravelBtnY, kTravelBtnW, 28, "<", false, g_travelPage > 0);
    button(c, kW - 8 - kTravelBtnW, kTravelBtnY, kTravelBtnW, 28, ">", false, g_travelPage < pages - 1);
    char pg[16];
    snprintf(pg, sizeof pg, "%d OF %d", g_travelPage + 1, pages);
    label(c, pg, kW / 2, kTravelBtnY + 14, middle_center);
  }
  label(c, "THE HEART IS YOUR PET'S HOME", kW / 2, kH - 16, middle_center);
}

Command touchTravel(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {}; }
  const int pages = travelPages();
  if (pages > 1 && y >= kTravelBtnY && y < kTravelBtnY + 28) {
    if (inside(x, y, 8, kTravelBtnY, kTravelBtnW, 28) && g_travelPage > 0) --g_travelPage;
    else if (inside(x, y, kW - 8 - kTravelBtnW, kTravelBtnY, kTravelBtnW, 28) && g_travelPage < pages - 1) ++g_travelPage;
    return {};
  }
  const int first = g_travelPage * kTravelPerPage;
  for (int i = first; i < pixel_art::sceneCount() && i < first + kTravelPerPage; ++i) {
    const int k = i - first;
    const int sx = 12 + (k % 3) * 74, sy = 34 + (k / 3) * 112;
    if (inside(x, y, sx - 4, sy - 4, 66, 104)) {
      goTo(Screen::Home, v.now);
      return {Cmd::ChooseScene, i};
    }
  }
  return {};
}

// ── Boot splash ───────────────────────────────────────────────────────────
void drawSplash(M5Canvas& c, uint32_t e, float progress, const char* status) {
  auto clamp01 = [](float t) { return t < 0 ? 0.0f : t > 1 ? 1.0f : t; };
  auto easeOut = [&](float t) { t = clamp01(t); return 1 - (1 - t) * (1 - t); };
  const uint32_t now = e;
  pixel_art::drawScene(c, pixel_art::homeSceneFor(packs::activeId()), pixel_art::Tint::Day);

  // Wordmark drops in with a little bounce.
  const float d = clamp01(e / 650.0f);
  const float bounce = d < 1 ? (1 - d) * (1 - d) * -140 + sinf(d * 3.14159f) * 8 : 0;
  const int wy = 34 + (int)bounce;
  setFont(c, true);
  c.setTextDatum(top_center);
  c.setTextSize(3);
  const char* lines[2] = {"PIXEL", "PETS"};
  for (int l = 0; l < 2; ++l) {
    const int y = wy + l * 34;
    for (int dx = -3; dx <= 3; dx += 3)
      for (int dy = -3; dy <= 3; dy += 3) {
        c.setTextColor(kInk);
        c.drawString(lines[l], kW / 2 + dx, y + dy);
      }
    c.setTextColor(kInk);
    c.drawString(lines[l], kW / 2 + 2, y + 5);
    c.setTextColor(l == 0 ? kWhite : kHeart);
    c.drawString(lines[l], kW / 2, y);
  }
  c.setTextSize(1);
  c.setTextDatum(top_left);

  // Twinkling sparkles around the wordmark.
  static const int8_t sp[6][2] = {{-96, 4}, {92, 10}, {-84, 58}, {98, 62}, {-104, 32}, {100, 36}};
  for (int i = 0; i < 6; ++i) {
    if (e < 500 + i * 120) continue;
    if (((e / 260) + i) % 3 == 0) continue;
    pixel_art::drawItem(c, i % 2 ? Item::Sparkle : Item::Star, kW / 2 + sp[i][0], wy + 20 + sp[i][1], 1);
  }

  // The pet walks on, then hops and sends up hearts.
  constexpr int kFeetY = 250;
  // Only a hatched pet walks on (an egg keeps its species a surprise), at
  // its own size for its stage.
  const pets::Pet* out = pets::active();
  const bool hatched = out && out->g.stage != growth::Stage::Egg;
  const int sq = hatched ? pets::homeScaleQ(*out) : 8;
  if (out && !hatched && e >= 500) {
    // Not hatched yet: its egg wobbles in its nest.
    drawEggWobbling(c, out->species, kW / 2, kFeetY, 6, out->g.warmth, now);
  }
  if (packs::hasActivePet() && hatched) {
    const uint32_t walkStart = 500, walkMs = 1300;
    if (e < walkStart + walkMs) {
      const float t = e < walkStart ? 0 : (e - walkStart) / (float)walkMs;
      const int x = -50 + (int)((kW / 2 + 50) * easeOut(t));
      drawPetAtQ(c, x, kFeetY, PetState::Walk, now, sq, false);
    } else {
      const uint32_t t = e - walkStart - walkMs;
      const int hop = t < 1200 ? (int)(fabsf(sinf(t / 150.0f)) * 14) : 0;
      drawPetAtQ(c, kW / 2, kFeetY - hop, PetState::Happy, now, sq, false);
      for (int i = 0; i < 4; ++i) {
        const uint32_t age = (t + i * 400) % 1600;
        if (t < (uint32_t)i * 400) continue;
        const int hx = kW / 2 + (i % 2 ? 46 : -46) + (int)(sinf(age / 200.0f + i) * 6);
        pixel_art::drawItem(c, Item::Heart, hx, kFeetY - 120 - (int)(age / 25), 1);
      }
    }
  }

  // Loading hearts and a status line in the bottom strip.
  c.fillRect(0, kH - 48, kW, 48, kBar);
  c.drawFastHLine(0, kH - 48, kW, kInk);
  const int n = 10, filled = (int)(clamp01(progress) * n + 0.5f);
  for (int i = 0; i < n; ++i) {
    const int x = kW / 2 - n * 11 + i * 22 + 6;
    const bool on = i < filled;
    const int pop = on && i == filled - 1 && (e / 120) % 2 ? -1 : 0;
    icon(c, Icon::Heart, x, kH - 40 + pop, on ? kHeart : kTileDim, 2);
  }
  if (status && status[0]) label(c, status, kW / 2, kH - 10, middle_center, true);
}

}  // namespace pixel_app
