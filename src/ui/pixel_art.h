#pragma once
// Bitmap art for the pixel UI: full-screen scene backgrounds (.pxsc files in
// /fs/scenes, built by tools/make_scene.py) and small item icons.
#include <M5Unified.h>

namespace pixel_art {

// ── Scenes ────────────────────────────────────────────────────────────────
enum class Tint : uint8_t { Day, Evening, Night, LightsOff };

void        scanScenes();                 // after storage::begin()
uint8_t     sceneCount();                 // day scenes only (no *_night)
const char* sceneId(uint8_t i);
const char* sceneName(uint8_t i);

// The child's chosen scene, or "" to follow the pet's home scene.
const char* chosenScene();
void        chooseScene(const char* id);
const char* homeSceneFor(const char* petId);

// Draws scene `id` with `tint` filling the canvas. Decodes into a PSRAM
// cache only when the id or tint changes. Falls back to a plain sky.
void drawScene(M5Canvas& c, const char* id, Tint tint);
// Small preview (for the travel picker): every `step`th pixel.
void drawSceneThumb(M5Canvas& c, const char* id, int x, int y, int step);

// ── Items ─────────────────────────────────────────────────────────────────
enum class Item : uint8_t {
  Apple, Berries, Fish, Meat, Leaf, Bug,
  Ball, PlushMouse, Teddy, Bone, Frisbee,
  Poop, Soap, Sponge, Sparkle, Drop, Zzz, Heart, Star, Coin,
  BowlEmpty, BowlFull, Stink, Gift,
  Count
};
// Centred on (cx, cy). Drawn from /fs/items.pxit (16x16, tools/make_items.py)
// when present, else from small built-in sketches. Sparkle and Stink animate.
void drawItem(M5Canvas& c, Item it, int cx, int cy, int scale = 2);

// Shop art atlases, in shop::Kind order: hats (24 px, brim on the bottom
// row), glasses and neckwear (32 px, centred on the eyes / neck line at row
// 12), toys (the 16 px item icons) and furniture (32 px, standing on the
// bottom row). Files /fs/{hats,eyewear,neckwear,items,furniture}.pxit.
enum class Atlas : uint8_t { Hats, Glasses, Neck, Toys, Furniture, Count };
// Cell index of `name` (the manifest's "order" id), or -1 when missing.
int  atlasFind(Atlas a, const char* name);
// Cell edge in pixels, 0 when the atlas file is missing.
int  atlasCell(Atlas a);
// Cell `i` with its top-left corner at (x0, y0), at scaleQ/4 (4 = 1x).
void drawAtlasQ(M5Canvas& c, Atlas a, int i, int x0, int y0, int scaleQ);

// Camera face filter: the species' ears, nose, beak, antennae or beard on a
// face centred at (cx, cy) that is faceW pixels wide.
void drawFaceFilter(M5Canvas& c, const char* speciesId, int cx, int cy, int faceW, uint32_t now);

}  // namespace pixel_art
