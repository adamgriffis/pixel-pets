#pragma once
// The portrait pixel UI (docs: "Pet screen UI plan"). main.cpp builds a
// View snapshot every frame; this module draws every screen from it and
// turns taps into Commands. It never touches game state: main.cpp carries
// out a Command, then calls animate()/say() to show what happened.
#include <M5Unified.h>
#include "../needs_logic.h"
#include "../pet_state.h"
#include "../shop_logic.h"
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
  bool           pinLocked;      // PARENT PAGE / WIFI need the parent PIN first
  uint32_t       pinWaitSec;     // >0: too many wrong PINs, wait this long
  // Timer.
  bool           timerActive;
  uint32_t       timerLeftMs, timerTotalMs;
  bool           timerAlarm;     // expired, ringing
  bool           findRinging;    // parent rang "find my pet"
  // Friends (two pets meet over ESP-NOW).
  bool           friendsOpen;    // a session is running
  uint8_t        friendsState;   // FriendsState
  bool           friendsMeReady, friendsThemReady;
  uint8_t        friendsSent, friendsGot, friendsSecondsLeft;
  uint8_t        friendsGotKinds[5];
  uint8_t        giftKind;       // incoming gift being unwrapped on Home, 0 none
  uint32_t       giftStartMs;
  bool           giftCelebrate;  // all gifts unwrapped
  // Camera.
  bool           hasCamera;
  bool           cameraSaving;   // capture just happened; true while toast shows
  bool           cameraSavedOk;
  uint8_t        photoCount;
  // Hardware drawing that main.cpp owns: live preview filling the canvas,
  // and photo `i` centred at (cx, cy), scaled by `zoom` (1 = full screen).
  void (*drawPreview)(M5Canvas& c);
  void (*drawPhoto)(M5Canvas& c, uint8_t i, int cx, int cy, float zoom);
  // Face filter: the face found in the live preview, in canvas pixels.
  bool           faceFound;
  int16_t        faceX, faceY, faceW;
  // Daily walks.
  uint32_t       stepsToday;
  uint16_t       stepsPerTreat;
  uint32_t       stepGoal;       // parent's daily goal, 0 = off (no ring)
  uint16_t       stepStreak;     // days in a row the goal was met
  // Coins and the shop (wallet.h, shop_logic.h).
  uint32_t       coins;
  uint64_t       ownedMask;      // bit i = shop::kItems[i] is owned
  shop::Loadout  look;           // worn, out on the floor, placed in the room
  // Motion, for the tilt and shake games. Gravity in g along the screen's
  // x (right) and y (down); accelMag is the raw acceleration size in g.
  bool           hasImu;
  float          tiltX, tiltY, accelMag;
  // Notes from a parent (notes.h): shown until the kid taps the card.
  const char*    note;
  bool           noteUnread;
  // Pets: hatching, growing up and the den (pets.h).
  uint8_t        petStage;       // growth::Stage; kNoPet when the device has none
  int            petScaleQ;      // home-screen size in quarters (8 = 2x)
  uint8_t        eggWarmth;      // 0..100 while an egg
  uint8_t        growSpeed;      // growth::Speed
  uint16_t       growDays;       // days to adult at full speed, 0 when adult
  bool           naming;         // the "Say hi to ..." name card is up
  const char*    speciesName;    // "Gray wolf"
  const char*    morphName;      // "Black"
  uint8_t        adoptBlock;     // pets::AdoptBlock
  const char*    growingName;    // a still-growing pet's name, for the Adopt reason
  uint8_t        growingCount;
  uint8_t        petCount, maxPets;
};
constexpr uint8_t kNoPet = 255;

enum class Cmd : uint8_t {
  None,
  Greet, Tickle, Wake,
  Feed, Play, Clean, Sleep, Gather,
  GameStart, GameEnd,            // arg: score
  SetVolume, SetBrightness,      // arg: new value
  ChoosePet,                     // arg: pack index
  ChooseScene,                   // arg: scene index, -1 = pet's home
  ParentOn, ParentOff, WifiStart, WifiCancel,
  TimerStart,                    // arg: seconds
  TimerStop, TimerDismiss, FindStop,
  FriendsStart, FriendsMeet, FriendsLeave,
  FriendsSend,                   // arg: FriendsItemKind
  CameraOpen, CameraClose,
  CameraShutter,                 // arg: 1 = with the face filter
  PhotoView, PhotoDelete,        // arg: photo index
  ShowFact,                      // a fun fact about the pet's species
  WarmEgg,                       // a rub on the egg
  Adopt,                         // arg: egg choice (adoptChoice())
  KeepName, NewName,             // the name card after hatching
  BringOut,                      // arg: roster index
  Release,                       // arg: roster index, back to the wild
  AlbumOpen,                     // arg: pack index, a card was opened
  AlbumCall,                     // arg: pack index, play its real call
  ShopBuy,                       // arg: shop::kItems index
  StuffUse,                      // arg: item to wear / put out (shop::use)
  StuffAway,                     // arg: item to take off / put away
  StuffPlace,                    // arg: furniture item, arg2: spot
  NoteRead,                      // the kid tapped the parent's note
  PinTry,                        // arg: 4 PIN digits as a number, arg2: Cmd it unlocks
};
// GameEnd: arg = score (-1 abandoned), arg2 = games::Id.
// GameStart: arg = games::Id.
struct Command { Cmd cmd = Cmd::None; int arg = 0; int arg2 = 0; };

// Play with a shop toy: animate(Anim::Play, now, kShopToy + shop item index).
constexpr int kShopToy = 1000;

enum class Anim : uint8_t { None, Feed, Play, Clean, Tickle, Greet, Gather, Wake, Refuse, Hatch, GrowUp, Warm };

void    draw(M5Canvas& c, const View& v);
// Every touch frame (press, hold, release).
Command touch(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed);
// A short line in the message strip.
void    say(const char* text, uint32_t now, uint32_t ms = 2500);
// `item` is a pixel_art::Item for Feed / Play / Gather.
void    animate(Anim a, uint32_t now, int item = 0);
bool    busy(uint32_t now);      // an animation is running
// Stars from the step ring and a happy hop: today's step goal was reached.
void    celebrateGoal(uint32_t now);
// Coins just earned by walking or care: a shower of coins over the pet.
void    showCoins(int n, uint32_t now);
// Answer to Cmd::PinTry: closes the number pad, or shakes it and clears it.
void    pinResult(bool ok, uint32_t now);
// A reminder card from a parent's chore list ("BRUSH TEETH").
void    showReminder(const char* text, uint32_t now);
// A card the pet "tells" over the home scene; a tap closes it.
void    showFact(const char* title, const char* text, uint32_t now);
bool    factShowing(uint32_t now);
bool    atHome();                // the home screen is showing, no panel open
// Species id of egg choice i on the adopt screen.
const char* adoptChoice(int i);
// The kid-facing growth line for the Info panel, built from the view.
void    growthLine(const View& v, char* out, size_t n);
// Text for a disabled Adopt button, or "" when adopting is allowed.
void    adoptReason(const View& v, char* out, size_t n);
// Boot splash: the pet's home scene, the wordmark dropping in and the pet
// walking on. `progress` 0..1 fills the heart bar; `status` sits below it.
void    drawSplash(M5Canvas& c, uint32_t elapsedMs, float progress, const char* status);
// The camera image a photo keeps: preview (or the simulator's pretend face)
// plus the pet ears, without buttons.
void    drawCameraFrame(M5Canvas& c, const View& v);

}  // namespace pixel_app
