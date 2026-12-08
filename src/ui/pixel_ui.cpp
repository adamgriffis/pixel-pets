#include "pixel_ui.h"
#include "font_silkscreen8.h"
#include "font_silkscreen_bold8.h"
#include "../storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace pixel_ui {

namespace {

// 9x9 icons, one string per row, '#' = ink pixel.
const char* const kIcons[][9] = {
  /* Heart */    {".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "...###...", "....#....", "........."},
  /* Menu */     {".........", "#########", "#########", ".........", "#########", "#########", ".........", "#########", "#########"},
  /* Info */     {"..#####..", ".##...##.", "##..#..##", "##.....##", "##..#..##", "##..#..##", "##..#..##", ".##...##.", "..#####.."},
  /* Feed */     {"....#....", "...#.....", "..#####..", ".#######.", "#########", "#########", "#########", ".#######.", "..##.##.."},
  /* Play */     {"..#####..", ".#..#..#.", "#...#...#", "#########", "#...#...#", "#...#...#", ".#..#..#.", "..#####..", "........."},
  /* Clean */    {"......##.", ".....##..", "....##...", "...##....", "..###....", ".#####...", "#######..", "#.#.#.#..", "........."},
  /* Sleep */    {"...######", "......##.", ".....##..", "....##...", "######...", "....####.", ".....##..", "....##...", "...####.."},
  /* Medicine */ {"...###...", "...###...", "...###...", "#########", "#########", "#########", "...###...", "...###...", "...###..."},
  /* Games */    {".........", ".#######.", "##.###.##", "#...#.#.#", "##.###.##", "#########", "##.....##", "#.......#", "........."},
  /* Travel */   {"...###...", "..#...#..", "..#.#.#..", "..#...#..", "...#.#...", "...#.#...", "....#....", "....#....", "#########"},
  /* Friends */  {".##...##.", "#..#.#..#", "#..#.#..#", ".##...##.", ".........", "####.####", "#..#.#..#", "#..#.#..#", "........."},
  /* Timer */    {"...###...", ".##...##.", "#...#...#", "#...#...#", "#...###.#", "#.......#", "#.......#", ".##...##.", "...###..."},
  /* Settings */ {"...#.#...", ".#######.", "###...###", ".#.....#.", ".#..#..#.", ".#.....#.", "###...###", ".#######.", "...#.#..."},
  /* Back */     {"....#....", "...##....", "..###....", ".########", "#########", ".########", "..###....", "...##....", "....#...."},
  /* Basket */   {"..#####..", ".#.....#.", "#.......#", "#########", "#.#.#.#.#", "##.#.#.##", ".#.#.#.#.", ".##.#.##.", "..#####.."},
  /* Music */    {"...######", "...######", "...#....#", "...#....#", "...#....#", ".###..###", "####.####", "####.####", ".##...##."},
  /* Trophy */   {"#########", "#.#####.#", "#.#####.#", ".#.###.#.", "..#####..", "...###...", "....#....", "...###...", "..#####.."},
  /* Camera */   {".........", "..###....", "#########", "#...#...#", "#..#.#..#", "#.#...#.#", "#..#.#..#", "#...#...#", "#########"},
  /* Steps */    {".........", ".###.....", ".###.....", ".####....", ".######..", ".#######.", "#########", "#########", "........."},
};

void segmentedRect(M5Canvas& c, int x, int y, int w, int h, uint16_t fill, uint16_t edge) {
  c.fillRect(x, y, w, h, fill);
  c.drawRect(x, y, w, h, edge);
}

}  // namespace

int navHeight(const M5Canvas& c) { return c.height() > c.width() ? 44 : 40; }

void setFont(M5Canvas& c, bool bold) {
  c.setFont(bold ? &SilkscreenBold8 : &Silkscreen8);
  c.setTextSize(1);
  c.setTextWrap(false);
}

int textWidth(M5Canvas& c, const char* s, bool bold) {
  setFont(c, bold);
  return c.textWidth(s);
}

void shadowText(M5Canvas& c, const char* s, int x, int y, uint16_t col, uint16_t shadow, textdatum_t datum) {
  c.setTextDatum(datum);
  c.setTextColor(shadow);
  c.drawString(s, x + 1, y + 1);
  c.setTextColor(col);
  c.drawString(s, x, y);
}

namespace {

const char* const kIconNames[] = {
  "care", "menu", "info", "feed", "play", "clean", "sleep", "medicine",
  "games", "travel", "friends", "timer", "settings", nullptr,
  "gather", nullptr, nullptr, "camera", nullptr,
};
constexpr int kIconCount = sizeof kIconNames / sizeof kIconNames[0];
// Painted icons: /fs/icons.pxit (18x18) and /fs/icons36.pxit (36x36), both in
// the tools/make_items.py format. They replace the 9x9 bitmaps wherever an
// icon is drawn at 2x (18 px) or 4x (36 px).
struct IconAtlas {
  const char* file;
  int         edge;
  bool        tried = false;
  uint16_t    pal[256] = {};
  uint8_t*    px[kIconCount] = {};
};
IconAtlas g_small{"icons.pxit", kIconSize * 2}, g_large{"icons36.pxit", kIconSize * 4};

void loadIconAtlas(IconAtlas& a) {
  a.tried = true;
  char path[48];
  snprintf(path, sizeof path, "%s/%s", kStorageRoot, a.file);
  FILE* f = fopen(path, "rb");
  if (!f) return;
  uint8_t h[8];
  char names[32][16];
  uint8_t raw[512];
  bool ok = fread(h, 1, 8, f) == 8 && memcmp(h, "PXIT", 4) == 0 && h[4] == 1 &&
            h[5] == a.edge && h[6] > 0 && h[6] <= 32 && h[7] > 0 &&
            fread(names, 16, h[6], f) == h[6] && fread(raw, 1, 2u * h[7], f) == 2u * h[7];
  for (int i = 0; ok && i < h[7]; ++i) a.pal[i + 1] = (uint16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
  // One slot per Icon, sized from the code, never from the file.
  const size_t cell = (size_t)a.edge * a.edge;
  uint8_t* buf = ok ? (uint8_t*)calloc(kIconCount, cell) : nullptr;
  uint8_t* tmp = ok ? (uint8_t*)malloc(cell) : nullptr;
  ok = buf && tmp;
  bool slot[kIconCount] = {};
  for (int j = 0; ok && j < h[6]; ++j) {
    ok = fread(tmp, 1, cell, f) == cell;
    for (int k = 0; ok && k < kIconCount; ++k)
      if (kIconNames[k] && strncmp(names[j], kIconNames[k], 16) == 0) {
        memcpy(buf + k * cell, tmp, cell);
        slot[k] = true;
      }
  }
  fclose(f);
  free(tmp);
  if (!ok) { free(buf); return; }
  for (int k = 0; k < kIconCount; ++k) a.px[k] = slot[k] ? buf + k * cell : nullptr;
}

void drawAtlasCell(M5Canvas& c, const IconAtlas& a, const uint8_t* px, int x, int y, uint16_t col, int s) {
  for (int r = 0; r < a.edge; ++r)
    for (int k = 0; k < a.edge;) {
      const uint8_t idx = px[r * a.edge + k];
      int run = 1;
      while (k + run < a.edge && px[r * a.edge + k + run] == idx) ++run;
      if (idx) c.fillRect(x + k * s, y + r * s, run * s, s, col == kTileDim ? col : a.pal[idx]);
      k += run;
    }
}

// Disabled tiles pass kTileDim: the painted icon then draws as a flat silhouette.
bool atlasIcon(M5Canvas& c, Icon which, int x, int y, uint16_t col, int scale) {
  if (scale < 2 || (int)which >= kIconCount) return false;
  for (IconAtlas* a : {&g_large, &g_small}) {
    const int s = scale * kIconSize / a->edge;
    if (s < 1) continue;
    if (!a->tried) loadIconAtlas(*a);
    if (!a->px[(int)which]) continue;
    drawAtlasCell(c, *a, a->px[(int)which], x, y, col, s);
    return true;
  }
  return false;
}

}  // namespace

void icon(M5Canvas& c, Icon which, int x, int y, uint16_t col, int scale) {
  if (atlasIcon(c, which, x, y, col, scale)) return;
  const char* const* rows = kIcons[(int)which];
  for (int r = 0; r < kIconSize; ++r) {
    const char* row = rows[r];
    for (int k = 0; k < kIconSize; ++k) {
      if (row[k] != '#') continue;
      int run = 1;
      while (k + run < kIconSize && row[k + run] == '#') ++run;
      c.fillRect(x + k * scale, y + r * scale, run * scale, scale, col);
      k += run - 1;
    }
  }
}

void statusBar(M5Canvas& c, const char* timeText, int batteryPct, bool charging) {
  const int W = c.width();
  setFont(c);
  shadowText(c, timeText, 5, 3);
  char pct[8];
  snprintf(pct, sizeof pct, "%d%%", batteryPct < 0 ? 0 : batteryPct > 100 ? 100 : batteryPct);
  // Battery: 13x7 body + 2x3 nub, fill proportional.
  const int bx = W - 19, by = 3;
  c.drawRect(bx + 1, by + 1, 13, 7, kInk);           // shadow
  c.drawRect(bx, by, 13, 7, kWhite);
  c.fillRect(bx + 13, by + 2, 2, 3, kWhite);
  int fw = (batteryPct * 9 + 50) / 100;
  if (fw > 0) c.fillRect(bx + 2, by + 2, fw, 3, batteryPct <= 15 ? kBatteryLow : kBattery);
  if (charging) c.fillRect(bx + 6, by + 1, 1, 5, kInk);
  shadowText(c, pct, bx - 4, 3, kWhite, kInk, top_right);
}

void heartMeter(M5Canvas& c, int x, int y, int filled, int segments) {
  icon(c, Icon::Heart, x + 1, y + 1, kInk);
  icon(c, Icon::Heart, x, y, kHeart);
  const int segW = 5, gap = 1;
  const int bx = x + 12;
  const int w = segments * (segW + gap) + 1;
  c.fillRect(bx, y, w, 9, kInk);
  for (int i = 0; i < segments; ++i) {
    c.fillRect(bx + 1 + i * (segW + gap), y + 1, segW, 7, i < filled ? kHeart : kTrack);
  }
}

void bubble(M5Canvas& c, int x, int y, const char* text, bool withHeart) {
  const int tw = textWidth(c, text, true);
  const int w = tw + 10 + (withHeart ? 12 : 0);
  const int h = 15;
  segmentedRect(c, x, y, w, h, kWhite, kInk);
  // Tail: a 4-step staircase under the left edge.
  for (int i = 0; i < 4; ++i) {
    c.drawFastHLine(x + 5, y + h - 1 + i, 6 - i * 2 > 0 ? 6 - i * 2 + 1 : 1, kWhite);
    c.drawPixel(x + 4, y + h - 1 + i, kInk);
    c.drawPixel(x + 5 + (6 - i * 2 > 0 ? 6 - i * 2 + 1 : 1), y + h - 1 + i, kInk);
  }
  c.drawFastHLine(x + 5, y + h - 1, 7, kWhite);
  c.setTextDatum(top_left);
  c.setTextColor(kInk);
  c.drawString(text, x + 5, y + 4);
  if (withHeart) icon(c, Icon::Heart, x + 5 + tw + 2, y + 3, kHeart);
}

void messageStrip(M5Canvas& c, int y, const char* text) {
  c.fillRect(0, y, c.width(), kStripH, kInk);
  setFont(c);
  shadowText(c, text, c.width() / 2, y + 3, kCream, 0x0000, top_center);
}

static const char* const kNavLabelsEn[3] = {"MENU", "CARE", "INFO"};

void navBar(M5Canvas& c, Nav pressed, const char* const labels[3]) {
  if (!labels) labels = kNavLabelsEn;
  const int W = c.width(), H = c.height(), nh = navHeight(c), y = H - nh;
  c.fillRect(0, y, W, nh, kBar);
  c.drawFastHLine(0, y, W, kInk);
  setFont(c);
  static const Icon icons[3] = {Icon::Menu, Icon::Heart, Icon::Info};
  for (int i = 0; i < 3; ++i) {
    const int x0 = i * W / 3, x1 = (i + 1) * W / 3, cx = (x0 + x1) / 2;
    if ((int)pressed == i) c.fillRect(x0, y + 1, x1 - x0, nh - 1, kBarLine);
    if (i) c.drawFastVLine(x0, y + 6, nh - 12, kBarLine);
    icon(c, icons[i], cx - kIconSize, y + 6, i == 1 ? kHeart : kInk, 2);
    c.setTextDatum(bottom_center);
    c.setTextColor(kInk);
    c.drawString(labels[i], cx, H - 3);
  }
}

Nav navHit(const M5Canvas& c, int x, int y) {
  if (y < c.height() - navHeight(c)) return Nav::None;
  int i = x * 3 / c.width();
  return i < 0 ? Nav::Menu : i > 2 ? Nav::Info : (Nav)i;
}

namespace {
struct PanelGeom { int x, y, w, h, tileW, tileH, top; };
PanelGeom panelGeom(const M5Canvas& c, int count, float progress) {
  PanelGeom g;
  const int rows = count > 3 ? 2 : 1;
  g.w = c.width();
  g.tileW = (g.w - 8) / 3;
  g.tileH = c.height() > c.width() ? 54 : 40;
  g.h = 18 + rows * (g.tileH + 4) + 4;
  g.x = 0;
  const int bottom = c.height() - navHeight(c);
  g.y = bottom - (int)(g.h * (progress < 0 ? 0 : progress > 1 ? 1 : progress));
  g.top = g.y + 18;
  return g;
}
}  // namespace

void panel(M5Canvas& c, const char* title, const Tile* tiles, int count, float progress,
           int pressed) {
  if (count > 6) count = 6;
  PanelGeom g = panelGeom(c, count, progress);
  const int bottom = c.height() - navHeight(c);
  c.setClipRect(0, 0, c.width(), bottom);
  c.fillRect(g.x, g.y, g.w, g.h, kBar);
  c.drawFastHLine(g.x, g.y, g.w, kInk);
  // Title + Back tab.
  setFont(c, true);
  c.setTextDatum(top_left);
  c.setTextColor(kInk);
  c.drawString(title, 6, g.y + 5);
  icon(c, Icon::Back, g.w - 16, g.y + 4, kInk);
  for (int i = 0; i < count; ++i) {
    const int col = i % 3, row = i / 3;
    const int tx = 4 + col * g.tileW, ty = g.top + row * (g.tileH + 4);
    const Tile& t = tiles[i];
    const uint16_t ink = t.enabled ? kInk : kTileDim;
    segmentedRect(c, tx + 1, ty, g.tileW - 2, g.tileH, i == pressed ? kBarLine : kWhite, ink);
    const int is = c.height() > c.width() ? 4 : 2;
    icon(c, t.icon, tx + g.tileW / 2 - kIconSize * is / 2, ty + 4, t.icon == Icon::Heart ? kHeart : ink, is);
    setFont(c);
    c.setTextDatum(bottom_center);
    c.setTextColor(ink);
    c.drawString(t.label, tx + g.tileW / 2, ty + g.tileH - 3);
  }
  c.clearClipRect();
}

int panelHit(const M5Canvas& c, int count, int x, int y) {
  if (count > 6) count = 6;
  PanelGeom g = panelGeom(c, count, 1.0f);
  if (y >= g.y && y < g.y + 18 && x >= g.w - 30) return -2;
  for (int i = 0; i < count; ++i) {
    const int col = i % 3, row = i / 3;
    const int tx = 4 + col * g.tileW, ty = g.top + row * (g.tileH + 4);
    if (x >= tx && x < tx + g.tileW && y >= ty && y < ty + g.tileH) return i;
  }
  return -1;
}

}  // namespace pixel_ui
