// The coin shop (Screen::Shop): hats the pet wears and toys it keeps on the
// floor at home. Prices and rules are in games_logic.h, coins in wallet.h.
#include "pixel_internal.h"
#include "../games_logic.h"
#include <stdio.h>

namespace pixel_app {
using namespace pixel_ui;
using pixel_art::Item;

namespace {
constexpr int kW = 240;
constexpr int kTileW = 72, kTileH = 50;
constexpr int kPanelY = 252;
int g_sel = 0;
char g_toast[24] = "";
uint32_t g_toastUntil = 0;

void tileRect(int i, int& x, int& y) { x = 6 + (i % 3) * 78; y = 30 + (i / 3) * 54; }

void label(M5Canvas& c, const char* s, int x, int y, textdatum_t d = middle_center, bool bold = true,
           uint16_t col = kInk) {
  setFont(c, bold);
  c.setTextDatum(d);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

bool owned(const View& v, int i) { return v.ownedMask & (1u << i); }

// The action button's text for item i, and whether it can be pressed.
const char* actionFor(const View& v, int i, bool& enabled, char* buf, size_t n) {
  const games::ShopItem& it = games::kShop[i];
  enabled = true;
  if (owned(v, i)) {
    if (it.kind == games::Kind::Hat) return v.hat == i ? "TAKE OFF" : "WEAR";
    return v.toy == i ? "PUT AWAY" : "PUT OUT";
  }
  enabled = games::buyBlock(i, v.coins, v.ownedMask)[0] == 0;
  snprintf(buf, n, "BUY FOR %u", (unsigned)it.price);
  return buf;
}

void drawArt(M5Canvas& c, int i, int cx, int cy, int scale) {
  const games::ShopItem& it = games::kShop[i];
  if (it.kind == games::Kind::Hat) pixel_art::drawHat(c, it.art, cx, cy + 12 * scale, scale);
  else pixel_art::drawItem(c, (Item)it.art, cx, cy, scale);
}
}  // namespace

void coinBadge(M5Canvas& c, uint32_t coins, int right, int y) {
  char s[12];
  snprintf(s, sizeof s, "%lu", (unsigned long)coins);
  setFont(c, true);
  const int w = c.textWidth(s);
  c.setTextDatum(top_right);
  c.setTextColor(kInk);
  c.drawString(s, right, y + 2);
  pixel_art::drawItem(c, Item::Coin, right - w - 10, y + 5, 1);
  c.setTextDatum(top_left);   // callers carry on with top-left text
}

void shopReset() { g_sel = 0; g_toastUntil = 0; }

void drawShop(M5Canvas& c, const View& v) {
  c.fillScreen(lgfx::color565(255, 244, 214));
  header(c, "SHOP");
  coinBadge(c, v.coins, kW - 6, 6);
  for (int i = 0; i < games::kShopCount; ++i) {
    int x, y;
    tileRect(i, x, y);
    const bool sel = i == g_sel;
    c.fillRect(x + 2, y + 2, kTileW, kTileH, kInk);
    c.fillRect(x, y, kTileW, kTileH, sel ? lgfx::color565(255, 220, 120) : kWhite);
    c.drawRect(x, y, kTileW, kTileH, kInk);
    if (sel) c.drawRect(x + 1, y + 1, kTileW - 2, kTileH - 2, kInk);
    drawArt(c, i, x + kTileW / 2, y + 18, 1);
    const games::ShopItem& it = games::kShop[i];
    char s[12];
    if (owned(v, i)) {
      const bool on = it.kind == games::Kind::Hat ? v.hat == i : v.toy == i;
      label(c, on ? "ON" : "YOURS", x + kTileW / 2, y + 41, middle_center, true, on ? kHeart : kInk);
    } else {
      snprintf(s, sizeof s, "%u", (unsigned)it.price);
      pixel_art::drawItem(c, Item::Coin, x + kTileW / 2 - 12, y + 41, 1);
      label(c, s, x + kTileW / 2 - 2, y + 41, middle_left, true, v.coins >= it.price ? kInk : kTileDim);
    }
  }
  // Panel for the picked item.
  c.fillRect(0, kPanelY, kW, 320 - kPanelY, kBar);
  c.drawFastHLine(0, kPanelY, kW, kInk);
  drawArt(c, g_sel, 30, kPanelY + 30, 2);
  label(c, games::kShop[g_sel].name, 62, kPanelY + 14, middle_left);
  bool enabled;
  char buf[24];
  const char* act = actionFor(v, g_sel, enabled, buf, sizeof buf);
  button(c, 62, kPanelY + 28, 120, 28, act, false, enabled);
  if (!enabled) {
    const char* why = games::buyBlock(g_sel, v.coins, v.ownedMask);
    label(c, why, 62, kPanelY + 64, middle_left, false, kHeart);
  } else if ((int32_t)(g_toastUntil - v.now) > 0) {
    label(c, g_toast, 62, kPanelY + 64, middle_left, true, kHeart);
  } else if (!owned(v, g_sel)) {
    label(c, "PLAY GAMES TO EARN COINS", 62, kPanelY + 64, middle_left, false);
  }
}

Command touchShop(M5Canvas& c, const View& v, int x, int y, bool wasPressed) {
  (void)c;
  Command out;
  if (!wasPressed) return out;
  if (headerBackHit(x, y)) { goTo(Screen::GameMenu, v.now); return out; }
  for (int i = 0; i < games::kShopCount; ++i) {
    int tx, ty;
    tileRect(i, tx, ty);
    if (inside(x, y, tx, ty, kTileW, kTileH)) { g_sel = i; return out; }
  }
  if (!inside(x, y, 62, kPanelY + 28, 120, 28)) return out;
  bool enabled;
  char buf[24];
  actionFor(v, g_sel, enabled, buf, sizeof buf);
  if (!enabled) return out;
  const games::ShopItem& it = games::kShop[g_sel];
  const bool hat = it.kind == games::Kind::Hat;
  if (!owned(v, g_sel)) {
    out = {Cmd::ShopBuy, g_sel};
    snprintf(g_toast, sizeof g_toast, hat ? "LOOKS GREAT!" : "IT'S AT HOME NOW!");
    g_toastUntil = v.now + 2000;
  } else if (hat) {
    out = {Cmd::ShopWear, v.hat == g_sel ? -1 : g_sel};
  } else {
    out = {Cmd::ShopToy, v.toy == g_sel ? -1 : g_sel};
  }
  return out;
}

}  // namespace pixel_app
