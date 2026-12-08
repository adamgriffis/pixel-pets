#include "wallet.h"

#include <Preferences.h>
#include <string.h>

namespace wallet {
namespace {

// Bump kVersion when the layout or the meaning of a field changes. v1 (the
// first shop: one hat, one toy, 32 items) is migrated; any other version is
// dropped and the wallet starts empty. (v2, with a separate star currency,
// never left its branch.)
constexpr uint8_t kVersion = 3;
struct SavedV1 {
  char     magic[4];
  uint8_t  version;
  int8_t   hat, toy;
  uint8_t  pad;
  uint32_t coins;
  uint32_t owned;
  uint16_t best[games::kCount];
};
struct Saved {
  char          magic[4];
  uint8_t       version;
  uint8_t       pad[3];
  uint32_t      coins;
  uint32_t      careCoins;     // earned by walking and care, all time
  uint64_t      owned;
  shop::Loadout look;
  rewards::Book book;
  uint16_t      best[games::kCount];
};
Saved g{};

void fresh() {
  g = Saved{};
  memcpy(g.magic, "PXWL", 4);
  g.version = kVersion;
}

void save() {
  Preferences p;
  if (p.begin("wallet", false)) { p.putBytes("w", &g, sizeof g); p.end(); }
}

uint32_t clampAdd(uint32_t v, int64_t d) {
  const int64_t c = (int64_t)v + d;
  return c < 0 ? 0 : c > 99999 ? 99999 : (uint32_t)c;
}

}  // namespace

void begin() {
  fresh();
  Preferences p;
  if (!p.begin("wallet", true)) return;
  const size_t len = p.getBytesLength("w");
  bool migrated = false;
  if (len == sizeof(Saved)) {
    Saved s;
    if (p.getBytes("w", &s, sizeof s) == sizeof s && memcmp(s.magic, "PXWL", 4) == 0 && s.version == kVersion)
      g = s;
  } else if (len == sizeof(SavedV1)) {
    SavedV1 s;
    if (p.getBytes("w", &s, sizeof s) == sizeof s && memcmp(s.magic, "PXWL", 4) == 0 && s.version == 1) {
      g.coins = s.coins;
      g.look = shop::fromV1(s.hat, s.toy, s.owned, g.owned);
      memcpy(g.best, s.best, sizeof g.best);
      migrated = true;
    }
  }
  p.end();
  shop::sanitize(g.look, g.owned);
  if (migrated) save();
}

uint32_t coins() { return g.coins; }
uint32_t careCoins() { return g.careCoins; }

int gamePlayed(games::Id id, int score) {
  if ((int)id < 0 || (int)id >= games::kCount || score < 0) return 0;
  const int c = games::coinsFor(id, score);
  g.coins = clampAdd(g.coins, c);
  if (score > g.best[(int)id]) g.best[(int)id] = score > 65535 ? 65535 : (uint16_t)score;
  save();
  return c;
}

uint16_t best(games::Id id) { return (int)id < games::kCount ? g.best[(int)id] : 0; }

bool owns(int i) { return shop::owns(g.owned, i); }
uint64_t ownedMask() { return g.owned; }
const shop::Loadout& loadout() { return g.look; }

bool buy(int i) {
  if (shop::buyBlock(i, g.coins, g.owned)[0]) return false;
  g.coins -= shop::kItems[i].price;
  g.owned |= 1ull << i;
  shop::afterBuy(g.look, g.owned, i);
  save();
  return true;
}

int use(int i) {
  const int old = shop::use(g.look, g.owned, i);
  save();
  return old;
}

int place(int i, int spot) {
  const int old = shop::place(g.look, g.owned, i, spot);
  save();
  return old;
}

void putAway(int i) {
  if (shop::putAway(g.look, i)) save();
}

int coinsForStepGoal(int32_t day, uint16_t streak) {
  return addCoins(rewards::forStepGoal(g.book, day, streak));
}

int coinsForHappy(int32_t day, int hour, bool isHappy) {
  const rewards::Book before = g.book;
  const int n = rewards::forHappy(g.book, day, hour, isHappy);
  if (n) return addCoins(n);
  if (memcmp(&before, &g.book, sizeof before) != 0) save();
  return 0;
}

int addCoins(int n) {
  if (n <= 0) { if (n == 0) save(); return 0; }
  g.coins = clampAdd(g.coins, n);
  g.careCoins = clampAdd(g.careCoins, n);
  save();
  return n;
}

void adjust(int32_t delta) { g.coins = clampAdd(g.coins, delta); save(); }

void reset() { fresh(); save(); }

}  // namespace wallet
