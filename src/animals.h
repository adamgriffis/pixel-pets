#pragma once
// Real-animal content for a species, keyed by pack id (gray_wolf, ...):
// facts and an optional recorded call, read from /fs/animals.
#include <stddef.h>
#include <stdint.h>

namespace animals {

int  factCount(const char* speciesId);
// Copies fact number (pick % count) into out. False if the species has none.
bool fact(const char* speciesId, uint32_t pick, char* out, size_t n);
bool habitatFact(const char* sceneId, char* out, size_t n);
// Plays the species' recorded call. False if there is no recording.
bool playCall(const char* speciesId);

}  // namespace animals
