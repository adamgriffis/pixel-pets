#pragma once
// Where glasses and neckwear go on each species, measured on the first idle
// frame of its sheet (packs/src/<id>.png, 64x64 cell, pixel edges, so the
// middle of column 29 is 29.5). packs::followPoint() moves these with the
// head in every other frame. Hats need no table: they sit on the head top.
#include <string.h>

namespace wear {

struct Anchor {
  const char* species;
  float eyeX, eyeY;     // midpoint between the eyes
  float eyeSpan;        // eye centre to eye centre, in cell pixels
  float neckX, neckY;   // middle of the neck line (chin meets chest)
};

// Glasses art (packs/wear/eyewear.png) is drawn for eyes this far apart.
constexpr float kArtEyeSpan = 16.0f;
// Glasses and neckwear cells are 32 px; this row / column of the cell goes
// on the anchor.
constexpr float kGlassesRow = 16.0f, kNeckRow = 12.0f, kCellMid = 16.0f;

inline const Anchor& anchorFor(const char* species) {
  static const Anchor k[] = {
    {"gray_wolf",       29.5f, 25.5f, 16, 30.5f, 40.5f},
    {"arctic_wolf",     28.5f, 26.5f, 16, 28.5f, 40.5f},
    {"red_wolf",        31.5f, 28.5f, 14, 30.5f, 41.5f},
    {"garden_ant",      31.5f, 29.0f, 18, 31.5f, 44.5f},
    {"leafcutter_ant",  31.5f, 33.5f, 14, 31.5f, 45.5f},
    {"bufflehead_duck", 30.5f, 22.0f, 18, 31.5f, 36.0f},
    {"bearded_dragon",  29.5f, 24.5f, 20, 29.5f, 36.5f},
    {"prairie_dog",     30.5f, 20.5f, 20, 30.5f, 36.5f},
    {"brachiosaurus",   33.5f, 18.5f, 12, 40.5f, 40.5f},
    {"triceratops",     33.0f, 32.5f, 20, 33.0f, 46.5f},
    {"velociraptor",    25.5f, 21.5f, 15, 27.5f, 34.5f},
  };
  static const Anchor kDefault = {"", 32.0f, 26.0f, 16, 32.0f, 40.0f};
  if (species)
    for (const Anchor& a : k)
      if (strcmp(a.species, species) == 0) return a;
  return kDefault;
}

// Glasses size in quarters for a pet drawn at petScaleQ: the art is scaled so
// its lenses land on the eyes, rounded to a whole quarter, at least 3.
inline int glassesScaleQ(const Anchor& a, int petScaleQ) {
  int q = (int)(petScaleQ * a.eyeSpan / kArtEyeSpan + 0.5f);
  return q < 3 ? 3 : q;
}

}  // namespace wear
