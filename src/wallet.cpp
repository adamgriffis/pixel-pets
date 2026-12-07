#include "wallet.h"

#include <Preferences.h>
#include <string.h>

namespace wallet {
namespace {

// Bump kVersion when the layout or the meaning of a field changes; a saved
// blob with another version is dropped and the wallet starts empty.
constexpr uint8_t kVersion = 1;
struct Saved {
  char     magic[4];
  uint8_t  version;
  int8_t   hat, toy;
  uint8_t  pad;
  uint32_t coins;
  uint32_t owned;
  uint16_t best[games::kCount];
};
Saved g{};

void fresh() {
  g = Saved{};
  memcpy(g.magic, "PXWL", 4);
  g.version = kVersion;
  g.hat = g.toy = -1;
}

void save() {
  Preferences p;
  if (p.begin("wallet", false)) { p.putBytes("w", &g, sizeof g); p.end(); }
}

bool valid(int i, games::Kind k) {
  return i >= 0 && i < games::kShopCount && games::kShop[i].kind == k && (g.owned & (1u << i));
}

}  // namespace

void begin() {
  fresh();
  Preferences p;
  if (!p.begin("wallet", true)) return;
  Saved s;
  if (p.getBytesLength("w") == sizeof s && p.getBytes("w", &s, sizeof s) == sizeof s &&
      memcmp(s.magic, "PXWL", 4) == 0 && s.version == kVersion)
    g = s;
  p.end();
  if (!valid(g.hat, games::Kind::Hat)) g.hat = -1;
  if (!valid(g.toy, games::Kind::Toy)) g.toy = -1;
}

uint32_t coins() { return g.coins; }

int gamePlayed(games::Id id, int score) {
  if ((int)id < 0 || (int)id >= games::kCount || score < 0) return 0;
  const int c = games::coinsFor(id, score);
  g.coins += c;
  if (score > g.best[(int)id]) g.best[(int)id] = score > 65535 ? 65535 : (uint16_t)score;
  save();
  return c;
}

uint16_t best(games::Id id) { return (int)id < games::kCount ? g.best[(int)id] : 0; }

bool owns(int i) { return i >= 0 && i < games::kShopCount && (g.owned & (1u << i)); }
uint32_t ownedMask() { return g.owned; }

bool buy(int i) {
  if (games::buyBlock(i, g.coins, g.owned)[0]) return false;
  g.coins -= games::kShop[i].price;
  g.owned |= 1u << i;
  if (games::kShop[i].kind == games::Kind::Hat) g.hat = (int8_t)i;
  else g.toy = (int8_t)i;
  save();
  return true;
}

int hat() { return g.hat; }
int toy() { return g.toy; }

void wear(int i) {
  g.hat = valid(i, games::Kind::Hat) ? (int8_t)i : -1;
  save();
}

void putOut(int i) {
  g.toy = valid(i, games::Kind::Toy) ? (int8_t)i : -1;
  save();
}

void adjust(int32_t delta) {
  const int64_t c = (int64_t)g.coins + delta;
  g.coins = c < 0 ? 0 : c > 99999 ? 99999 : (uint32_t)c;
  save();
}

void reset() { fresh(); save(); }

}  // namespace wallet
