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
