#pragma once
// Pixel UI kit for the keychain-style pet screen (docs: "Pet screen UI
// plan"). Everything draws on a 1x grid with hard edges, navy ink and the
// Silkscreen 8 px font, and sizes itself from the canvas width so the same
// widgets work in portrait (240x320) and landscape (320x240).
#include <M5Unified.h>

namespace pixel_ui {

// Palette (RGB565 via lgfx::color565 at compile time).
constexpr uint16_t kInk      = lgfx::color565(0x1E, 0x28, 0x50);  // outlines, text, shadows
constexpr uint16_t kWhite    = lgfx::color565(0xFF, 0xFF, 0xFF);
constexpr uint16_t kCream    = lgfx::color565(0xFF, 0xF0, 0xB4);  // strip text
constexpr uint16_t kBar      = lgfx::color565(0xC4, 0xDE, 0xFF);  // bottom bar / panels
constexpr uint16_t kBarLine  = lgfx::color565(0x78, 0x96, 0xC8);
constexpr uint16_t kHeart    = lgfx::color565(0xE6, 0x3C, 0x50);
constexpr uint16_t kTrack    = lgfx::color565(0x3C, 0x46, 0x6E);
constexpr uint16_t kBattery  = lgfx::color565(0x78, 0xE6, 0x78);
constexpr uint16_t kBatteryLow = lgfx::color565(0xF0, 0x50, 0x40);
constexpr uint16_t kTileDim  = lgfx::color565(0x9A, 0xAA, 0xC4);

// Layout constants shared by the pet screen and its hit-testing.
constexpr int kStatusH = 14;
constexpr int kMeterH  = 10;
constexpr int kStripH  = 13;
int navHeight(const M5Canvas& c);   // 44 portrait, 40 landscape

// ── Text ─────────────────────────────────────────────────────────────────
void setFont(M5Canvas& c, bool bold = false);
// Text with a 1 px drop shadow; datum as in M5GFX (top_left, top_center, …).
void shadowText(M5Canvas& c, const char* s, int x, int y, uint16_t col = kWhite,
                uint16_t shadow = kInk, textdatum_t datum = top_left);
int  textWidth(M5Canvas& c, const char* s, bool bold = false);

// ── Icons (pixel bitmaps, drawn at 1x or 2x) ─────────────────────────────
enum class Icon : uint8_t {
  Heart, Menu, Info, Feed, Play, Clean, Sleep, Medicine,
  Games, Travel, Friends, Timer, Settings, Back,
  Basket, Music, Trophy, Camera, Steps,
};
void icon(M5Canvas& c, Icon which, int x, int y, uint16_t col, int scale = 1);
constexpr int kIconSize = 9;   // icons are 9x9 at 1x

// ── Widgets ──────────────────────────────────────────────────────────────
// Top bar over the scene: "4:21 PM" left, "80%" and a battery right.
void statusBar(M5Canvas& c, const char* timeText, int batteryPct, bool charging);

// Heart icon plus a segmented bar, `filled` of `segments` lit.
void heartMeter(M5Canvas& c, int x, int y, int filled, int segments = 16);

// Speech bubble with a tail at bottom-left of (x, y); optional heart after the text.
void bubble(M5Canvas& c, int x, int y, const char* text, bool withHeart);

// Full-width navy strip with one line of centred cream text.
void messageStrip(M5Canvas& c, int y, const char* text);

enum class Nav : int8_t { None = -1, Menu = 0, Care = 1, Info = 2 };
// Bottom bar at the canvas's bottom edge. `pressed` draws that cell sunk.
void navBar(M5Canvas& c, Nav pressed = Nav::None, const char* const labels[3] = nullptr);
Nav  navHit(const M5Canvas& c, int x, int y);

// A slide-up panel of up to 6 tiles (2 rows x 3) above the bottom bar.
struct Tile {
  Icon        icon;
  const char* label;
  bool        enabled;
};
// `progress` 0..1 animates the slide (1 = fully open).
void panel(M5Canvas& c, const char* title, const Tile* tiles, int count, float progress = 1.0f,
           int pressed = -1);
// Tile index under (x, y), -2 for the Back tab, -1 for nothing.
int  panelHit(const M5Canvas& c, int count, int x, int y);

}  // namespace pixel_ui
