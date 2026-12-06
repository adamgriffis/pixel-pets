#pragma once
// Shared between pixel_app.cpp (router, home, animations) and
// pixel_screens.cpp (game, settings, pet picker, travel).
#include "pixel_app.h"
#include "pixel_ui.h"
#include "../packs.h"

namespace pixel_app {

enum class Screen : uint8_t { Home, Game, Settings, Pets, Travel, Friends, Camera, Gallery, Timer };

void   goTo(Screen s, uint32_t now);      // with a pixel-wipe transition
Screen current();

// Particles: icons that drift and fade (hearts, bubbles, sparkles, crumbs).
void spawn(pixel_art::Item it, int x, int y, float vx, float vy, uint32_t now,
           uint32_t lifeMs = 900, int scale = 1, float gravity = 0.0f);
void burst(pixel_art::Item it, int x, int y, int n, uint32_t now, int scale = 1);
void drawParticles(M5Canvas& c, uint32_t now);

// Pack pet (64 px cell) centred at x with its feet at `feet`.
void drawPetAt(M5Canvas& c, int x, int feet, packs::PetState st, uint32_t now,
               int scale, bool flip = false);
pixel_art::Tint tintFor(const View& v);
const char* sceneFor(const View& v);

// Big rounded "chunky" button used by the secondary screens.
void button(M5Canvas& c, int x, int y, int w, int h, const char* label,
            bool pressed = false, bool enabled = true);
bool inside(int px, int py, int x, int y, int w, int h);
// Header with a back arrow; returns its height.
int  header(M5Canvas& c, const char* title);
bool headerBackHit(int x, int y);

// Secondary screens (pixel_screens.cpp).
void    gameReset(uint32_t now);
void    drawGame(M5Canvas& c, const View& v);
Command touchGame(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed);
void    drawSettings(M5Canvas& c, const View& v);
Command touchSettings(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawPets(M5Canvas& c, const View& v);
Command touchPets(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawTravel(M5Canvas& c, const View& v);
Command touchTravel(M5Canvas& c, const View& v, int x, int y, bool wasPressed);

// pixel_social.cpp: friends, camera + gallery, timer, alarm overlay.
void    drawFriends(M5Canvas& c, const View& v);
Command touchFriends(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawCamera(M5Canvas& c, const View& v);
Command touchCamera(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    galleryReset();
void    drawGallery(M5Canvas& c, const View& v);
Command touchGallery(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawTimer(M5Canvas& c, const View& v);
Command touchTimer(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawAlarm(M5Canvas& c, const View& v);
void    drawGiftArrival(M5Canvas& c, const View& v, int petX, int feet);
void    timerBadge(M5Canvas& c, const View& v, int x, int y);
// Big pixel text (Silkscreen scaled up) with a drop shadow.
void    bigText(M5Canvas& c, const char* s, int x, int y, int size, uint16_t col);

}  // namespace pixel_app
