#pragma once
// Real-animal content for a species, keyed by pack id (gray_wolf, ...):
// facts and an optional recorded call, read from /fs/animals.
#include <stddef.h>
#include <stdint.h>
#include <M5Unified.h>

namespace animals {

int  factCount(const char* speciesId);
// Copies fact number (pick % count) into out. False if the species has none.
bool fact(const char* speciesId, uint32_t pick, char* out, size_t n);
bool habitatFact(const char* sceneId, char* out, size_t n);
// Plays the species' recorded call. False if there is no recording.
bool playCall(const char* speciesId);
bool hasCall(const char* speciesId);
// True for species known only from fossils (dinosaurs): no call exists.
bool isExtinct(const char* speciesId);
// Draws the album photo (animals/<id>.photo) with its top-left at x, y.
// False if there is none.
bool drawPhoto(M5Canvas& c, const char* speciesId, int x, int y);
// The photo's author and licence line. False if there is none.
bool photoCredit(const char* speciesId, char* out, size_t n);

}  // namespace animals
