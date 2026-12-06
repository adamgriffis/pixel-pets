#pragma once
// Portrait keychain-style home screen (docs: "Pet screen UI plan").
// Draws the scene, the pack pet, the status bar, the heart meter, the
// message strip and the Menu / Care / Info bar, and turns taps into
// Actions that main.cpp carries out with its existing game logic.
#include <M5Unified.h>
#include "../needs_logic.h"
#include "../pet_state.h"
#include "../packs.h"

namespace pixel_home {

struct View {
  uint32_t        now;
  Needs           needs;
  TimePhase       phase;
  packs::PetState petState;
  bool            sleeping;
  const char*     timeText;      // "4:21 PM"
  int             battery;       // 0..100, <0 unknown
  bool            charging;
  uint8_t         pileCount;     // poop piles on the grass
  const int16_t*  pileX;         // landscape x (0..319) of each pile
  // Gating, so tiles show dimmed when they can't be used right now.
  bool            canGames;
  bool            canTravel;
  bool            hasFood;
  // Info panel.
  const char*     petName;
  uint16_t        apples, berries, fish;
};

enum class Action : uint8_t {
  None,
  PetTap, PetTickle,
  Feed, Gather, Play, Clean, Sleep,
  Games, Travel, Sport, Media, Timer, Settings,
};

void   draw(M5Canvas& c, const View& v);
// Feed it every touch frame. Returns what the child asked for (once per tap).
Action touch(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed);
// Short line in the message strip, e.g. "YUM!". Expires after `ms`.
void   say(const char* text, uint32_t now, uint32_t ms = 3000);
bool   panelOpen();
void   closePanel();

}  // namespace pixel_home
