#include "skins.h"
#include <math.h>

namespace skins {
namespace {
uint32_t mix(uint32_t v) {
  v ^= v >> 16; v *= 0x7feb352dU; v ^= v >> 15; v *= 0x846ca68bU; v ^= v >> 16;
  return v;
}
// -1..1 from a hash.
float unit(uint32_t h) { return ((int32_t)(h % 2001) - 1000) / 1000.0f; }
}  // namespace

int pickMorph(const uint8_t* w, int n, uint32_t seed, const bool* avoid) {
  if (n <= 1) return 0;
  bool allTaken = true;
  for (int i = 0; i < n; ++i) if (!(avoid && avoid[i])) allTaken = false;
  uint32_t total = 0;
  for (int i = 0; i < n; ++i) if (allTaken || !(avoid && avoid[i])) total += w[i] ? w[i] : 1;
  if (total == 0) return 0;
  uint32_t r = mix(seed) % total;
  for (int i = 0; i < n; ++i) {
    if (!allTaken && avoid && avoid[i]) continue;
    const uint32_t wi = w[i] ? w[i] : 1;
    if (r < wi) return i;
    r -= wi;
  }
  return 0;
}

void toHsv(uint16_t c, float& h, float& s, float& v) {
  const float r = ((c >> 11) & 31) / 31.0f, g = ((c >> 5) & 63) / 63.0f, b = (c & 31) / 31.0f;
  const float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b)), d = mx - mn;
  v = mx;
  s = mx > 0 ? d / mx : 0;
  if (d <= 0) { h = 0; return; }
  if (mx == r)      h = 60.0f * fmodf((g - b) / d, 6.0f);
  else if (mx == g) h = 60.0f * ((b - r) / d + 2.0f);
  else              h = 60.0f * ((r - g) / d + 4.0f);
  if (h < 0) h += 360.0f;
}

uint16_t fromHsv(float h, float s, float v) {
  s = s < 0 ? 0 : s > 1 ? 1 : s;
  v = v < 0 ? 0 : v > 1 ? 1 : v;
  h = fmodf(h, 360.0f); if (h < 0) h += 360.0f;
  const float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.0f, 2.0f) - 1)), m = v - c;
  float r = 0, g = 0, b = 0;
  if (h < 60)       { r = c; g = x; }
  else if (h < 120) { r = x; g = c; }
  else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; }
  else if (h < 300) { r = x; b = c; }
  else              { r = c; b = x; }
  const int R = (int)lroundf((r + m) * 31), G = (int)lroundf((g + m) * 63), B = (int)lroundf((b + m) * 31);
  return (uint16_t)((R << 11) | (G << 5) | B);
}

void jitter(const uint16_t* in, uint16_t* out, int n, uint32_t seed) {
  if (seed == 0) { for (int i = 0; i < n; ++i) out[i] = in[i]; return; }
  const uint32_t h = mix(seed ^ 0xa5a5a5a5U);
  const float dh = unit(h) * 5.0f;
  const float ds = 1.0f + unit(mix(h)) * 0.05f;
  const float dv = 1.0f + unit(mix(h + 1)) * 0.05f;
  for (int i = 0; i < n; ++i) {
    float H, S, V;
    toHsv(in[i], H, S, V);
    if (V < 0.36f) { out[i] = in[i]; continue; }   // outline, pupils
    out[i] = fromHsv(S > 0.12f ? H + dh : H, S * ds, V * dv);
  }
}

}  // namespace skins
