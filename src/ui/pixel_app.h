#pragma once
// The portrait pixel UI (docs: "Pet screen UI plan"). main.cpp builds a
// View snapshot every frame; this module draws every screen from it and
// turns taps into Commands. It never touches game state: main.cpp carries
// out a Command, then calls animate()/say() to show what happened.
#include <M5Unified.h>
#include "../needs_logic.h"
#include "../pet_state.h"
#include "pixel_art.h"

namespace pixel_app {

struct View {
  uint32_t       now;
  Needs          needs;
  TimePhase      phase;
  bool           sleeping;       // eyes shut (forced sleep or tired at night)
  bool           sick;           // dirty and unhappy
  bool           bedtime;        // parent play limit reached: lights out
  const char*    timeText;       // "4:21 PM"
  int            battery;        // 0..100, <0 unknown
  bool           charging;
  uint8_t        pileCount;
  const int16_t* pileX;          // legacy landscape x (0..319) of each pile
  uint16_t       apples, berries, fish;
  const char*    petId;
  const char*    petName;
  // Settings.
  uint8_t        volume;         // 0..255
  uint8_t        brightness;     // 0..3
  uint8_t        parentState;    // 0 off, 1 connecting, 2 running, 3 failed
  const char*    parentIp;
  uint8_t        wifiState;      // WifiSetupState; 0 idle
  const char*    apName;         // captive-portal network name
  const char*    hostName;       // mDNS name for the parent page
};

enum class Cmd : uint8_t {
  None,
  Greet, Tickle, Wake,
  Feed, Play, Clean, Sleep, Gather,
  GameStart, GameEnd,            // arg: score
  SetVolume, SetBrightness,      // arg: new value
  ChoosePet,                     // arg: pack index
  ChooseScene,                   // arg: scene index, -1 = pet's home
  ParentOn, ParentOff, WifiStart, WifiCancel,
};
struct Command { Cmd cmd = Cmd::None; int arg = 0; };

enum class Anim : uint8_t { None, Feed, Play, Clean, Tickle, Greet, Gather, Wake, Refuse };

void    draw(M5Canvas& c, const View& v);
// Every touch frame (press, hold, release).
Command touch(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed);
// A short line in the message strip.
void    say(const char* text, uint32_t now, uint32_t ms = 2500);
// `item` is a pixel_art::Item for Feed / Play / Gather.
void    animate(Anim a, uint32_t now, int item = 0);
bool    busy(uint32_t now);      // an animation is running

}  // namespace pixel_app
