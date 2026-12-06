// Simulator entry point: runs the firmware's setup()/loop() on the browser's
// main thread. Emscripten's ASYNCIFY lets delay() yield to the browser, so
// the firmware's blocking animations work unchanged.
#include <Arduino.h>
#include <M5Unified.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

void setup();
void loop();

void sim_pump() {
  lgfx::Panel_sdl::loop();
}

int main(int, char**) {
  // Software rendering: the 320x240 frame is tiny, and it keeps the page
  // working in browsers or frames where WebGL is unavailable.
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
  lgfx::Panel_sdl::setup();
  setup();
  for (;;) {
    loop();
    sim_pump();
#ifdef __EMSCRIPTEN__
    emscripten_sleep(1);
#endif
  }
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
// The page writes an uploaded .pxpk to `path` first; this validates and installs it.
SIM_EXPORT int sim_install_pack(const char* path) { return packs::installFromFile(path) ? 1 : 0; }
SIM_EXPORT const char* sim_pack_error() { return packs::lastError(); }
