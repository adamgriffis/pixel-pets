#pragma once
// Pet skins (design doc: "Random skins"). A skin is one of the species'
// real colour morphs (an alternate palette stored in the pack) plus a small
// per-pet colour jitter, so no two pets look exactly alike. Pure logic.
#include <stdint.h>

namespace skins {

constexpr int kMaxMorphs = 8;

// Weighted random morph. Morphs whose `avoid` flag is set (already on the
// device) are skipped unless every morph is taken. Returns 0..n-1.
int pickMorph(const uint8_t* weights, int n, uint32_t seed, const bool* avoid = nullptr);

// Copies `n` RGB565 colours from `in` to `out`, nudging hue (up to +-5
// degrees), saturation and brightness (up to +-5 %) by an amount fixed by
// `seed`. Seed 0 copies unchanged. Dark outline colours stay as they are.
void jitter(const uint16_t* in, uint16_t* out, int n, uint32_t seed);

// Colour helpers (exposed for tests).
void     toHsv(uint16_t c, float& h, float& s, float& v);
uint16_t fromHsv(float h, float s, float v);

}  // namespace skins
