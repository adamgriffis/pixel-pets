// Friends, camera + gallery, and timer screens, plus the timer alarm.
#include "pixel_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;
using packs::PetState;

namespace {
constexpr int kW = 240, kH = 320;
const uint16_t kPaper = lgfx::color565(0xE4, 0xEE, 0xFF);

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = top_left, bool bold = false,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

// Friends item kinds (net.h FriendsItemKind) → icon + word.
Item kindItem(uint8_t k) {
  switch (k) {
    case 2: return Item::Gift;
    case 3: return Item::Heart;
    case 4: return Item::Apple;
    case 5: return Item::Ball;
    default: return Item::Star;
  }
}
const char* kindWord(uint8_t k) {
  switch (k) {
    case 2: return "GIFT";
    case 3: return "LOVE";
    case 4: return "SNACK";
    case 5: return "GAME";
    default: return "";
  }
}

// ── Friends ───────────────────────────────────────────────────────────────
constexpr uint8_t kFsSending = 3, kFsNoFriend = 5, kFsRendezvous = 6;
struct Flight { uint32_t start; uint8_t kind; bool out; };
Flight   g_flights[8] = {};
uint8_t  g_lastGot = 0;
uint32_t g_tapFlashMs = 0;
int      g_tapFlashBtn = -1;

void addFlight(uint8_t kind, bool out, uint32_t now) {
  Flight* f = &g_flights[0];
  for (auto& fl : g_flights) if (now - fl.start > 1200) { f = &fl; break; }
  *f = Flight{now, kind, out};
}

const uint8_t kSendKinds[4] = {2, 3, 4, 5};
void sendRect(int i, int& x, int& y, int& w, int& h) {
  w = 104; h = 62;
  x = 12 + (i % 2) * 112;
  y = 186 + (i / 2) * 66;
}

// ── Gallery ───────────────────────────────────────────────────────────────
int  g_viewing = -1;        // photo shown full screen, -1 = grid
bool g_confirmDelete = false;

void thumbRect(int i, int& x, int& y) {
  x = 16 + (i % 3) * 72;
  y = 36 + (i / 3) * 104;
}

// ── Timer ─────────────────────────────────────────────────────────────────
const uint16_t kPresetSec[6] = {60, 180, 300, 600, 900, 1800};
const char* const kPresetLabel[6] = {"1 MIN", "3 MIN", "5 MIN", "10 MIN", "15 MIN", "30 MIN"};
void presetRect(int i, int& x, int& y) { x = 14 + (i % 2) * 110; y = 132 + (i / 2) * 50; }

void fmtTime(char* out, size_t n, uint32_t ms) {
  const uint32_t s = (ms + 999) / 1000;
  snprintf(out, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}
}  // namespace

void bigText(M5Canvas& c, const char* s, int x, int y, int size, uint16_t col) {
  setFont(c, true);
  c.setTextSize(size);
  c.setTextDatum(middle_center);
  c.setTextColor(kInk);
  c.drawString(s, x + size, y + size);
  c.setTextColor(col);
  c.drawString(s, x, y);
  c.setTextSize(1);
}

// ── Friends ───────────────────────────────────────────────────────────────
void drawFriends(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  pixel_art::drawScene(c, "playground", pixel_art::Tint::Day);
  header(c, "FRIENDS");

  if (v.friendsState == kFsRendezvous || (!v.friendsOpen && v.friendsState != kFsNoFriend)) {
    // My pet on the left, a mystery friend on the right.
    drawPetAt(c, 70, 200, v.friendsMeReady ? PetState::Happy : PetState::Idle, now, 1);
    const int bob = (int)(sinf(now / 300.0f) * 3);
    c.fillRoundRect(150, 128 + bob, 44, 60, 10, v.friendsThemReady ? kWhite : kTileDim);
    c.drawRoundRect(150, 128 + bob, 44, 60, 10, kInk);
    bigText(c, "?", 172, 158 + bob, 3, kWhite);
    c.fillRect(8, 30, kW - 16, 44, kWhite);
    c.drawRect(8, 30, kW - 16, 44, kInk);
    if (v.friendsMeReady) {
      label(c, "WAITING FOR YOUR FRIEND", kW / 2, 42, middle_center, true);
      label(c, "THEY TAP MEET UP TOO!", kW / 2, 60, middle_center);
    } else {
      label(c, "HOLD THE PETS CLOSE", kW / 2, 42, middle_center, true);
      label(c, "AND BOTH TAP MEET UP", kW / 2, 60, middle_center);
    }
    const bool pulse = !v.friendsMeReady && (now / 400) % 2;
    button(c, 40, 224, 160, 46, v.friendsMeReady ? "READY!" : "MEET UP", pulse, true);
    char s[24];
    snprintf(s, sizeof s, "%u", (unsigned)v.friendsSecondsLeft);
    if (v.friendsSecondsLeft) label(c, s, kW - 12, 13, middle_right, true);
    return;
  }

  if (v.friendsState == kFsNoFriend) {
    drawPetAt(c, kW / 2, 230, PetState::Sad, now, 2);
    c.fillRect(20, 40, kW - 40, 40, kWhite);
    c.drawRect(20, 40, kW - 40, 40, kInk);
    label(c, "NO FRIEND FOUND", kW / 2, 54, middle_center, true);
    label(c, "TRY AGAIN TOGETHER", kW / 2, 68, middle_center);
    return;
  }

  // Sending: both pets on screen, 2x2 item buttons below.
  if (v.friendsGot < g_lastGot) g_lastGot = v.friendsGot;   // new session
  if (v.friendsGot > g_lastGot && v.friendsGot <= 5) {
    addFlight(v.friendsGotKinds[v.friendsGot - 1], false, now);
  }
  g_lastGot = v.friendsGot;

  drawPetAt(c, 64, 170, v.friendsGot ? PetState::Happy : PetState::Idle, now, 1);
  drawPetAt(c, 176, 170, PetState::Idle, now, 1, true);   // stand-in for the friend's pet
  for (auto& f : g_flights) {
    const uint32_t t = now - f.start;
    if (!f.start || t > 900) continue;
    const float p = t / 900.0f;
    const int x = f.out ? (int)(64 + 112 * p) : (int)(176 - 112 * p);
    const int y = 120 - (int)(sinf(p * 3.14159f) * 50);
    pixel_art::drawItem(c, kindItem(f.kind), x, y, 2);
  }
  char s[32];
  c.fillRect(0, 26, kW, 16, kInk);
  snprintf(s, sizeof s, "SENT %u/5", (unsigned)v.friendsSent);
  label(c, s, 8, 30, top_left, false, kCream);
  snprintf(s, sizeof s, "GOT %u", (unsigned)v.friendsGot);
  label(c, s, kW - 8, 30, top_right, false, kCream);
  snprintf(s, sizeof s, "%u", (unsigned)v.friendsSecondsLeft);
  label(c, s, kW - 12, 13, middle_right, true);

  for (int i = 0; i < 4; ++i) {
    int x, y, w, h;
    sendRect(i, x, y, w, h);
    const bool done = v.friendsSent >= 5;
    const bool lit = g_tapFlashBtn == i && (int32_t)(g_tapFlashMs - now) > 0;
    button(c, x, y, w, h, "", lit, !done);
    pixel_art::drawItem(c, kindItem(kSendKinds[i]), x + w / 2 + (lit ? 2 : 0), y + 24 + (lit ? 2 : 0), 2);
    label(c, kindWord(kSendKinds[i]), x + w / 2 + (lit ? 2 : 0), y + h - 10 + (lit ? 2 : 0), middle_center, true,
          done ? kTileDim : kInk);
  }
}

Command touchFriends(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (headerBackHit(x, y)) {
    goTo(Screen::Home, v.now);
    return {Cmd::FriendsLeave, 0};
  }
  if (v.friendsState == kFsRendezvous && !v.friendsMeReady && inside(x, y, 40, 224, 160, 46))
    return {Cmd::FriendsMeet, 0};
  if (v.friendsState == kFsSending && v.friendsSent < 5) {
    for (int i = 0; i < 4; ++i) {
      int bx, by, bw, bh;
      sendRect(i, bx, by, bw, bh);
      if (inside(x, y, bx, by, bw, bh)) {
        g_tapFlashBtn = i;
        g_tapFlashMs = v.now + 150;
        addFlight(kSendKinds[i], true, v.now);
        return {Cmd::FriendsSend, kSendKinds[i]};
      }
    }
  }
  return {};
}

// Incoming gift on Home after a friends session: it floats in from the
// side, pops open over the pet; a celebration burst at the end.
void drawGiftArrival(M5Canvas& c, const View& v, int petX, int feet) {
  if (!v.giftKind) return;
  const uint32_t t = v.now - v.giftStartMs;
  if (t > 1100) return;
  const bool fromLeft = (v.giftStartMs / 7) % 2;
  const float p = t < 700 ? t / 700.0f : 1.0f;
  const int sx = fromLeft ? -20 : kW + 20;
  const int x = (int)(sx + (petX - sx) * p);
  const int y = (int)(70 + (feet - 150 - 70) * p - sinf(p * 3.14159f) * 30);
  pixel_art::drawItem(c, kindItem(v.giftKind), x, y, 2);
  if (t >= 700) {
    c.fillRect(x - 30, y - 34, 60, 14, kWhite);
    c.drawRect(x - 30, y - 34, 60, 14, kInk);
    label(c, kindWord(v.giftKind), x, y - 27, middle_center, true);
  }
}

// ── Camera ────────────────────────────────────────────────────────────────
namespace {
uint32_t g_flashMs = 0;
bool     g_filterOn = true;

// Simulator stand-in for a kid in front of the camera, so the filter shows.
void drawDemoFace(M5Canvas& c, int cx, int cy, int w, uint32_t now) {
  const uint16_t skin = lgfx::color565(0xF0, 0xC4, 0x9C), ink = kInk;
  const uint16_t hair = lgfx::color565(0x6A, 0x44, 0x2C);
  c.fillEllipse(cx, cy - w * 22 / 100, w * 56 / 100, w * 44 / 100, hair);
  c.fillEllipse(cx, cy + w / 20, w * 46 / 100, w * 54 / 100, skin);
  c.drawEllipse(cx, cy + w / 20, w * 46 / 100, w * 54 / 100, ink);
  c.fillEllipse(cx - w / 6, cy - w * 38 / 100, w * 26 / 100, w / 8, hair);
  c.fillEllipse(cx + w / 6, cy - w * 40 / 100, w * 24 / 100, w / 9, hair);
  const bool blink = (now / 150) % 23 == 0;
  for (int s = -1; s <= 1; s += 2) {
    if (blink) c.drawFastHLine(cx + s * w / 5 - 4, cy - w / 10, 9, ink);
    else c.fillCircle(cx + s * w / 5, cy - w / 10, w / 18 + 1, ink);
    c.fillCircle(cx + s * w * 30 / 100, cy + w / 8, w / 14, lgfx::color565(0xF4, 0x9C, 0x9C));
  }
  c.drawArc(cx, cy + w / 6, w / 5, w / 5 - 2, 20, 160, ink);
}
}  // namespace

void drawCameraFrame(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  if (v.hasCamera && v.drawPreview) {
    v.drawPreview(c);
    if (g_filterOn && v.faceFound) pixel_art::drawFaceFilter(c, v.petId, v.faceX, v.faceY, v.faceW, now);
    return;
  }
  // Simulator: a pretend kid in front of the scene.
  pixel_art::drawScene(c, sceneFor(v), pixel_art::Tint::Day);
  const int fx = kW / 2 + (int)(sinf(now / 900.0f) * 14), fy = 150 + (int)(sinf(now / 600.0f) * 5);
  drawDemoFace(c, fx, fy, 96, now);
  if (g_filterOn) pixel_art::drawFaceFilter(c, v.petId, fx, fy, 96, now);
}

void drawCamera(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  drawCameraFrame(c, v);
  if (!v.hasCamera) {
    c.fillRect(64, 36, kW - 128, 16, kWhite);
    c.drawRect(64, 36, kW - 128, 16, kInk);
    label(c, "PRETEND FACE (SIM)", kW / 2, 44, middle_center, true);
  }
  // Viewfinder corners.
  for (int k = 0; k < 4; ++k) {
    const int x = k % 2 ? kW - 14 : 10, y = k / 2 ? 228 : 34, dx = k % 2 ? -1 : 1, dy = k / 2 ? -1 : 1;
    c.fillRect(x, y, 4, 4, kWhite);
    c.fillRect(x + dx * 4, y, 8 * dx > 0 ? 8 : -8, 2, kWhite);
    c.drawFastHLine(dx > 0 ? x : x - 8, y + (dy > 0 ? 0 : 2), 12, kWhite);
    c.drawFastVLine(x + (dx > 0 ? 0 : 2), dy > 0 ? y : y - 8, 12, kWhite);
  }
  header(c, "PET SELFIE");
  // Pet sticker in the corner, waving.
  drawPetAt(c, 48, 252, (now / 600) % 2 ? PetState::Happy : PetState::Idle, now, 1);

  // Bottom bar: photos + shutter.
  c.fillRect(0, 262, kW, 58, kBar);
  c.drawFastHLine(0, 262, kW, kInk);
  const bool shutterLit = (int32_t)(g_flashMs + 200 - now) > 0;
  c.fillCircle(kW / 2 + 2, 293, 24, kInk);
  c.fillCircle(kW / 2, 291, 24, kWhite);
  c.drawCircle(kW / 2, 291, 24, kInk);
  c.fillCircle(kW / 2, 291, 17, shutterLit ? kBarLine : kHeart);
  c.drawCircle(kW / 2, 291, 17, kInk);
  button(c, 10, 276, 62, 30, "PHOTOS", false, true);
  button(c, kW - 72, 276, 62, 30, g_filterOn ? "EARS ON" : "EARS OFF", g_filterOn, true);
  char n[8];
  snprintf(n, sizeof n, "%u/5", (unsigned)v.photoCount);
  label(c, n, kW - 8, 42, middle_right, true);

  if ((int32_t)(g_flashMs + 180 - now) > 0) c.fillRect(0, 0, kW, 262, kWhite);
  if (v.cameraSaving && now - g_flashMs > 180) {
    c.fillRect(40, 110, kW - 80, 40, v.cameraSavedOk ? lgfx::color565(220, 250, 220) : kWhite);
    c.drawRect(40, 110, kW - 80, 40, kInk);
    label(c, v.cameraSavedOk ? "SAVED!" : "OOPS, TRY AGAIN",
          kW / 2, 130, middle_center, true);
  }
}

Command touchCamera(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed || v.cameraSaving) return {};
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {Cmd::CameraClose, 0}; }
  if (inside(x, y, 10, 276, 62, 30)) { galleryReset(); goTo(Screen::Gallery, v.now); return {Cmd::CameraClose, 0}; }
  const int dx = x - kW / 2, dy = y - 291;
  if (dx * dx + dy * dy <= 28 * 28) { g_flashMs = v.now; return {Cmd::CameraShutter, g_filterOn ? 1 : 0}; }
  if (inside(x, y, kW - 72, 276, 62, 30)) { g_filterOn = !g_filterOn; return {}; }
  return {};
}

// ── Gallery ───────────────────────────────────────────────────────────────
void galleryReset() { g_viewing = -1; g_confirmDelete = false; }

void drawGallery(M5Canvas& c, const View& v) {
  if (g_viewing >= v.photoCount) g_viewing = -1;
  if (g_viewing >= 0) {
    c.fillScreen(kInk);
    if (v.drawPhoto) v.drawPhoto(c, (uint8_t)g_viewing, kW / 2, kH / 2, 1.0f);
    drawPetAt(c, 48, 300, PetState::Happy, v.now, 1);
    header(c, "PHOTO");
    button(c, kW - 60, 280, 50, 30, "BIN");
    if (g_confirmDelete) {
      c.fillRect(30, 110, kW - 60, 96, kBar);
      c.drawRect(30, 110, kW - 60, 96, kInk);
      label(c, "THROW IT AWAY?", kW / 2, 130, middle_center, true);
      button(c, 46, 156, 64, 32, "YES");
      button(c, 130, 156, 64, 32, "NO");
    }
    return;
  }
  c.fillScreen(kPaper);
  header(c, "PHOTOS");
  if (v.photoCount == 0) {
    drawPetAt(c, kW / 2, 210, PetState::Idle, v.now, 2);
    label(c, "NO PHOTOS YET", kW / 2, 230, middle_center, true);
    label(c, "TAKE A PET SELFIE!", kW / 2, 246, middle_center);
  }
  for (int i = 0; i < v.photoCount && i < 5; ++i) {
    int x, y;
    thumbRect(i, x, y);
    c.fillRect(x + 2, y + 2, 64, 84, kInk);
    c.fillRect(x - 2, y - 2, 64, 84, kWhite);
    if (v.drawPhoto) v.drawPhoto(c, (uint8_t)i, x + 30, y + 40, 0.25f);
    c.drawRect(x - 2, y - 2, 64, 84, kInk);
  }
  button(c, kW / 2 - 60, 276, 120, 30, "CAMERA", false, true);
}

Command touchGallery(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (g_viewing >= 0) {
    if (g_confirmDelete) {
      if (inside(x, y, 46, 156, 64, 32)) {
        const int i = g_viewing;
        g_confirmDelete = false;
        g_viewing = -1;
        return {Cmd::PhotoDelete, i};
      }
      if (inside(x, y, 130, 156, 64, 32)) g_confirmDelete = false;
      return {};
    }
    if (headerBackHit(x, y)) { g_viewing = -1; return {}; }
    if (inside(x, y, kW - 60, 280, 50, 30)) g_confirmDelete = true;
    return {};
  }
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {}; }
  if (inside(x, y, kW / 2 - 60, 276, 120, 30)) { goTo(Screen::Camera, v.now); return {Cmd::CameraOpen, 0}; }
  for (int i = 0; i < v.photoCount && i < 5; ++i) {
    int tx, ty;
    thumbRect(i, tx, ty);
    if (inside(x, y, tx - 2, ty - 2, 64, 84)) { g_viewing = i; return {Cmd::PhotoView, i}; }
  }
  return {};
}

// ── Timer ─────────────────────────────────────────────────────────────────
void drawTimer(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  c.fillScreen(kPaper);
  header(c, "TIMER");
  if (!v.timerActive) {
    drawPetAt(c, kW / 2, 120, PetState::Idle, now, 1);
    label(c, "HOW LONG?", kW / 2, 120 + 2, top_center, true);
    for (int i = 0; i < 6; ++i) {
      int x, y;
      presetRect(i, x, y);
      button(c, x, y, 102, 40, kPresetLabel[i]);
    }
    return;
  }
  // Running: big countdown, a draining bar, the pet keeping watch.
  char s[12];
  fmtTime(s, sizeof s, v.timerLeftMs);
  bigText(c, s, kW / 2, 70, 4, kHeart);
  const int bw = kW - 40;
  const float frac = v.timerTotalMs ? (float)v.timerLeftMs / v.timerTotalMs : 0;
  c.fillRect(20, 104, bw, 12, kTrack);
  c.fillRect(21, 105, (int)((bw - 2) * frac), 10, kBattery);
  c.drawRect(20, 104, bw, 12, kInk);
  // Pet looks left and right while waiting.
  drawPetAt(c, kW / 2, 250, PetState::Idle, now, 2, (now / 1500) % 2);
  // Sand trickling from an hourglass-ish column of sparkles.
  for (int k = 0; k < 3; ++k) {
    const int yy = 128 + (int)((now / 6 + k * 40) % 110);
    c.fillRect(kW / 2 + 70, yy, 2, 2, lgfx::color565(240, 200, 90));
  }
  button(c, kW / 2 - 50, 270, 100, 36, "STOP");
}

Command touchTimer(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  if (!wasPressed) return {};
  if (headerBackHit(x, y)) { goTo(Screen::Home, v.now); return {}; }
  if (v.timerActive) {
    if (inside(x, y, kW / 2 - 50, 270, 100, 36)) return {Cmd::TimerStop, 0};
    return {};
  }
  for (int i = 0; i < 6; ++i) {
    int bx, by;
    presetRect(i, bx, by);
    if (inside(x, y, bx, by, 102, 40)) {
      goTo(Screen::Home, v.now);
      return {Cmd::TimerStart, kPresetSec[i]};
    }
  }
  return {};
}

void timerBadge(M5Canvas& c, const View& v, int x, int y) {
  if (!v.timerActive) return;
  char s[12];
  fmtTime(s, sizeof s, v.timerLeftMs);
  setFont(c, true);
  const int w = c.textWidth(s) + 18;
  c.fillRect(x - w, y, w, 13, kInk);
  icon(c, Icon::Timer, x - w + 3, y + 2, kCream, 1);
  c.setTextDatum(middle_right);
  c.setTextColor(kCream);
  c.drawString(s, x - 3, y + 7);
}

void drawAlarm(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  const bool flash = (now / 250) % 2;
  c.fillRect(10, 50, kW - 20, 200, flash ? kHeart : kWhite);
  c.drawRect(10, 50, kW - 20, 200, kInk);
  c.drawRect(12, 52, kW - 24, 196, kInk);
  bigText(c, "TIME'S UP!", kW / 2, 80, 2, flash ? kWhite : kHeart);
  const int hop = (int)(fabsf(sinf(now / 160.0f)) * 18);
  drawPetAt(c, kW / 2, 210 - hop, PetState::Laughing, now, 1);
  label(c, "TAP TO STOP", kW / 2, 232, middle_center, true, flash ? kWhite : kInk);
}

// Whole screen flashes so the device is easy to spot in a dark room.
void drawFindAlarm(M5Canvas& c, const View& v) {
  const uint32_t now = v.now;
  const bool flash = (now / 200) % 2;
  c.fillScreen(flash ? kWhite : kHeart);
  bigText(c, "HERE I AM!", kW / 2, 70, 2, flash ? kHeart : kWhite);
  const int hop = (int)(fabsf(sinf(now / 140.0f)) * 22);
  drawPetAt(c, kW / 2, 220 - hop, PetState::Laughing, now, 2);
  label(c, "TAP TO STOP", kW / 2, 270, middle_center, true, flash ? kInk : kWhite);
}

}  // namespace pixel_app
