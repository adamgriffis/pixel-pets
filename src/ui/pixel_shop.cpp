// The shop (Screen::Shop) and My Stuff (Screen::Stuff). Five tabs, one per
// shop::Kind: hats, glasses ("EYES"), neckwear, toys and room furniture.
// Things cost coins (from games) or stars (from walking and care). Rules and
// prices are in shop_logic.h and stars_logic.h; the wallet is wallet.h.
#include "pixel_internal.h"
#include "../shop_logic.h"
#include "../stars_logic.h"
#include "../wear_anchors.h"
#include "../packs.h"
#include <stdio.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;
using pixel_art::Atlas;
using shop::Kind;

namespace {
constexpr int kW = 240, kH = 320;
constexpr int kTabY = 28, kTabH = 18;
const uint16_t kShopBg  = lgfx::color565(255, 244, 214);
const uint16_t kStuffBg = lgfx::color565(232, 244, 226);
const uint16_t kPick    = lgfx::color565(255, 220, 120);

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = middle_center, bool bold = true,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

bool owned(const View& v, int i) { return shop::owns(v.ownedMask, i); }
bool isOn(const View& v, int i) { return shop::inUse(v.look, i); }

// ── Tabs ──────────────────────────────────────────────────────────────────
void tabRect(int k, int& x, int& w) { x = 3 + k * 47; w = 45; }

void drawTabs(M5Canvas& c, Kind cur) {
  for (int k = 0; k < shop::kKinds; ++k) {
    int x, w;
    tabRect(k, x, w);
    const bool on = k == (int)cur;
    c.fillRect(x, kTabY, w, kTabH, on ? kPick : kWhite);
    c.drawRect(x, kTabY, w, kTabH, kInk);
    if (on) c.drawFastHLine(x + 1, kTabY + kTabH - 2, w - 2, kInk);
    label(c, shop::tabName((Kind)k), x + w / 2, kTabY + kTabH / 2 + 1, middle_center, on);
  }
}
int tabHit(int x, int y) {
  if (y < kTabY || y >= kTabY + kTabH + 2) return -1;
  for (int k = 0; k < shop::kKinds; ++k) {
    int tx, w;
    tabRect(k, tx, w);
    if (x >= tx && x < tx + w + 2) return k;
  }
  return -1;
}

// A small "+N" style badge: icon then number, right-aligned at `right`.
int badge(M5Canvas& c, Item icon, uint32_t n, int right, int y) {
  char s[12];
  snprintf(s, sizeof s, "%lu", (unsigned long)n);
  setFont(c, true);
  const int w = c.textWidth(s);
  c.setTextDatum(top_left);
  c.setTextColor(kInk);
  c.drawString(s, right - w, y + 2);
  pixel_art::drawItem(c, icon, right - w - 10, y + 5, 1);
  return right - w - 19;
}

// Price under a tile: coin or star icon and the number.
void price(M5Canvas& c, const View& v, int i, int cx, int y) {
  const shop::Item& it = shop::kItems[i];
  const bool stars = it.pay == shop::Pay::Stars;
  const bool afford = (stars ? v.stars : v.coins) >= it.price;
  char s[8];
  snprintf(s, sizeof s, "%u", (unsigned)it.price);
  setFont(c, true);
  const int w = c.textWidth(s) + 12;
  pixel_art::drawItem(c, stars ? Item::Star : Item::Coin, cx - w / 2 + 4, y, 1);
  label(c, s, cx - w / 2 + 12, y, middle_left, true, afford ? kInk : kTileDim);
}

// ── Toasts ────────────────────────────────────────────────────────────────
char g_toast[40] = "";
uint32_t g_toastUntil = 0;
void toast(const char* s, uint32_t now) {
  snprintf(g_toast, sizeof g_toast, "%s", s);
  g_toastUntil = now + 2200;
}
bool toastShowing(uint32_t now) { return (int32_t)(g_toastUntil - now) > 0; }

// ── Shop ──────────────────────────────────────────────────────────────────
constexpr int kShopCols = 4, kShopTileW = 55, kShopTileH = 46, kShopGridY = 50;
constexpr int kPanelY = 252;
Kind g_shopTab = Kind::Hat;
int  g_shopSel = 0;   // item index

void shopTile(int n, int& x, int& y) {
  x = 4 + (n % kShopCols) * 59;
  y = kShopGridY + (n / kShopCols) * 50;
}

// What the shop's action button does for item i.
enum class Act : uint8_t { Buy, Use, Away, Place };
Act actFor(const View& v, int i) {
  if (!owned(v, i)) return Act::Buy;
  if (shop::kItems[i].kind == Kind::Furniture) return Act::Place;
  return isOn(v, i) ? Act::Away : Act::Use;
}
const char* actLabel(const View& v, int i, char* buf, size_t n) {
  const shop::Item& it = shop::kItems[i];
  switch (actFor(v, i)) {
    case Act::Buy:
      snprintf(buf, n, "BUY: %u %s", (unsigned)it.price,
               it.pay == shop::Pay::Stars ? (it.price == 1 ? "STAR" : "STARS") : (it.price == 1 ? "COIN" : "COINS"));
      return buf;
    case Act::Use:   return it.kind == Kind::Toy ? "PUT OUT" : "WEAR";
    case Act::Away:  return it.kind == Kind::Toy ? "PUT AWAY" : "TAKE OFF";
    case Act::Place: return "MOVE IT";
  }
  return "";
}

// The toast after buying item i, chosen from where it went.
void boughtToast(const View& v, int i) {
  char s[40];
  switch (shop::kItems[i].kind) {
    case Kind::Toy:
      if (v.look.toys[shop::kToySlots - 1] >= 0) {
        char old[24];
        snprintf(old, sizeof old, "%s", shop::kItems[v.look.toys[0]].name);
        snprintf(s, sizeof s, "%s WENT IN THE BOX", old);
      } else {
        snprintf(s, sizeof s, "IT'S AT HOME NOW!");
      }
      break;
    case Kind::Furniture:
      snprintf(s, sizeof s, "%s", shop::freeSpot(v.look) >= 0 ? "IT'S IN YOUR ROOM!" : "ROOM FULL. TAP MY STUFF");
      break;
    default:
      snprintf(s, sizeof s, "LOOKS GREAT!");
      break;
  }
  toast(s, v.now);
}

Kind g_stuffTab = Kind::Hat;
int  g_stuffSel = -1;
bool g_stuffFromShop = true;   // where the back arrow goes
}  // namespace

// ── Shared art ────────────────────────────────────────────────────────────
void drawShopArt(M5Canvas& c, int i, int cx, int cy, int scale) {
  if (!shop::valid(i)) return;
  const shop::Item& it = shop::kItems[i];
  const Atlas a = (Atlas)(int)it.kind;
  const int cell = pixel_art::atlasCell(a);
  const int idx = pixel_art::atlasFind(a, it.art);
  if (!cell || idx < 0) {
    pixel_art::drawItem(c, Item::Gift, cx, cy, scale);   // art missing: a gift box
    return;
  }
  // Toys are small icons: twice the size of the rest.
  const int s = it.kind == Kind::Toy ? scale * 2 : scale;
  const int size = cell * s;
  pixel_art::drawAtlasQ(c, a, idx, cx - size / 2, cy - size / 2, s * 4);
}

void starBadge(M5Canvas& c, uint32_t stars, int right, int y) {
  badge(c, Item::Star, stars, right, y);
  c.setTextDatum(top_left);
}

int walletBadges(M5Canvas& c, const View& v, int right, int y) {
  const int left = badge(c, Item::Coin, v.coins, right, y);
  const int l2 = badge(c, Item::Star, v.stars, left - 2, y);
  c.setTextDatum(top_left);
  return l2;
}

void coinBadge(M5Canvas& c, uint32_t coins, int right, int y) {
  badge(c, Item::Coin, coins, right, y);
  c.setTextDatum(top_left);   // callers carry on with top-left text
}

// The pet's outfit: neckwear, then glasses, then the hat, on the pet drawn by
// drawPetAtQ() centred at (x, cy).
void drawOutfit(M5Canvas& c, const shop::Loadout& look, int x, int cy, packs::PetState st, uint32_t now,
                int scaleQ, bool flip) {
  if (!packs::hasActivePet()) return;
  const wear::Anchor& an = wear::anchorFor(packs::activeId());
  int dx, dy;
  if (shop::valid(look.neck)) {
    const int idx = pixel_art::atlasFind(Atlas::Neck, shop::kItems[look.neck].art);
    if (idx >= 0 && packs::followPoint(st, now, scaleQ, flip, an.neckX, an.neckY, dx, dy))
      pixel_art::drawAtlasQ(c, Atlas::Neck, idx, x + dx - (int)(wear::kCellMid * scaleQ / 4),
                            cy + dy - (int)(wear::kNeckRow * scaleQ / 4), scaleQ);
  }
  // Glasses sit on the eyes; a sleeping pet has them off (eyes shut).
  if (shop::valid(look.glasses) && st != packs::PetState::Sleeping) {
    const int idx = pixel_art::atlasFind(Atlas::Glasses, shop::kItems[look.glasses].art);
    const int gq = wear::glassesScaleQ(an, scaleQ);
    if (idx >= 0 && packs::followPoint(st, now, scaleQ, flip, an.eyeX, an.eyeY, dx, dy))
      pixel_art::drawAtlasQ(c, Atlas::Glasses, idx, x + dx - (int)(wear::kCellMid * gq / 4),
                            cy + dy - (int)(wear::kGlassesRow * gq / 4), gq);
  }
  if (shop::valid(look.hat) && packs::headTop(st, now, scaleQ, flip, dx, dy)) {
    const int idx = pixel_art::atlasFind(Atlas::Hats, shop::kItems[look.hat].art);
    const int cell = pixel_art::atlasCell(Atlas::Hats);
    if (idx >= 0 && cell) {
      const int size = cell * scaleQ / 4;
      // The brim sits 2 px into the fur.
      pixel_art::drawAtlasQ(c, Atlas::Hats, idx, x + dx - size / 2, cy + dy + 2 * scaleQ / 4 - size, scaleQ);
    }
  }
}

// Furniture x for spot s in the home room (centre of the object).
int roomSpotX(int s) {
  static const int k[shop::kSpots] = {38, 120, 202};
  return s >= 0 && s < shop::kSpots ? k[s] : kW / 2;
}

void drawRoomFurniture(M5Canvas& c, const shop::Loadout& look, int floorY) {
  const int cell = pixel_art::atlasCell(Atlas::Furniture);
  if (!cell) return;
  // Rugs lie on the floor, so they go down first.
  for (int pass = 0; pass < 2; ++pass)
    for (int s = 0; s < shop::kSpots; ++s) {
      const int i = look.spots[s];
      if (!shop::valid(i)) continue;
      const bool rug = strcmp(shop::kItems[i].art, "rug") == 0;
      if (rug != (pass == 0)) continue;
      const int idx = pixel_art::atlasFind(Atlas::Furniture, shop::kItems[i].art);
      const int size = cell * 2;
      // Furniture stands a little behind the pet's feet; a rug reaches under them.
      const int bottom = rug ? floorY + 6 : floorY - 6;
      pixel_art::drawAtlasQ(c, Atlas::Furniture, idx, roomSpotX(s) - size / 2, bottom - size, 8);
    }
}

void drawRoomToys(M5Canvas& c, const shop::Loadout& look, int floorY, int petX) {
  // Toys sit on the floor in front, away from where the pet stands.
  int n = 0;
  for (int8_t t : look.toys) if (shop::valid(t)) ++n;
  if (!n) return;
  static const int kOne[2] = {34, kW - 34};
  int k = 0;
  for (int8_t t : look.toys) {
    if (!shop::valid(t)) continue;
    int x = n == 1 ? (petX < kW / 2 ? kOne[1] : kOne[0]) : kOne[k];
    drawShopArt(c, t, x, floorY - 10, 1);
    ++k;
  }
}

// ── Shop screen ───────────────────────────────────────────────────────────
void shopReset() { g_shopTab = Kind::Hat; g_shopSel = shop::nthOfKind(Kind::Hat, 0); g_toastUntil = 0; }

void drawShop(M5Canvas& c, const View& v) {
  c.fillScreen(kShopBg);
  header(c, "SHOP");
  walletBadges(c, v, kW - 6, 6);
  drawTabs(c, g_shopTab);
  const int n = shop::countOfKind(g_shopTab);
  for (int k = 0; k < n; ++k) {
    const int i = shop::nthOfKind(g_shopTab, k);
    int x, y;
    shopTile(k, x, y);
    const bool sel = i == g_shopSel;
    const bool star = shop::kItems[i].pay == shop::Pay::Stars;
    c.fillRect(x + 2, y + 2, kShopTileW, kShopTileH, kInk);
    c.fillRect(x, y, kShopTileW, kShopTileH, sel ? kPick : star ? lgfx::color565(255, 250, 200) : kWhite);
    c.drawRect(x, y, kShopTileW, kShopTileH, kInk);
    if (sel) c.drawRect(x + 1, y + 1, kShopTileW - 2, kShopTileH - 2, kInk);
    drawShopArt(c, i, x + kShopTileW / 2, y + 18, 1);
    if (owned(v, i)) label(c, isOn(v, i) ? "ON" : "YOURS", x + kShopTileW / 2, y + 39, middle_center, true,
                           isOn(v, i) ? kHeart : kInk);
    else price(c, v, i, x + kShopTileW / 2, y + 39);
  }
  // Panel for the picked item.
  c.fillRect(0, kPanelY, kW, kH - kPanelY, kBar);
  c.drawFastHLine(0, kPanelY, kW, kInk);
  if (!shop::valid(g_shopSel)) return;
  const shop::Item& it = shop::kItems[g_shopSel];
  drawShopArt(c, g_shopSel, 30, kPanelY + 32, 1);
  label(c, it.name, 62, kPanelY + 12, middle_left);
  char buf[24];
  const char* why = owned(v, g_shopSel) ? "" : shop::buyBlock(g_shopSel, v.coins, v.stars, v.ownedMask);
  button(c, 62, kPanelY + 24, 104, 26, actLabel(v, g_shopSel, buf, sizeof buf), false, !why[0]);
  button(c, 172, kPanelY + 24, 62, 26, "MY STUFF");
  if (why[0]) {
    label(c, why, 62, kPanelY + 60, middle_left, true, kHeart);
  } else if (toastShowing(v.now)) {
    label(c, g_toast, 62, kPanelY + 60, middle_left, true, kHeart);
  } else if (!owned(v, g_shopSel)) {
    label(c, it.pay == shop::Pay::Stars ? "WALK AND CARE TO EARN STARS" : "PLAY GAMES TO EARN COINS",
          62, kPanelY + 60, middle_left, false);
  }
}

Command touchShop(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  if (headerBackHit(x, y)) { goTo(Screen::GameMenu, v.now); return out; }
  const int tab = tabHit(x, y);
  if (tab >= 0) { g_shopTab = (Kind)tab; g_shopSel = shop::nthOfKind(g_shopTab, 0); return out; }
  const int n = shop::countOfKind(g_shopTab);
  for (int k = 0; k < n; ++k) {
    int tx, ty;
    shopTile(k, tx, ty);
    if (inside(x, y, tx, ty, kShopTileW, kShopTileH)) { g_shopSel = shop::nthOfKind(g_shopTab, k); return out; }
  }
  if (inside(x, y, 172, kPanelY + 24, 62, 26)) {
    stuffReset(g_shopTab, owned(v, g_shopSel) ? g_shopSel : -1);
    goTo(Screen::Stuff, v.now);
    return out;
  }
  if (!inside(x, y, 62, kPanelY + 24, 104, 26) || !shop::valid(g_shopSel)) return out;
  switch (actFor(v, g_shopSel)) {
    case Act::Buy:
      if (shop::buyBlock(g_shopSel, v.coins, v.stars, v.ownedMask)[0]) return out;
      out = {Cmd::ShopBuy, g_shopSel};
      boughtToast(v, g_shopSel);
      break;
    case Act::Use:  out = {Cmd::StuffUse, g_shopSel}; break;
    case Act::Away: out = {Cmd::StuffAway, g_shopSel}; break;
    case Act::Place:
      stuffReset(Kind::Furniture, g_shopSel);
      goTo(Screen::Stuff, v.now);
      break;
  }
  return out;
}

// ── My Stuff ──────────────────────────────────────────────────────────────
namespace {
constexpr int kPrevY = 48, kPrevH = 94;
constexpr int kStuffCols = 5, kStuffTileW = 44, kStuffTileH = 40, kStuffGridY = 148;

void stuffTile(int n, int& x, int& y) {
  x = 3 + (n % kStuffCols) * 47;
  y = kStuffGridY + (n / kStuffCols) * 44;
}
void spotRect(int s, int& x, int& y, int& w, int& h) {
  w = 74; h = kPrevH - 22;
  x = 4 + s * 78;
  y = kPrevY + 4;
}

const char* stuffHint(const View& v) {
  static char s[48];
  switch (g_stuffTab) {
    case Kind::Toy:
      snprintf(s, sizeof s, "TAP A TOY TO PUT IT OUT OR AWAY");
      break;
    case Kind::Furniture:
      if (shop::valid(g_stuffSel)) {
        char nm[24];
        snprintf(nm, sizeof nm, "%s", shop::kItems[g_stuffSel].name);
        snprintf(s, sizeof s, shop::spotOf(v.look, g_stuffSel) >= 0 ? "TAP ITS SPOT TO PUT IT AWAY" : "TAP A SPOT FOR THE %s", nm);
      } else {
        snprintf(s, sizeof s, "PICK A THING, THEN TAP A SPOT");
      }
      break;
    default:
      snprintf(s, sizeof s, "TAP TO WEAR OR TAKE OFF");
      break;
  }
  return s;
}

void drawPreviewPet(M5Canvas& c, const View& v, int x, int feet, int scaleQ) {
  if (!packs::hasActivePet()) return;
  drawPetAtQ(c, x, feet, packs::PetState::Idle, v.now, scaleQ);
  const int cy = feet - (32 - 2) * scaleQ / 4;
  drawOutfit(c, v.look, x, cy, packs::PetState::Idle, v.now, scaleQ, false);
}
}  // namespace

void stuffReset(Kind tab, int sel, bool fromShop) {
  g_stuffFromShop = fromShop;
  g_stuffTab = tab;
  g_stuffSel = sel;
  g_toastUntil = 0;
}

void drawStuff(M5Canvas& c, const View& v) {
  c.fillScreen(kStuffBg);
  header(c, "MY STUFF");
  walletBadges(c, v, kW - 6, 6);
  drawTabs(c, g_stuffTab);

  // Preview: the pet in its outfit, or the room's three spots.
  c.fillRect(0, kPrevY, kW, kPrevH, lgfx::color565(250, 252, 255));
  c.fillRect(0, kPrevY + kPrevH - 18, kW, 18, lgfx::color565(222, 200, 160));
  c.drawFastHLine(0, kPrevY + kPrevH - 18, kW, kInk);
  c.drawFastHLine(0, kPrevY + kPrevH, kW, kInk);
  const int floorY = kPrevY + kPrevH - 10;
  if (g_stuffTab == Kind::Furniture) {
    const int cell = pixel_art::atlasCell(Atlas::Furniture);
    for (int s = 0; s < shop::kSpots; ++s) {
      int x, y, w, h;
      spotRect(s, x, y, w, h);
      const int i = v.look.spots[s];
      const bool hot = shop::valid(g_stuffSel) && i == g_stuffSel;
      c.drawRect(x, y, w, h, hot ? kHeart : kTileDim);
      if (shop::valid(i) && cell) {
        const int idx = pixel_art::atlasFind(Atlas::Furniture, shop::kItems[i].art);
        pixel_art::drawAtlasQ(c, Atlas::Furniture, idx, x + w / 2 - cell, y + h + 2 - cell * 2, 8);
      } else {
        label(c, "EMPTY", x + w / 2, y + h / 2, middle_center, false, kTileDim);
      }
      label(c, shop::spotName(s), x + w / 2, kPrevY + kPrevH - 8, middle_center, true);
    }
  } else if (g_stuffTab == Kind::Toy) {
    drawPreviewPet(c, v, kW / 2, floorY + 4, 5);
    int k = 0;
    for (int8_t t : v.look.toys)
      if (shop::valid(t)) drawShopArt(c, t, k++ ? kW - 40 : 40, floorY - 6, 1);
  } else {
    drawPreviewPet(c, v, kW / 2, floorY + 4, 5);
  }

  const int n = shop::countOfKind(g_stuffTab, v.ownedMask, true);
  if (!n) {
    char s[32];
    snprintf(s, sizeof s, "NO %s YET", shop::tabName(g_stuffTab));
    if (g_stuffTab == Kind::Furniture) snprintf(s, sizeof s, "NO ROOM THINGS YET");
    if (g_stuffTab == Kind::Glasses) snprintf(s, sizeof s, "NO GLASSES YET");
    if (g_stuffTab == Kind::Neck) snprintf(s, sizeof s, "NO NECKWEAR YET");
    label(c, s, kW / 2, kStuffGridY + 24);
    button(c, kW / 2 - 60, kStuffGridY + 44, 120, 30, "GO TO SHOP");
    return;
  }
  for (int k = 0; k < n; ++k) {
    const int i = shop::nthOfKind(g_stuffTab, k, v.ownedMask, true);
    int x, y;
    stuffTile(k, x, y);
    const bool on = isOn(v, i), sel = i == g_stuffSel;
    c.fillRect(x + 2, y + 2, kStuffTileW, kStuffTileH, kInk);
    c.fillRect(x, y, kStuffTileW, kStuffTileH, sel ? kPick : kWhite);
    c.drawRect(x, y, kStuffTileW, kStuffTileH, on ? kHeart : kInk);
    if (on) c.drawRect(x + 1, y + 1, kStuffTileW - 2, kStuffTileH - 2, kHeart);
    drawShopArt(c, i, x + kStuffTileW / 2, y + kStuffTileH / 2, 1);
    if (on) pixel_art::drawItem(c, Item::Heart, x + kStuffTileW - 7, y + 7, 1);
  }
  const int hy = kH - 16;
  label(c, toastShowing(v.now) ? g_toast : stuffHint(v), kW / 2, hy, middle_center, toastShowing(v.now),
        toastShowing(v.now) ? kHeart : kInk);
}

Command touchStuff(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  if (headerBackHit(x, y)) { goTo(g_stuffFromShop ? Screen::Shop : Screen::GameMenu, v.now); return out; }
  const int tab = tabHit(x, y);
  if (tab >= 0) { stuffReset((Kind)tab, -1, g_stuffFromShop); return out; }

  const int n = shop::countOfKind(g_stuffTab, v.ownedMask, true);
  if (!n) {
    if (inside(x, y, kW / 2 - 60, kStuffGridY + 44, 120, 30)) {
      g_shopTab = g_stuffTab;
      g_shopSel = shop::nthOfKind(g_shopTab, 0);
      goTo(Screen::Shop, v.now);
    }
    return out;
  }

  // Room: tap a spot to put the picked thing there, or to pick what stands there.
  if (g_stuffTab == Kind::Furniture) {
    for (int s = 0; s < shop::kSpots; ++s) {
      int sx, sy, w, h;
      spotRect(s, sx, sy, w, h);
      if (!inside(x, y, sx, sy, w, kPrevH - 4)) continue;
      const int there = v.look.spots[s];
      char msg[40];
      if (shop::valid(g_stuffSel) && there == g_stuffSel) {
        out = {Cmd::StuffAway, g_stuffSel};
        snprintf(msg, sizeof msg, "%s PUT AWAY", shop::kItems[g_stuffSel].name);
        toast(msg, v.now);
      } else if (shop::valid(g_stuffSel)) {
        out = {Cmd::StuffPlace, g_stuffSel, s};
        if (shop::valid(there)) snprintf(msg, sizeof msg, "%s PUT AWAY", shop::kItems[there].name);
        else snprintf(msg, sizeof msg, "PUT ON THE %s", shop::spotName(s));
        toast(msg, v.now);
      } else if (shop::valid(there)) {
        g_stuffSel = there;
      }
      return out;
    }
  }

  for (int k = 0; k < n; ++k) {
    int tx, ty;
    stuffTile(k, tx, ty);
    if (!inside(x, y, tx, ty, kStuffTileW, kStuffTileH)) continue;
    const int i = shop::nthOfKind(g_stuffTab, k, v.ownedMask, true);
    const shop::Item& it = shop::kItems[i];
    char msg[40], nm[24];
    snprintf(nm, sizeof nm, "%s", it.name);
    if (g_stuffTab == Kind::Furniture) {
      g_stuffSel = g_stuffSel == i ? -1 : i;
      return out;
    }
    g_stuffSel = i;
    if (isOn(v, i)) {
      out = {Cmd::StuffAway, i};
      snprintf(msg, sizeof msg, it.kind == Kind::Toy ? "%s PUT AWAY" : "%s OFF", nm);
    } else {
      out = {Cmd::StuffUse, i};
      const bool full = it.kind == Kind::Toy && shop::valid(v.look.toys[shop::kToySlots - 1]);
      if (full) snprintf(msg, sizeof msg, "%s WENT IN THE BOX", shop::kItems[v.look.toys[0]].name);
      else snprintf(msg, sizeof msg, it.kind == Kind::Toy ? "%s IS OUT" : "%s ON", nm);
    }
    toast(msg, v.now);
    return out;
  }
  return out;
}

}  // namespace pixel_app
