#pragma once
// Shared between pixel_app.cpp (router, home, animations) and
// pixel_screens.cpp (game, settings, pet picker, travel).
#include "pixel_app.h"
#include "pixel_ui.h"
#include "../packs.h"

namespace pixel_app {

enum class Screen : uint8_t { Home, Game, Settings, Pets, Travel, Friends, Camera, Gallery, Timer, Adopt, Album,
                              GameMenu, MiniGame, Shop, Stuff };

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

// Same, at scaleQ/4 x (pets grow from small to full size).
void drawPetAtQ(M5Canvas& c, int x, int feet, packs::PetState st, uint32_t now,
                int scaleQ, bool flip = false);

// pixel_pets.cpp: the den (Screen::Pets), the adopt nest, the egg and name card on Home.
void    drawDen(M5Canvas& c, const View& v);
Command touchDen(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    denReset();
void    drawAdopt(M5Canvas& c, const View& v);
Command touchAdopt(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    adoptReset(uint32_t seed);
// Home while the pet is an egg or there's no pet: returns true if it drew.
bool    drawNursery(M5Canvas& c, const View& v);
bool    touchNursery(M5Canvas& c, const View& v, int x, int y, bool wasPressed, Command& out);
void    drawNameCard(M5Canvas& c, const View& v);
bool    touchNameCard(const View& v, int x, int y, bool wasPressed, Command& out);
void    sprout(M5Canvas& c, int x, int y, uint8_t speed);
const char* stageLabel(uint8_t stage);
void    drawEggWobbling(M5Canvas& c, const char* species, int x, int feet, int scaleQ,
                        uint8_t warmth, uint32_t now);
// The animal album (Screen::Album): a card per species, unlocked when a pet of
// it grows up.
void    drawAlbum(M5Canvas& c, const View& v);
Command touchAlbum(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    albumReset();
// pixel_app.cpp: word-wraps text centred on cx; returns the line count.
int     wrapText(M5Canvas& c, const char* text, int maxW, int cx, int y, bool draw);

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

// pixel_games.cpp: the games picker and the mini-games (games_logic.h).
void    drawGameMenu(M5Canvas& c, const View& v);
Command touchGameMenu(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
void    drawMiniGame(M5Canvas& c, const View& v);
Command touchMiniGame(M5Canvas& c, const View& v, int x, int y, bool wasPressed, bool pressed);
void    miniLeave();                     // closes the tug radio when leaving
// pixel_shop.cpp: the shop and My Stuff (shop_logic.h).
void    shopReset();
void    drawShop(M5Canvas& c, const View& v);
Command touchShop(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
// My Stuff opened on `tab` with item `sel` picked (-1 none).
void    stuffReset(shop::Kind tab, int sel, bool fromShop = true);
void    drawStuff(M5Canvas& c, const View& v);
Command touchStuff(M5Canvas& c, const View& v, int x, int y, bool wasPressed);
// Coin / star count, right-aligned at (right, y): icon then the number.
void    coinBadge(M5Canvas& c, uint32_t coins, int right, int y);
void    starBadge(M5Canvas& c, uint32_t stars, int right, int y);
// Stars then coins, right-aligned; returns the left edge.
int     walletBadges(M5Canvas& c, const View& v, int right, int y);
// Shop item i's art centred at (cx, cy) (toys at twice `scale`).
void    drawShopArt(M5Canvas& c, int i, int cx, int cy, int scale);
// Neckwear, glasses and hat on the pet drawPetAtQ() drew centred at (x, cy).
void    drawOutfit(M5Canvas& c, const shop::Loadout& look, int x, int cy, packs::PetState st,
                   uint32_t now, int scaleQ, bool flip);
// Home room: placed furniture (behind the pet) and toys out (in front).
void    drawRoomFurniture(M5Canvas& c, const shop::Loadout& look, int floorY);
void    drawRoomToys(M5Canvas& c, const shop::Loadout& look, int floorY, int petX);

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
void    drawFindAlarm(M5Canvas& c, const View& v);
void    drawGiftArrival(M5Canvas& c, const View& v, int petX, int feet);
void    timerBadge(M5Canvas& c, const View& v, int x, int y);
// Big pixel text (Silkscreen scaled up) with a drop shadow.
void    bigText(M5Canvas& c, const char* s, int x, int y, int size, uint16_t col);

}  // namespace pixel_app
