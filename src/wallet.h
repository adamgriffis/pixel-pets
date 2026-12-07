#pragma once
// Coins from the mini-games, stars from walking and caring, what the kid
// bought, what is worn / out / placed, and the best score per game.
// Device-wide (all pets share it). NVS "wallet"/"w".
#include <stdint.h>
#include "games_logic.h"
#include "shop_logic.h"
#include "stars_logic.h"

namespace wallet {

void     begin();
uint32_t coins();
uint32_t stars();
// Adds coins for a finished game and keeps its best score. Returns coins paid.
int      gamePlayed(games::Id id, int score);
uint16_t best(games::Id id);

bool     owns(int item);
uint64_t ownedMask();
// Spends the price (coins or stars) and adds the item, then wears it, puts it
// out or places it (shop::afterBuy). Returns false (and changes nothing) when
// shop::buyBlock() says no.
bool     buy(int item);

const shop::Loadout& loadout();
// Wear / put out an owned item (shop::use). Returns the item it replaced, or -1.
int      use(int item);
// Furniture into spot s (shop::place). Returns what stood there, or -1.
int      place(int item, int spot);
// Takes off / puts away / takes out of the room.
void     putAway(int item);

// Stars. Each returns the stars it added (0 when already paid; see stars_logic.h).
int      starsForStepGoal(int32_t day, uint16_t streak);
int      starsForHappy(int32_t day, int hour, bool isHappy);
int      addStars(int n);          // growth and parent gifts; returns n added
uint32_t starsEarned();            // all stars ever earned (parent page)

// Parent page: add (or with a negative amount, take away) coins / stars.
void     adjust(int32_t delta);
void     adjustStars(int32_t delta);
void     reset();                // clears everything (simulator Reset)

}  // namespace wallet
