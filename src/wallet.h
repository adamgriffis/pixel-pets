#pragma once
// Coins from the mini-games, what the kid bought in the shop, and the best
// score per game. Device-wide (all pets share it). NVS "wallet"/"w".
#include <stdint.h>
#include "games_logic.h"

namespace wallet {

void     begin();
uint32_t coins();
// Adds coins for a finished game and keeps its best score. Returns coins paid.
int      gamePlayed(games::Id id, int score);
uint16_t best(games::Id id);

bool     owns(int shopItem);
uint32_t ownedMask();
// Spends the price and adds the item. Returns false (and changes nothing)
// when games::buyBlock() says no.
bool     buy(int shopItem);

// What the pet wears / has out on the home screen: a shop index, or -1.
int      hat();
int      toy();
void     wear(int shopItem);     // a hat the kid owns, or -1 to take it off
void     putOut(int shopItem);   // a toy the kid owns, or -1 to put it away

// Parent page: add (or with a negative amount, take away) coins.
void     adjust(int32_t delta);
void     reset();                // clears everything (simulator Reset)

}  // namespace wallet
