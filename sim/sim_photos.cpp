#include "sim_photos.h"

#include <emscripten.h>
#include <vector>

EM_JS(int, js_load, (int i, uint8_t* out, int n), {
  var v = null;
  try { v = localStorage.getItem("pixelpets.photo" + i); } catch (e) {}
  if (!v) return 0;
  var s = atob(v);
  if (s.length != n) return 0;
  for (var k = 0; k < n; k++) HEAPU8[out + k] = s.charCodeAt(k);
  return 1;
});

EM_JS(void, js_store, (int i, const uint8_t* data, int n), {
  var key = "pixelpets.photo" + i;
  try {
    if (!data) { localStorage.removeItem(key); return; }
    var b = HEAPU8.subarray(data, data + n);
    var s = "";
    for (var k = 0; k < n; k += 8192) s += String.fromCharCode.apply(null, b.subarray(k, k + 8192));
    localStorage.setItem(key, btoa(s));
  } catch (e) {}
});

namespace sim_photos {
namespace {
// Full size: five photos are about 1 MB of base64, inside the localStorage quota.
constexpr int kPw = 240, kPh = 320, kBytes = kPw * kPh * 2;
std::vector<std::vector<uint16_t>> g_photos;  // newest first
bool g_loaded = false;

void load() {
  if (g_loaded) return;
  g_loaded = true;
  for (int i = 0; i < kMax; ++i) {
    std::vector<uint16_t> px(kPw * kPh);
    if (js_load(i, (uint8_t*)px.data(), kBytes)) g_photos.push_back(std::move(px));
  }
}

void persist() {
  for (int i = 0; i < kMax; ++i)
    js_store(i, i < (int)g_photos.size() ? (const uint8_t*)g_photos[i].data() : nullptr, kBytes);
}
}  // namespace

uint8_t count() { load(); return (uint8_t)g_photos.size(); }

bool save(M5Canvas& frame) {
  load();
  std::vector<uint16_t> px(kPw * kPh);
  for (int y = 0; y < kPh; ++y)
    for (int x = 0; x < kPw; ++x) px[y * kPw + x] = frame.readPixel(x, y);
  g_photos.insert(g_photos.begin(), std::move(px));
  if ((int)g_photos.size() > kMax) g_photos.pop_back();
  persist();
  return true;
}

void draw(M5Canvas& c, uint8_t i, int cx, int cy, float zoom) {
  load();
  if (i >= g_photos.size()) return;
  const uint16_t* px = g_photos[i].data();
  const int w = (int)(240 * zoom), h = (int)(320 * zoom);
  const int x0 = cx - w / 2, y0 = cy - h / 2;
  if (w >= kPw) {
    const int s = w / kPw;
    for (int y = 0; y < kPh; ++y)
      for (int x = 0; x < kPw; ++x) c.fillRect(x0 + x * s, y0 + y * s, s, s, px[y * kPw + x]);
    return;
  }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) c.drawPixel(x0 + x, y0 + y, px[(y * kPh / h) * kPw + x * kPw / w]);
}

void remove(uint8_t i) {
  load();
  if (i >= g_photos.size()) return;
  g_photos.erase(g_photos.begin() + i);
  persist();
}
}  // namespace sim_photos
