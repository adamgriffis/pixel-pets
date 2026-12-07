#pragma once
// Pure rules for the shop and the kid's stuff: what is for sale, what it
// costs (coins or stars), and where owned things go (worn, out on the floor,
// placed in the room). No hardware or drawing, so native tests include it.
#include <stdint.h>
#include <string.h>

namespace shop {

// What kind of thing an item is. Each kind has its own art atlas.
enum class Kind : uint8_t { Hat, Glasses, Neck, Toy, Furniture, Count };
constexpr int kKinds = (int)Kind::Count;

// Coins come from the mini-games. Stars come from walking, a happy pet and
// growing up (stars_logic.h). Stars never turn into coins and coins never
// turn into stars: a star item can only be earned by caring and walking.
enum class Pay : uint8_t { Coins, Stars };

struct Item {
  const char* id;        // stable id; saves keep the index (order below never changes)
  const char* name;      // label, upper case for the pixel font
  Kind        kind;
  Pay         pay;
  uint16_t    price;
  const char* art;       // cell name in the kind's atlas (packs/.../*.json "order")
};

// Append only: the index is the bit in the owned mask and the value in saves.
// The first 11 are the original shop (wallet save v1 used the same indices).
constexpr Item kItems[] = {
  {"party_hat",     "PARTY HAT",     Kind::Hat,       Pay::Coins, 15, "party_hat"},
  {"beanie",        "BEANIE",        Kind::Hat,       Pay::Coins, 20, "beanie"},
  {"flower_crown",  "FLOWER CROWN",  Kind::Hat,       Pay::Coins, 25, "flower_crown"},
  {"cowboy_hat",    "COWBOY HAT",    Kind::Hat,       Pay::Coins, 30, "cowboy_hat"},
  {"top_hat",       "TOP HAT",       Kind::Hat,       Pay::Coins, 35, "top_hat"},
  {"crown",         "CROWN",         Kind::Hat,       Pay::Coins, 50, "crown"},
  {"ball",          "BALL",          Kind::Toy,       Pay::Coins, 8,  "ball"},
  {"frisbee",       "FRISBEE",       Kind::Toy,       Pay::Coins, 10, "frisbee"},
  {"bone",          "BONE",          Kind::Toy,       Pay::Coins, 10, "bone"},
  {"plush_mouse",   "TOY MOUSE",     Kind::Toy,       Pay::Coins, 12, "plush_mouse"},
  {"teddy",         "TEDDY",         Kind::Toy,       Pay::Coins, 18, "teddy"},
  // Hats
  {"baseball_cap",  "BALL CAP",      Kind::Hat,       Pay::Coins, 20, "baseball_cap"},
  {"chef_hat",      "CHEF HAT",      Kind::Hat,       Pay::Coins, 25, "chef_hat"},
  {"straw_hat",     "SUN HAT",       Kind::Hat,       Pay::Coins, 25, "straw_hat"},
  {"pirate_hat",    "PIRATE HAT",    Kind::Hat,       Pay::Coins, 35, "pirate_hat"},
  {"viking_helmet", "HORN HELMET",   Kind::Hat,       Pay::Coins, 40, "viking_helmet"},
  {"wizard_hat",    "WIZARD HAT",    Kind::Hat,       Pay::Stars, 8,  "wizard_hat"},
  // Glasses
  {"round_glasses", "ROUND GLASSES", Kind::Glasses,   Pay::Coins, 20, "round_glasses"},
  {"sunglasses",    "SUNGLASSES",    Kind::Glasses,   Pay::Coins, 25, "sunglasses"},
  {"heart_glasses", "HEART GLASSES", Kind::Glasses,   Pay::Coins, 30, "heart_glasses"},
  {"swim_goggles",  "SWIM GOGGLES",  Kind::Glasses,   Pay::Coins, 30, "swim_goggles"},
  {"hero_mask",     "HERO MASK",     Kind::Glasses,   Pay::Coins, 35, "hero_mask"},
  {"star_glasses",  "STAR GLASSES",  Kind::Glasses,   Pay::Stars, 6,  "star_glasses"},
  // Neck
  {"bow_tie",       "BOW TIE",       Kind::Neck,      Pay::Coins, 15, "bow_tie"},
  {"polka_bandana", "DOTTY BANDANA", Kind::Neck,      Pay::Coins, 20, "polka_bandana"},
  {"striped_scarf", "STRIPY SCARF",  Kind::Neck,      Pay::Coins, 25, "striped_scarf"},
  {"bell_collar",   "BELL COLLAR",   Kind::Neck,      Pay::Coins, 30, "bell_collar"},
  {"flower_lei",    "FLOWER NECKLACE", Kind::Neck,    Pay::Coins, 30, "flower_lei"},
  {"gold_medal",    "GOLD MEDAL",    Kind::Neck,      Pay::Stars, 10, "gold_medal"},
  // Toys
  {"yarn_ball",     "YARN BALL",     Kind::Toy,       Pay::Coins, 8,  "yarn_ball"},
  {"rope_toy",      "ROPE TOY",      Kind::Toy,       Pay::Coins, 10, "rope_toy"},
  {"rubber_duck",   "RUBBER DUCK",   Kind::Toy,       Pay::Coins, 12, "rubber_duck"},
  {"beach_ball",    "BEACH BALL",    Kind::Toy,       Pay::Coins, 12, "beach_ball"},
  {"spinning_top",  "SPINNING TOP",  Kind::Toy,       Pay::Coins, 14, "spinning_top"},
  {"toy_blocks",    "BLOCKS",        Kind::Toy,       Pay::Coins, 15, "toy_blocks"},
  {"toy_car",       "TOY CAR",       Kind::Toy,       Pay::Coins, 18, "toy_car"},
  {"toy_drum",      "DRUM",          Kind::Toy,       Pay::Coins, 20, "toy_drum"},
  {"toy_robot",     "TOY ROBOT",     Kind::Toy,       Pay::Stars, 6,  "toy_robot"},
  // Furniture
  {"rug",           "RUG",           Kind::Furniture, Pay::Coins, 25, "rug"},
  {"potted_plant",  "PLANT",         Kind::Furniture, Pay::Coins, 30, "potted_plant"},
  {"cactus",        "CACTUS",        Kind::Furniture, Pay::Coins, 30, "cactus"},
  {"beanbag",       "BEANBAG",       Kind::Furniture, Pay::Coins, 40, "beanbag"},
  {"pet_bed",       "PET BED",       Kind::Furniture, Pay::Coins, 45, "pet_bed"},
  {"floor_lamp",    "LAMP",          Kind::Furniture, Pay::Coins, 45, "floor_lamp"},
  {"toy_chest",     "TOY CHEST",     Kind::Furniture, Pay::Coins, 50, "toy_chest"},
  {"armchair",      "ARMCHAIR",      Kind::Furniture, Pay::Coins, 60, "armchair"},
  {"bookshelf",     "BOOKSHELF",     Kind::Furniture, Pay::Coins, 60, "bookshelf"},
  {"fish_bowl",     "FISH BOWL",     Kind::Furniture, Pay::Stars, 12, "fish_bowl"},
  {"telescope",     "TELESCOPE",     Kind::Furniture, Pay::Stars, 15, "telescope"},
  {"trophy",        "TROPHY",        Kind::Furniture, Pay::Stars, 20, "trophy"},
};
constexpr int kCount = sizeof kItems / sizeof kItems[0];
static_assert(kCount <= 64, "owned items are a 64-bit mask");
constexpr int kV1Count = 11;   // items the first shop sold, same indices

// Tab labels for the shop and My Stuff, one per Kind.
inline const char* tabName(Kind k) {
  static const char* const n[kKinds] = {"HATS", "EYES", "NECK", "TOYS", "ROOM"};
  return (int)k < kKinds ? n[(int)k] : "";
}

inline bool valid(int i) { return i >= 0 && i < kCount; }
inline bool owns(uint64_t owned, int i) { return valid(i) && ((owned >> i) & 1u); }

// The n-th item of a kind (shop order), or -1. `owned` limits it to owned
// items when `onlyOwned` is set.
inline int nthOfKind(Kind k, int n, uint64_t owned = 0, bool onlyOwned = false) {
  for (int i = 0; i < kCount; ++i) {
    if (kItems[i].kind != k || (onlyOwned && !owns(owned, i))) continue;
    if (n-- == 0) return i;
  }
  return -1;
}
inline int countOfKind(Kind k, uint64_t owned = 0, bool onlyOwned = false) {
  int n = 0;
  for (int i = 0; i < kCount; ++i)
    if (kItems[i].kind == k && (!onlyOwned || owns(owned, i))) ++n;
  return n;
}

// Why an item can't be bought right now, or "" when it can.
inline const char* buyBlock(int i, uint32_t coins, uint32_t stars, uint64_t owned) {
  if (!valid(i)) return "PICK SOMETHING";
  if (owns(owned, i)) return "YOU HAVE IT";
  const Item& it = kItems[i];
  if (it.pay == Pay::Stars) return stars < it.price ? "NEED MORE STARS" : "";
  return coins < it.price ? "NEED MORE COINS" : "";
}

// ── What is worn, out and placed ───────────────────────────────────────────
constexpr int kToySlots = 2;     // toys out on the floor at home
constexpr int kSpots    = 3;     // furniture spots in the room: left, middle, right
inline const char* spotName(int s) {
  static const char* const n[kSpots] = {"LEFT", "MIDDLE", "RIGHT"};
  return s >= 0 && s < kSpots ? n[s] : "";
}

struct Loadout {
  int8_t hat = -1, glasses = -1, neck = -1;   // item index, -1 none
  int8_t toys[kToySlots] = {-1, -1};          // toys[0] went out first
  int8_t spots[kSpots] = {-1, -1, -1};        // furniture per spot
};

inline int8_t* wornSlot(Loadout& l, Kind k) {
  switch (k) {
    case Kind::Hat:     return &l.hat;
    case Kind::Glasses: return &l.glasses;
    case Kind::Neck:    return &l.neck;
    default:            return nullptr;
  }
}
inline bool wearable(Kind k) { return k == Kind::Hat || k == Kind::Glasses || k == Kind::Neck; }

// The furniture spot holding item i, or -1.
inline int spotOf(const Loadout& l, int i) {
  for (int s = 0; s < kSpots; ++s) if (l.spots[s] == i) return s;
  return -1;
}
// True when item i is worn, out on the floor or placed in the room.
inline bool inUse(const Loadout& l, int i) {
  if (!valid(i)) return false;
  if (l.hat == i || l.glasses == i || l.neck == i) return true;
  for (int8_t t : l.toys) if (t == i) return true;
  return spotOf(l, i) >= 0;
}

// Takes item i off / puts it away / out of the room. Returns true if it was in use.
inline bool putAway(Loadout& l, int i) {
  bool was = false;
  int8_t* worn[3] = {&l.hat, &l.glasses, &l.neck};
  for (int8_t* p : worn) if (*p == i) { *p = -1; was = true; }
  // Keep the other toys in the order they went out.
  int8_t kept[kToySlots] = {-1, -1};
  int n = 0;
  for (int8_t t : l.toys) {
    if (t == i) was = true;
    else if (t >= 0) kept[n++] = t;
  }
  memcpy(l.toys, kept, sizeof kept);
  for (int8_t& s : l.spots) if (s == i) { s = -1; was = true; }
  return was;
}

// Wear a wearable or put a toy out. A worn item of the same kind comes off.
// When every toy slot is full the toy that went out first goes back in the
// box. Returns the item that was replaced, or -1. Furniture goes through place().
inline int use(Loadout& l, uint64_t owned, int i) {
  if (!owns(owned, i)) return -1;
  const Kind k = kItems[i].kind;
  if (int8_t* w = wornSlot(l, k)) {
    const int old = *w == i ? -1 : *w;
    *w = (int8_t)i;
    return old;
  }
  if (k != Kind::Toy) return -1;
  for (int8_t t : l.toys) if (t == i) return -1;
  for (int8_t& t : l.toys) if (t < 0) { t = (int8_t)i; return -1; }
  const int old = l.toys[0];
  for (int j = 0; j + 1 < kToySlots; ++j) l.toys[j] = l.toys[j + 1];
  l.toys[kToySlots - 1] = (int8_t)i;
  return old;
}

// Puts furniture i in spot s (moving it if it stood elsewhere). Returns what
// stood in s before (now put away), or -1.
inline int place(Loadout& l, uint64_t owned, int i, int s) {
  if (!owns(owned, i) || kItems[i].kind != Kind::Furniture || s < 0 || s >= kSpots) return -1;
  const int old = l.spots[s] == i ? -1 : l.spots[s];
  for (int8_t& x : l.spots) if (x == i) x = -1;
  l.spots[s] = (int8_t)i;
  return old;
}
// The first empty spot, middle first (so the first thing bought is easy to
// see), or -1 when the room is full.
inline int freeSpot(const Loadout& l) {
  static const int order[kSpots] = {1, 0, 2};
  for (int s : order) if (l.spots[s] < 0) return s;
  return -1;
}

// What a fresh purchase does: worn, put out, or placed in a free spot.
inline void afterBuy(Loadout& l, uint64_t owned, int i) {
  if (!owns(owned, i)) return;
  if (kItems[i].kind == Kind::Furniture) {
    const int s = freeSpot(l);
    if (s >= 0) place(l, owned, i, s);
  } else {
    use(l, owned, i);
  }
}

// Drops anything not owned, of the wrong kind, or listed twice.
inline void sanitize(Loadout& l, uint64_t owned) {
  auto ok = [&](int8_t i, Kind k) { return owns(owned, i) && kItems[i].kind == k; };
  if (!ok(l.hat, Kind::Hat)) l.hat = -1;
  if (!ok(l.glasses, Kind::Glasses)) l.glasses = -1;
  if (!ok(l.neck, Kind::Neck)) l.neck = -1;
  int8_t toys[kToySlots] = {-1, -1};
  int n = 0;
  for (int8_t t : l.toys)
    if (ok(t, Kind::Toy) && (n == 0 || toys[0] != t)) toys[n++] = t;
  memcpy(l.toys, toys, sizeof toys);
  for (int s = 0; s < kSpots; ++s) {
    if (!ok(l.spots[s], Kind::Furniture)) { l.spots[s] = -1; continue; }
    for (int t = 0; t < s; ++t) if (l.spots[t] == l.spots[s]) { l.spots[s] = -1; break; }
  }
}

// Wallet save v1 kept one hat, one toy and a 32-bit owned mask with the same
// indices as kItems[0..kV1Count). Everything carries over.
inline Loadout fromV1(int8_t hat, int8_t toy, uint32_t ownedV1, uint64_t& owned) {
  owned = (uint64_t)(ownedV1 & ((1u << kV1Count) - 1));
  Loadout l;
  l.hat = hat;
  l.toys[0] = toy;
  sanitize(l, owned);
  return l;
}

}  // namespace shop
