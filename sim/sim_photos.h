// Simulator stand-in for photo_store: camera photos kept in localStorage.
#pragma once
#include <M5GFX.h>
#include <stdint.h>

namespace sim_photos {
constexpr int kMax = 5;
uint8_t count();
// Keeps a 240x320 frame as the newest photo, dropping the oldest when full.
bool save(M5Canvas& frame);
void draw(M5Canvas& c, uint8_t i, int cx, int cy, float zoom);
void remove(uint8_t i);
}  // namespace sim_photos
