#pragma once
// Random pet names from a curated list (no random syllables, so no
// accidental rude words). Pure logic: native-testable.
#include <stddef.h>
#include <stdint.h>

namespace pet_names {

constexpr size_t kMaxLen = 16;      // including the NUL; titles fit too

int         count();
const char* at(int i);

// Picks a name for `seed` that isn't in `taken` (case-insensitive). About
// 1 in 20 names gets a title ("Sir Mochi"). Writes into out (>= kMaxLen).
// Rolling again with a new seed gives a new name.
void pick(uint32_t seed, const char* const* taken, int takenCount, char* out, size_t outLen);

}  // namespace pet_names
