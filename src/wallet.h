#pragma once
// Coins (from the mini-games, walking and caring), what the kid bought,
// what is worn / out / placed, and the best score per game.
// Device-wide (all pets share it). NVS "wallet"/"w".
#include <stdint.h>
#include "games_logic.h"
#include "shop_logic.h"
#include "rewards_logic.h"

namespace wallet {

void     begin();
uint32_t coins();
// Adds coins for a finished game and keeps its best score. Returns coins paid.
int      gamePlayed(games::Id id, int score);
uint16_t best(games::Id id);

bool     owns(int item);
uint64_t ownedMask();
// Spends the price and adds the item, then wears it, puts it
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

// Care and walking rewards. Each returns the coins it added (0 when already
// paid; see rewards_logic.h).
int      coinsForStepGoal(int32_t day, uint16_t streak);
int      coinsForHappy(int32_t day, int hour, bool isHappy);
int      addCoins(int n);          // growing up; returns n added
uint32_t careCoins();              // all coins ever earned by walking and care (parent page)

// Parent page: add (or with a negative amount, take away) coins.
void     adjust(int32_t delta);
void     reset();                // clears everything (simulator Reset)

}  // namespace wallet
