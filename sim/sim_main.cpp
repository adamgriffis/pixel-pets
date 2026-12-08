// Simulator entry point: runs the firmware's setup()/loop() on the browser's
// main thread. Emscripten's ASYNCIFY lets delay() yield to the browser, so
// the firmware's blocking animations work unchanged.
#include <Arduino.h>
#include <M5Unified.h>
#include "owner.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

void setup();
void loop();

// Quick taps: a browser click often delivers mouse-down and mouse-up in the
// same frame, so the firmware never sees the screen as touched. Hold back
// any button-up that comes less than kMinTapMs after its button-down and
// release it later, so every tap lasts long enough for M5.Touch to see it.
static constexpr uint32_t kMinTapMs = 120;
static uint32_t  g_downMs = 0;
static bool      g_upHeld = false;
static bool      g_replaying = false;
static SDL_Event g_heldUp;

static int tapFilter(void*, SDL_Event* e) {
  if (g_replaying) return 1;
  if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT) {
    g_downMs = SDL_GetTicks();
    g_upHeld = false;
  } else if (e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT) {
    if (SDL_GetTicks() - g_downMs < kMinTapMs) {
      g_heldUp = *e;
      g_upHeld = true;
      return 0;  // dropped for now, replayed by sim_pump
    }
  } else if (e->type == SDL_MOUSEMOTION && g_upHeld) {
    return 0;    // keep the touch point where the tap landed
  }
  return 1;
}

// The screen keeps the size it was created at. Panel_sdl's window is
// resizable, and the browser's resize events (Safari on iPhone sends them
// as the address bar moves) shrank it to the page's CSS size. The picture
// then sat in a black border and Panel_sdl, which maps a tap across the
// whole window, put taps in the wrong place: MENU landed above the bar.
// 240x320 portrait at M5GFX_SCALE (the size Panel_sdl creates).
static constexpr int kWinW = 240 * M5GFX_SCALE, kWinH = 320 * M5GFX_SCALE;
static void keepWindowSize() {
  static bool fixed = false;
  SDL_Window* win = SDL_GetWindowFromID(1);
  if (!win) return;
  if (!fixed) { fixed = true; SDL_SetWindowResizable(win, SDL_FALSE); }
  int w = 0, h = 0;
  SDL_GetWindowSize(win, &w, &h);
  if (w != kWinW || h != kWinH) SDL_SetWindowSize(win, kWinW, kWinH);
}

void sim_pump() {
  keepWindowSize();
  if (g_upHeld && SDL_GetTicks() - g_downMs >= kMinTapMs) {
    g_upHeld = false;
    g_replaying = true;
    SDL_PushEvent(&g_heldUp);
    g_replaying = false;
  }
  lgfx::Panel_sdl::loop();
}

int main(int, char**) {
  // Software rendering: the 320x240 frame is tiny, and it keeps the page
  // working in browsers or frames where WebGL is unavailable.
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
  // One canvas pixel per window pixel on every screen. With high-DPI on,
  // a Retina Mac or iPhone got a 2-3x bigger canvas: the picture sat small
  // in the middle and taps were mapped as if it filled the canvas.
  SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "1");
  lgfx::Panel_sdl::setup();
  SDL_SetEventFilter(tapFilter, nullptr);
  setup();
  for (;;) {
    loop();
    sim_pump();
#ifdef __EMSCRIPTEN__
    emscripten_sleep(1);
#endif
  }
}

// The device is "off" (bedtime, or the lockout screen timed out). A real
// CoreS3 cuts power here. The sim stops the firmware loop instead, so no
// meter changes while it sits on this screen. A tap turns it back on: the
// page reloads, which is a fresh boot.
void sim_power_off() {
  printf("[sim] power off: waiting for a tap to turn on\n");
  M5.Display.wakeup();
  M5.Display.setBrightness(128);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(TFT_DARKGREY);
  M5.Display.drawString("Off", M5.Display.width() / 2, M5.Display.height() / 2 - 14);
  M5.Display.setTextSize(1);
  M5.Display.drawString("Tap to turn on", M5.Display.width() / 2, M5.Display.height() / 2 + 14);
  bool released = false;
  for (;;) {
    delay(30);
    M5.update();
    const bool touched = M5.Touch.getCount() > 0;
    if (!touched) released = true;
    else if (released) break;   // a new tap, not the one that was held at bedtime
  }
  ESP.restart();
}

// ── Hooks for the page's pet picker (sim/web/index.html) ───────────────────
#include "packs.h"
#ifdef __EMSCRIPTEN__
#define SIM_EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define SIM_EXPORT extern "C"
#endif

// Newline-separated "id\tname" list of installed pet packs.
SIM_EXPORT const char* sim_list_pets() {
  static String out;
  out = "";
  for (uint8_t i = 0; i < packs::count(); ++i) {
    out += packs::info(i)->id; out += '\t'; out += packs::info(i)->name; out += '\n';
  }
  return out.c_str();
}
SIM_EXPORT const char* sim_active_pet() { return packs::activeId(); }
SIM_EXPORT int sim_set_pet(const char* id) { return packs::setActive(id) ? 1 : 0; }
// "Skip ahead" buttons: move the pets' clock forward.
#include "pets.h"
SIM_EXPORT void sim_skip(int seconds) { if (seconds > 0) pets::skipTime((uint32_t)seconds); }
SIM_EXPORT void sim_grow_up() { pets::growUpNow(); }
SIM_EXPORT const char* sim_owner() { return owner::name(); }
SIM_EXPORT void sim_set_owner(const char* n) { owner::setName(n); }
// Step goal and the Walk button (the parent page's goal setting and the IMU).
#include "steps.h"
void simWalk(uint16_t n);   // main.cpp: counts steps as if walked
SIM_EXPORT int sim_step_goal() { return (int)steps::goal(); }
SIM_EXPORT int sim_set_step_goal(int g) { steps::setGoal(step_goal::clamp(g)); return (int)steps::goal(); }
SIM_EXPORT void sim_walk(int n) { if (n > 0 && n <= 5000) simWalk((uint16_t)n); }
SIM_EXPORT int sim_steps_today() { return (int)steps::today(); }
// For page tests: "happiness,energy,fullness,millis".
#include "needs_logic.h"
Needs simNeeds();       // main.cpp
SIM_EXPORT const char* sim_status() {
  static char buf[48];
  const Needs n = simNeeds();
  snprintf(buf, sizeof buf, "%u,%u,%u,%lu", n.happiness, n.energy, n.fullness, (unsigned long)millis());
  return buf;
}
// Parent-page stand-ins: a note for the kid, a reminder that rings now, coins.
#include "notes.h"
#include "wallet.h"
SIM_EXPORT void sim_set_note(const char* t) { notes::setNote(t); }
SIM_EXPORT void sim_remind_now(const char* t) {
  const uint32_t ln = pets::localNow();
  notes::Chore c;
  c.minute = (uint16_t)(ln % 86400u / 60u);
  c.days = 0x7F;
  snprintf(c.text, sizeof c.text, "%s", t);
  notes::setChore(0, c);
}
SIM_EXPORT void sim_add_coins(int n) { wallet::adjust(n); }

// Pointer input from the page (index.html), in fractions of the canvas:
// fx, fy in 0..1; state 0 = move, 1 = down, 2 = up. The page computes the
// position itself, so browsers that size or report the canvas differently
// (Safari) still land the tap where the finger or mouse is.
// SDL's own input entry points (SDL_mouse.c): they update the mouse state
// that Panel_sdl reads and queue the matching event.
extern "C" int SDL_SendMouseMotion(SDL_Window*, Uint32, int relative, int x, int y);
extern "C" int SDL_SendMouseButton(SDL_Window*, Uint32, Uint8 state, Uint8 button);

SIM_EXPORT void sim_pointer(double fx, double fy, int state) {
  SDL_Window* win = SDL_GetWindowFromID(1);
  if (!win) win = SDL_GetMouseFocus();
  if (!win) return;
  int w = 0, h = 0;
  SDL_GetWindowSize(win, &w, &h);
  if (fx < 0) fx = 0; if (fx > 1) fx = 1;
  if (fy < 0) fy = 0; if (fy > 1) fy = 1;
  const int x = (int)(fx * (w - 1) + 0.5), y = (int)(fy * (h - 1) + 0.5);
  SDL_SendMouseMotion(win, 0, 0, x, y);
  if (state == 1) SDL_SendMouseButton(win, 0, SDL_PRESSED, SDL_BUTTON_LEFT);
  if (state == 2) SDL_SendMouseButton(win, 0, SDL_RELEASED, SDL_BUTTON_LEFT);
}
// The page writes an uploaded .pxpk to `path` first; this validates and installs it.
SIM_EXPORT int sim_install_pack(const char* path) { return packs::installFromFile(path) ? 1 : 0; }
SIM_EXPORT const char* sim_pack_error() { return packs::lastError(); }
