#include "wallet.h"

#include <Preferences.h>
#include <string.h>

namespace wallet {
namespace {

// Bump kVersion when the layout or the meaning of a field changes. v1 (the
// first shop: one hat, one toy, 32 items) is migrated; any other version is
// dropped and the wallet starts empty.
constexpr uint8_t kVersion = 2;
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
  uint32_t      stars;
  uint32_t      starsEarned;
  uint64_t      owned;
  shop::Loadout look;
  stars::Book   book;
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
uint32_t stars() { return g.stars; }
uint32_t starsEarned() { return g.starsEarned; }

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
  if (shop::buyBlock(i, g.coins, g.stars, g.owned)[0]) return false;
  const shop::Item& it = shop::kItems[i];
  if (it.pay == shop::Pay::Stars) g.stars -= it.price;
  else g.coins -= it.price;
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

int starsForStepGoal(int32_t day, uint16_t streak) {
  const int n = stars::forStepGoal(g.book, day, streak);
  return addStars(n);
}

int starsForHappy(int32_t day, int hour, bool isHappy) {
  const stars::Book before = g.book;
  const int n = stars::forHappy(g.book, day, hour, isHappy);
  if (n) return addStars(n);
  if (memcmp(&before, &g.book, sizeof before) != 0) save();
  return 0;
}

int addStars(int n) {
  if (n <= 0) { if (n == 0) save(); return 0; }
  g.stars = clampAdd(g.stars, n);
  g.starsEarned = clampAdd(g.starsEarned, n);
  save();
  return n;
}

void adjust(int32_t delta) { g.coins = clampAdd(g.coins, delta); save(); }
void adjustStars(int32_t delta) {
  g.stars = clampAdd(g.stars, delta);
  if (delta > 0) g.starsEarned = clampAdd(g.starsEarned, delta);
  save();
}

void reset() { fresh(); save(); }

}  // namespace wallet
