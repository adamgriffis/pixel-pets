#include "pixel_art.h"
#include "../storage.h"

#include <Preferences.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

namespace pixel_art {

static void* allocBig(size_t n) {
#if defined(ESP_PLATFORM)
  if (void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM)) return p;
#endif
  return malloc(n);
}

namespace {

constexpr int kMaxScenes = 16;
char     g_ids[kMaxScenes][25];
char     g_names[kMaxScenes][17];
uint8_t  g_count = 0;
char     g_chosen[25] = "";
bool     g_chosenLoaded = false;

// Decoded scene cache (byte-swapped RGB565, as pushImage expects).
uint16_t* g_buf = nullptr;
int       g_w = 0, g_h = 0;
char      g_bufId[25] = "";
Tint      g_bufTint = Tint::Day;
bool      g_bufOk = false;

struct Thumb { char id[25]; int step; uint16_t* px; int w, h; };
Thumb g_thumbs[8] = {};

String scenePath(const char* id) { return String(kStorageRoot) + "/scenes/" + id + ".pxsc"; }

uint16_t tintColour(uint16_t c, Tint t) {
  int r = (c >> 11) << 3, g = ((c >> 5) & 0x3F) << 2, b = (c & 0x1F) << 3;
  switch (t) {
    case Tint::Day: return c;
    case Tint::Evening: r = r * 85 / 100 + 30; g = g * 70 / 100 + 10; b = b * 70 / 100 + 18; break;
    case Tint::Night:   r = r * 30 / 100;      g = g * 34 / 100;      b = b * 55 / 100 + 18; break;
    case Tint::LightsOff: r = r * 18 / 100;    g = g * 20 / 100;      b = b * 38 / 100 + 12; break;
  }
  if (r > 255) r = 255;
  if (g > 255) g = 255;
  if (b > 255) b = 255;
  return lgfx::color565(r, g, b);
}

inline uint16_t swap16(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

struct SceneFile {
  FILE* f = nullptr;
  int w = 0, h = 0, palLen = 0;
  uint16_t pal[256];
  long pixelOffset = 0;
  ~SceneFile() { if (f) fclose(f); }
  bool open(const char* id) {
    String p = scenePath(id);
    f = fopen(p.c_str(), "rb");
    if (!f) return false;
    uint8_t hdr[12];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "PXSC", 4) != 0 || hdr[4] != 1) return false;
    w = hdr[6] | (hdr[7] << 8);
    h = hdr[8] | (hdr[9] << 8);
    palLen = hdr[10] | (hdr[11] << 8);
    if (w <= 0 || h <= 0 || w > 480 || h > 480 || palLen < 1 || palLen > 256) return false;
    uint8_t raw[512];
    if (fread(raw, 1, 2u * palLen, f) != 2u * palLen) return false;
    for (int i = 0; i < palLen; ++i) pal[i] = (uint16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
    pixelOffset = ftell(f);
    return true;
  }
};

bool decode(const char* id, Tint tint) {
  SceneFile sf;
  if (!sf.open(id)) return false;
  if (!g_buf || g_w != sf.w || g_h != sf.h) {
    free(g_buf);
    const size_t px = (size_t)sf.w * sf.h;
    if (px > 480u * 480u) return false;
    g_buf = (uint16_t*)allocBig(px * 2);
    if (!g_buf) return false;
    g_w = sf.w; g_h = sf.h;
  }
  uint16_t lut[256];
  for (int i = 0; i < sf.palLen; ++i) lut[i] = swap16(tintColour(sf.pal[i], tint));
  uint8_t row[480];
  for (int y = 0; y < sf.h; ++y) {
    if (fread(row, 1, sf.w, sf.f) != (size_t)sf.w) return false;
    uint16_t* dst = g_buf + y * sf.w;
    for (int x = 0; x < sf.w; ++x) dst[x] = lut[row[x] < sf.palLen ? row[x] : 0];
  }
  return true;
}

void loadChosen() {
  if (g_chosenLoaded) return;
  g_chosenLoaded = true;
  Preferences p;
  if (p.begin("pixel", true)) {
    String s = p.getString("scn", "");
    strncpy(g_chosen, s.c_str(), sizeof g_chosen - 1);
    p.end();
  }
}

}  // namespace

void scanScenes() {
  g_count = 0;
  String dir = String(kStorageRoot) + "/scenes";
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (dirent* e = readdir(d)) {
    const char* n = e->d_name;
    size_t len = strlen(n);
    if (len < 6 || len > 29 || strcmp(n + len - 5, ".pxsc") != 0) continue;
    if (len > 11 && strncmp(n + len - 11, "_night", 6) == 0) continue;
    if (strncmp(n, "room_", 5) == 0) continue;   // indoor rooms for care actions
    if (g_count >= kMaxScenes) break;
    memcpy(g_ids[g_count], n, len - 5);
    g_ids[g_count][len - 5] = 0;
    // Display name: id with '_' → ' ', upper-cased (the pixel font is caps).
    size_t k = 0;
    for (; k < sizeof g_names[0] - 1 && g_ids[g_count][k]; ++k) {
      char ch = g_ids[g_count][k];
      g_names[g_count][k] = ch == '_' ? ' ' : (ch >= 'a' && ch <= 'z') ? ch - 32 : ch;
    }
    g_names[g_count][k] = 0;
    ++g_count;
  }
  closedir(d);
  // Stable order.
  for (int i = 1; i < g_count; ++i)
    for (int j = i; j > 0 && strcmp(g_ids[j - 1], g_ids[j]) > 0; --j) {
      char t[25]; strcpy(t, g_ids[j]); strcpy(g_ids[j], g_ids[j - 1]); strcpy(g_ids[j - 1], t);
      char u[17]; strcpy(u, g_names[j]); strcpy(g_names[j], g_names[j - 1]); strcpy(g_names[j - 1], u);
    }
  Serial.printf("[pixel] %u scene(s)\n", g_count);
}

uint8_t     sceneCount()          { return g_count; }
const char* sceneId(uint8_t i)    { return i < g_count ? g_ids[i] : ""; }
const char* sceneName(uint8_t i)  { return i < g_count ? g_names[i] : ""; }

const char* chosenScene() { loadChosen(); return g_chosen; }

void chooseScene(const char* id) {
  loadChosen();
  strncpy(g_chosen, id ? id : "", sizeof g_chosen - 1);
  Preferences p;
  if (p.begin("pixel", false)) { p.putString("scn", g_chosen); p.end(); }
}

const char* homeSceneFor(const char* petId) {
  if (!petId) return "meadow";
  if (strstr(petId, "tricera") || strstr(petId, "raptor") || strstr(petId, "saurus")) return "dino_valley";
  if (strstr(petId, "ant"))     return "garden";
  if (strstr(petId, "dragon"))  return "desert";
  if (strstr(petId, "duck"))    return "pond";
  if (strstr(petId, "prairie")) return "prairie";
  return "meadow";
}

void drawScene(M5Canvas& c, const char* id, Tint tint) {
  // A dedicated night painting beats a tinted day one.
  char want[25];
  Tint useTint = tint;
  strncpy(want, id, sizeof want - 1); want[sizeof want - 1] = 0;
  if (tint == Tint::Night || tint == Tint::LightsOff) {
    char night[32];
    snprintf(night, sizeof night, "%s_night", id);
    FILE* f = fopen(scenePath(night).c_str(), "rb");
    if (f) {
      fclose(f);
      strncpy(want, night, sizeof want - 1);
      useTint = Tint::Day;
    }
  }
  if (!g_bufOk || strcmp(g_bufId, want) != 0 || g_bufTint != useTint) {
    g_bufOk = decode(want, useTint);
    strncpy(g_bufId, want, sizeof g_bufId - 1);
    g_bufTint = useTint;
  }
  if (g_bufOk) {
    c.pushImage(0, 0, g_w, g_h, g_buf);
  } else {
    c.fillScreen(tint == Tint::Day ? lgfx::color565(120, 196, 255) : lgfx::color565(22, 28, 66));
    c.fillRect(0, c.height() * 2 / 3, c.width(), c.height() / 3,
               tint == Tint::Day ? lgfx::color565(94, 170, 72) : lgfx::color565(40, 70, 50));
  }
}

void drawSceneThumb(M5Canvas& c, const char* id, int x, int y, int step) {
  Thumb* t = nullptr;
  for (auto& th : g_thumbs) if (th.px && th.step == step && strcmp(th.id, id) == 0) { t = &th; break; }
  if (!t) {
    Thumb* slot = &g_thumbs[0];
    for (auto& th : g_thumbs) if (!th.px) { slot = &th; break; }
    free(slot->px); slot->px = nullptr;
    SceneFile sf;
    if (!sf.open(id)) return;
    slot->w = sf.w / step; slot->h = sf.h / step;
    slot->px = (uint16_t*)allocBig((size_t)slot->w * slot->h * 2);
    if (!slot->px) return;
    uint8_t row[480];
    for (int ty = 0; ty < slot->h; ++ty) {
      fseek(sf.f, sf.pixelOffset + (long)ty * step * sf.w, SEEK_SET);
      if (fread(row, 1, sf.w, sf.f) != (size_t)sf.w) break;
      for (int tx = 0; tx < slot->w; ++tx) slot->px[ty * slot->w + tx] = swap16(sf.pal[row[tx * step] % sf.palLen]);
    }
    strncpy(slot->id, id, sizeof slot->id - 1);
    slot->step = step;
    t = slot;
  }
  c.pushImage(x, y, t->w, t->h, t->px);
}

// ── Items: code-drawn 12x12 icons (replaced by the Codex item atlas later) ──
namespace {
// Palette letters: k ink, w white, r red, R dark red, g green, d dark green,
// y yellow, o orange, n brown, N dark brown, b blue, l light blue, p pink,
// s grey, P purple.
uint16_t pc(char ch) {
  switch (ch) {
    case 'k': return lgfx::color565(0x1E, 0x28, 0x50);
    case 'w': return lgfx::color565(255, 255, 255);
    case 'r': return lgfx::color565(230, 60, 70);
    case 'R': return lgfx::color565(160, 30, 50);
    case 'g': return lgfx::color565(110, 200, 80);
    case 'd': return lgfx::color565(50, 130, 60);
    case 'y': return lgfx::color565(255, 214, 64);
    case 'o': return lgfx::color565(250, 150, 50);
    case 'n': return lgfx::color565(150, 96, 52);
    case 'N': return lgfx::color565(100, 60, 34);
    case 'b': return lgfx::color565(70, 130, 230);
    case 'l': return lgfx::color565(170, 220, 255);
    case 'p': return lgfx::color565(255, 150, 190);
    case 's': return lgfx::color565(170, 175, 190);
    case 'P': return lgfx::color565(150, 90, 200);
    default:  return 0;
  }
}
const char* const kItems[(int)Item::Count][12] = {
  /* Apple */  {".....dd.....", "....d.......", "..rrrkrrr...", ".rrrrrrrrrr.", "rrwrrrrrrrrr", "rwrrrrrrrrrr", "rrrrrrrrrrrr", "rrrrrrrrrrRr", ".rrrrrrrrRr.", ".rrrrrrrRRr.", "..rrRRRRRr..", "...rr..rr..."},
  /* Berries */{"......dd....", ".....d......", "...PP.PP....", "..PwPPPwP...", "..PPPPPPP...", "...PP.PP....", ".PP.PP.PP...", "PwPPwPPwPP..", "PPPPPPPPPP..", ".PP.PP.PP...", "............", "............"},
  /* Fish */   {"............", "............", "...bbbbb....", "..bbbbbbbb.b", ".bkbbbbbbbbb", "bbbbbbblbbbb", "bbbllllllbbb", ".bbbbbbbbb.b", "..bbbbbbb...", "...bbbbb....", "............", "............"},
  /* Meat */   {"............", "...nnnnn....", "..nrrrrrn...", ".nrrprrrrn..", ".nrrrrrrrn..", ".nrrrrrprn..", "..nrrrrrnww.", "...nnnnnwwww", "........ww.w", "............", "............", "............"},
  /* Leaf */   {"..........d.", ".......ggd..", ".....gggd...", "...ggggdg...", "..gggdggg...", ".ggdgggg....", ".gdgggg.....", ".dgggg......", "d.gg........", "d...........", "............", "............"},
  /* Bug */    {"............", "...k...k....", "....k.k.....", "...kkkkk....", "..kgggggk...", "k.gggkggg.k.", ".kggkkkggk..", "k.gggkggg.k.", "..kgggggk...", "...kkkkk....", "............", "............"},
  /* Ball */   {"...rrrrrr...", "..rrwwrrrr..", ".rrwwrrrrrr.", "rrrrrrrrrrrr", "rrrrrrrrrrrr", "wwwwwwwwwwww", "wwwwwwwwwwww", "rrrrrrrrrrrr", "rrrrrrrrrrRr", ".rrrrrrrrRr.", "..rrrrrrRr..", "...rrrrrr..."},
  /* PlushMouse */{"............", ".ss.........", "spps........", "sss.sssss...", "..sssssssss.", ".skssssssss.", "sssssssssss.", ".ppsssssss..", "......s.s.pp", "..........p.", "............", "............"},
  /* Teddy */  {".nn....nn...", "nNn....nNn..", ".nnnnnnnn...", ".nknnnnkn...", ".nnnNNnnn...", "..nnkknn....", "nnnnnnnnnn..", "n.nnnnnn.n..", "..nnnnnn....", "..nn..nn....", ".Nnn..nnN...", "............"},
  /* Bone */   {"............", "ww......ww..", "www....www..", ".wwwwwwww...", ".wwwwwwww...", "www....www..", "ww......ww..", "............", "............", "............", "............", "............"},
  /* Frisbee */{"............", "............", "...oooooo...", ".oooyyyyooo.", "ooyyyyyyyyoo", "oyyyyyyyyyyo", "ooyyyyyyyyoo", ".oooooooooo.", "...oooooo...", "............", "............", "............"},
  /* Poop */   {".....n......", "....nn......", "...nnnn.....", "..nNnnnn....", "..nnnnnn....", ".nnNnnnnn...", ".nnnnnNnn...", "nnnNnnnnnn..", "nnnnnnnnNn..", ".nnnnnnnn...", "............", "............"},
  /* Soap */   {"............", "....lll.....", "...lwwll....", "..lw...ll...", "..l.....l...", "..l.....l...", "..ll...ll...", "...llll.l...", "....lll.....", "............", "............", "............"},
  /* Sponge */ {"............", "............", ".yyyyyyyyy..", ".yoyyyoyyy..", ".yyyyyyyoy..", ".yyoyyyyyy..", ".gggggggggg.", ".dddddddddd.", "............", "............", "............", "............"},
  /* Sparkle */{".....y......", ".....y......", ".....y......", "....yyy.....", "yyyyywyyyyy.", "....yyy.....", ".....y......", ".....y......", ".....y......", "............", "............", "............"},
  /* Drop */   {".....b......", ".....b......", "....bbb.....", "....bbb.....", "...bblbb....", "...blbbb....", "...bbbbb....", "....bbb.....", "............", "............", "............", "............"},
  /* Zzz */    {"kkkkkk......", "....k.......", "...k........", "..k.........", ".k..........", "kkkkkk......", "......kkkk..", "........k...", ".......k....", "......kkkk..", "............", "............"},
  /* Heart */  {"............", ".rr...rr....", "rwrr.rrrr...", "rwrrrrrrr...", "rrrrrrrrr...", ".rrrrrrr....", "..rrrrr.....", "...rrr......", "....r.......", "............", "............", "............"},
  /* Star */   {".....y......", "....yyy.....", "....yyy.....", "yyyyyyyyyyy.", ".yyyyyyyyy..", "..yyyyyyy...", "..yyyyyyy...", ".yyy...yyy..", ".yy.....yy..", "............", "............", "............"},
  /* Coin */   {"...oooooo...", "..oyyyyyyo..", ".oyyoyyyyyo.", ".oyyoyyyyyo.", ".oyyoyyyyyo.", ".oyyoyyyyyo.", ".oyyyyyyyyo.", "..oyyyyyyo..", "...oooooo...", "............", "............", "............"},
  /* BowlEmpty */{"............", "............", "............", "............", "............", "kkkkkkkkkkkk", "kbbbbbbbbbbk", ".kbbbbbbbbk.", ".kblbbbbbbk.", "..kbbbbbbk..", "...kkkkkk...", "............"},
  /* BowlFull */ {"............", "............", "...nnonn....", "..nonnnon...", ".nnnonnnnn..", "kkkkkkkkkkkk", "kbbbbbbbbbbk", ".kbbbbbbbbk.", ".kblbbbbbbk.", "..kbbbbbbk..", "...kkkkkk...", "............"},
  /* Stink */    {"............", "...g..g.....", "..g..g......", "...g..g.....", "..g..g......", "............", "............", "............", "............", "............", "............", "............"},
  /* Gift */     {"..yy..yy....", "...yyyy.....", "kkkkyykkkkk.", "kPPPyyPPPPk.", "kyyyyyyyyyk.", "kkkkyykkkkk.", ".kPPyyPPPk..", ".kPPyyPPPk..", ".kPPyyPPPk..", ".kPPyyPPPk..", ".kkkkkkkkk..", "............"},
};

// Atlas names per Item; two names = two animation frames.
const char* const kAtlasNames[(int)Item::Count][2] = {
  {"apple", nullptr}, {"berries", nullptr}, {"fish", nullptr}, {"meat", nullptr},
  {"leaf", nullptr}, {"bug", nullptr}, {"ball", nullptr}, {"plush_mouse", nullptr},
  {"teddy", nullptr}, {"bone", nullptr}, {"frisbee", nullptr}, {"poop", nullptr},
  {"soap_bubble", nullptr}, {"sponge", nullptr}, {"sparkle_1", "sparkle_2"},
  {"water_drop", nullptr}, {"zzz", nullptr}, {"heart_small", nullptr}, {"star", nullptr},
  {"coin", nullptr}, {"bowl_empty", nullptr}, {"bowl_full", nullptr},
  {"stink_cloud_1", "stink_cloud_2"}, {"gift", nullptr},
};

struct ItemAtlas {
  bool     tried = false, ok = false;
  uint8_t  size = 0, count = 0;
  uint16_t pal[256] = {};
  uint8_t* px = nullptr;
  int8_t   slot[(int)Item::Count][2];
} g_atlas;

void loadAtlas() {
  g_atlas.tried = true;
  memset(g_atlas.slot, -1, sizeof g_atlas.slot);
  String path = String(kStorageRoot) + "/items.pxit";
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return;
  uint8_t h[8];
  char names[64][16];
  bool ok = fread(h, 1, 8, f) == 8 && memcmp(h, "PXIT", 4) == 0 && h[4] == 1 &&
            h[5] >= 8 && h[5] <= 32 && h[6] > 0 && h[6] <= 64 && h[7] > 0;
  if (ok) ok = fread(names, 16, h[6], f) == h[6];
  uint8_t raw[512];
  if (ok) ok = fread(raw, 1, 2u * h[7], f) == 2u * h[7];
  if (ok) {
    for (int i = 0; i < h[7]; ++i) g_atlas.pal[i + 1] = (uint16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
    const size_t n = (size_t)h[6] * h[5] * h[5];
    g_atlas.px = (uint8_t*)allocBig(n);
    ok = g_atlas.px && fread(g_atlas.px, 1, n, f) == n;
  }
  fclose(f);
  if (!ok) { free(g_atlas.px); g_atlas.px = nullptr; return; }
  g_atlas.size = h[5];
  g_atlas.count = h[6];
  for (int it = 0; it < (int)Item::Count; ++it)
    for (int k = 0; k < 2; ++k) {
      const char* want = kAtlasNames[it][k];
      for (int j = 0; want && j < g_atlas.count; ++j)
        if (strncmp(names[j], want, 16) == 0) { g_atlas.slot[it][k] = (int8_t)j; break; }
    }
  g_atlas.ok = true;
}
}  // namespace

void drawItem(M5Canvas& c, Item it, int cx, int cy, int scale) {
  if ((int)it >= (int)Item::Count) return;
  if (!g_atlas.tried) loadAtlas();
  if (g_atlas.ok && g_atlas.slot[(int)it][0] >= 0) {
    int k = 0;
    if (g_atlas.slot[(int)it][1] >= 0 && (millis() / 220) % 2) k = 1;
    const int n = g_atlas.size;
    const uint8_t* px = g_atlas.px + (size_t)g_atlas.slot[(int)it][k] * n * n;
    const int x0 = cx - n * scale / 2, y0 = cy - n * scale / 2;
    for (int y = 0; y < n; ++y) {
      int x = 0;
      while (x < n) {
        const uint8_t idx = px[y * n + x];
        int run = 1;
        while (x + run < n && px[y * n + x + run] == idx) ++run;
        if (idx) c.fillRect(x0 + x * scale, y0 + y * scale, run * scale, scale, g_atlas.pal[idx]);
        x += run;
      }
    }
    return;
  }
  const char* const* rows = kItems[(int)it];
  const int x0 = cx - 6 * scale, y0 = cy - 6 * scale;
  for (int y = 0; y < 12; ++y) {
    for (int x = 0; x < 12; ++x) {
      const char ch = rows[y][x];
      if (ch == '.' || !ch) continue;
      c.fillRect(x0 + x * scale, y0 + y * scale, scale, scale, pc(ch));
    }
  }
}

// ── Shop atlases (hats, glasses, neckwear, toys, furniture) ────────────────
namespace {
constexpr int kMaxAtlasCells = 64;
struct ShopAtlas {
  bool     tried = false;
  uint8_t  size = 0, count = 0;
  char     names[kMaxAtlasCells][16] = {};
  uint16_t pal[256] = {};
  uint8_t* px = nullptr;
} g_shopAtlas[(int)Atlas::Count];

ShopAtlas& loadShopAtlas(Atlas which) {
  ShopAtlas& a = g_shopAtlas[(int)which];
  if (a.tried) return a;
  a.tried = true;
  static const char* const kFiles[(int)Atlas::Count] = {
    "/hats.pxit", "/eyewear.pxit", "/neckwear.pxit", "/items.pxit", "/furniture.pxit"};
  String path = String(kStorageRoot) + kFiles[(int)which];
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return a;
  uint8_t h[8];
  uint8_t raw[512];
  bool ok = fread(h, 1, 8, f) == 8 && memcmp(h, "PXIT", 4) == 0 && h[4] == 1 &&
            h[5] >= 8 && h[5] <= 32 && h[6] > 0 && h[6] <= kMaxAtlasCells && h[7] > 0 &&
            fread(a.names, 16, h[6], f) == h[6] && fread(raw, 1, 2u * h[7], f) == 2u * h[7];
  const size_t n = ok ? (size_t)h[6] * h[5] * h[5] : 0;
  uint8_t* px = ok ? (uint8_t*)allocBig(n) : nullptr;
  ok = px && fread(px, 1, n, f) == n;
  fclose(f);
  if (!ok) { free(px); return a; }
  for (int i = 0; i < h[7]; ++i) a.pal[i + 1] = (uint16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
  a.px = px;
  a.size = h[5];
  a.count = h[6];
  return a;
}
}  // namespace

int atlasFind(Atlas which, const char* name) {
  if ((int)which >= (int)Atlas::Count || !name) return -1;
  const ShopAtlas& a = loadShopAtlas(which);
  for (int i = 0; i < a.count; ++i)
    if (strncmp(a.names[i], name, 15) == 0) return i;
  return -1;
}

int atlasCell(Atlas which) {
  if ((int)which >= (int)Atlas::Count) return 0;
  const ShopAtlas& a = loadShopAtlas(which);
  return a.px ? a.size : 0;
}

void drawAtlasQ(M5Canvas& c, Atlas which, int i, int x0, int y0, int scaleQ) {
  if ((int)which >= (int)Atlas::Count || scaleQ <= 0) return;
  const ShopAtlas& a = loadShopAtlas(which);
  if (!a.px || i < 0 || i >= a.count) return;
  const int n = a.size;
  const uint8_t* px = a.px + (size_t)i * n * n;
  auto edge = [&](int k) { return k * scaleQ / 4; };
  for (int y = 0; y < n; ++y) {
    const int ry = edge(y), rh = edge(y + 1) - ry;
    if (rh <= 0) continue;
    for (int x = 0; x < n;) {
      const uint8_t idx = px[y * n + x];
      int run = 1;
      while (x + run < n && px[y * n + x + run] == idx) ++run;
      if (idx) {
        const int rx = edge(x), rw = edge(x + run) - rx;
        if (rw > 0) c.fillRect(x0 + rx, y0 + ry, rw, rh, a.pal[idx]);
      }
      x += run;
    }
  }
}

// ── Camera face filter ──────────────────────────────────────────────────────
namespace {

struct FilterColors { uint16_t main, inner, nose, line; };

// One place maps species to filter colours, so pet skins can retint later.
FilterColors filterColors(const char* id) {
  auto C = [](uint8_t r, uint8_t g, uint8_t b) { return lgfx::color565(r, g, b); };
  const uint16_t ink = C(0x1A, 0x1C, 0x2C);
  if (!id) id = "";
  if (strstr(id, "tricera")) return {C(0x7A, 0x9A, 0x48), C(0xD8, 0x7A, 0x3A), C(0xF4, 0xEC, 0xD0), ink};
  if (strstr(id, "raptor"))  return {C(0x9A, 0x6A, 0x42), C(0xF0, 0xDC, 0xB4), ink, ink};
  if (strstr(id, "saurus"))  return {C(0x7E, 0x92, 0xA8), C(0xD8, 0xE2, 0xEA), ink, ink};
  if (strstr(id, "arctic"))  return {C(0xF4, 0xF6, 0xFA), C(0xF2, 0xB8, 0xC6), ink, ink};
  if (strstr(id, "red_wolf"))return {C(0xC0, 0x66, 0x3A), C(0xF2, 0xB8, 0xA0), ink, ink};
  if (strstr(id, "wolf"))    return {C(0x8A, 0x8E, 0x9A), C(0xF2, 0xB8, 0xC6), ink, ink};
  if (strstr(id, "prairie")) return {C(0xC8, 0x96, 0x5A), C(0xF0, 0xC0, 0xA0), C(0x6A, 0x3C, 0x2A), ink};
  if (strstr(id, "duck"))    return {C(0x88, 0x96, 0xB4), C(0x5A, 0x66, 0x80), ink, ink};
  if (strstr(id, "leafcut")) return {C(0xA8, 0x44, 0x22), C(0xE0, 0x80, 0x50), ink, ink};
  if (strstr(id, "ant"))     return {C(0x2A, 0x2A, 0x34), C(0x60, 0x60, 0x70), ink, ink};
  if (strstr(id, "dragon"))  return {C(0xD8, 0xA2, 0x58), C(0xF0, 0xD0, 0x90), ink, ink};
  return {C(0x8A, 0x8E, 0x9A), C(0xF2, 0xB8, 0xC6), ink, ink};
}

void outlinedTri(M5Canvas& c, int x0, int y0, int x1, int y1, int x2, int y2, uint16_t fill, uint16_t line) {
  c.fillTriangle(x0, y0, x1, y1, x2, y2, fill);
  c.drawTriangle(x0, y0, x1, y1, x2, y2, line);
}

void thickLine(M5Canvas& c, int x0, int y0, int x1, int y1, int t, uint16_t col) {
  for (int d = -t / 2; d <= t / 2; ++d) {
    c.drawLine(x0 + d, y0, x1 + d, y1, col);
    c.drawLine(x0, y0 + d, x1, y1 + d, col);
  }
}

}  // namespace

void drawFaceFilter(M5Canvas& c, const char* id, int cx, int cy, int faceW, uint32_t now) {
  if (faceW < 20) return;
  if (!id) id = "";
  const FilterColors k = filterColors(id);
  const int u = faceW / 10 > 2 ? faceW / 10 : 2;
  const int hw = faceW / 2;
  const int top = cy - faceW * 55 / 100;
  const int wig = (now / 420) % 2 ? u / 2 : 0;   // ears and antennae twitch

  if (strstr(id, "tricera")) {
    // Bony frill fanned behind the head, two brow horns and a nose horn.
    const int r = hw + 2 * u;
    for (int a = 200; a <= 340; a += 20) {
      const float t = a * 3.14159f / 180.0f;
      const float ca = cosf(t), sa = sinf(t);
      const int bx = cx + (int)(ca * (r - 2 * u)), by = top + 2 * u + (int)(sa * (r - 2 * u));
      const int tx = cx + (int)(ca * (r + u)), ty = top + 2 * u + (int)(sa * (r + u));
      const int px = (int)(-sa * 3 * u / 2), py = (int)(ca * 3 * u / 2);
      outlinedTri(c, bx - px, by - py, bx + px, by + py, tx, ty, k.inner, k.line);
    }
    for (int s = -1; s <= 1; s += 2) {
      const int hx = cx + s * hw * 45 / 100;
      outlinedTri(c, hx - u, top + u, hx + u, top + u, hx + s * u, top - 4 * u - wig, k.nose, k.line);
    }
    outlinedTri(c, cx - u, cy + u, cx + u, cy + u, cx, cy - 2 * u, k.nose, k.line);
  } else if (strstr(id, "raptor")) {
    // A crest of feathers that ruffles.
    for (int i = -2; i <= 2; ++i) {
      const int bx = cx + i * 3 * u / 2, by = top + u;
      const int tip = (i == 0 ? 6 : i == -1 || i == 1 ? 5 : 3) * u + ((i + 2) % 2 ? wig : 0);
      outlinedTri(c, bx - u, by, bx + u, by, bx + i * u / 2, by - tip, i % 2 ? k.inner : k.main, k.line);
    }
  } else if (strstr(id, "saurus")) {
    // The bump on top of a brachiosaurus head.
    c.fillCircle(cx, top - u + wig / 2, 3 * u, k.main);
    c.drawCircle(cx, top - u + wig / 2, 3 * u, k.line);
    c.fillCircle(cx - u, top - 2 * u + wig / 2, u, k.inner);
  } else if (strstr(id, "wolf")) {
    for (int s = -1; s <= 1; s += 2) {
      const int bx0 = cx + s * hw * 95 / 100, bx1 = cx + s * hw * 22 / 100;
      const int ax = cx + s * hw * 80 / 100 + s * wig, ay = top - 4 * u;
      outlinedTri(c, bx0, top + u, bx1, top - u / 2, ax, ay, k.main, k.line);
      outlinedTri(c, bx0 - s * u, top, bx1 + s * u, top - u / 2, ax, ay + 2 * u, k.inner, k.inner);
    }
    c.fillRoundRect(cx - 3 * u / 2, cy - u / 2, 3 * u, 2 * u, u, k.nose);
    c.fillRect(cx - u / 2, cy - u / 4, u / 2 + 1, u / 2 + 1, lgfx::color565(0xFF, 0xFF, 0xFF));
    for (int s = -1; s <= 1; s += 2)
      for (int w = 0; w < 3; ++w)
        c.drawLine(cx + s * 2 * u, cy + u + w * u / 2, cx + s * 5 * u, cy + w * u, k.line);
  } else if (strstr(id, "prairie")) {
    for (int s = -1; s <= 1; s += 2) {
      const int ex = cx + s * hw * 85 / 100, ey = top + 2 * u - wig;
      c.fillCircle(ex, ey, 3 * u / 2, k.main);
      c.drawCircle(ex, ey, 3 * u / 2, k.line);
      c.fillCircle(ex, ey, 3 * u / 4, k.inner);
    }
    c.fillRoundRect(cx - u, cy, 2 * u, 3 * u / 2, u / 2, k.nose);
    c.fillRect(cx - u, cy + 5 * u / 2, u, 2 * u, lgfx::color565(0xFF, 0xFF, 0xF4));
    c.fillRect(cx + 1, cy + 5 * u / 2, u, 2 * u, lgfx::color565(0xFF, 0xFF, 0xF4));
    c.drawRect(cx - u, cy + 5 * u / 2, 2 * u + 1, 2 * u, k.line);
    c.drawFastVLine(cx, cy + 5 * u / 2, 2 * u, k.line);
  } else if (strstr(id, "duck")) {
    const int by = cy + u;
    c.fillRoundRect(cx - 3 * u, by, 6 * u, 2 * u, u, k.main);
    c.fillRoundRect(cx - 5 * u / 2, by + 2 * u - u / 2, 5 * u, 3 * u / 2, u, k.inner);
    c.drawRoundRect(cx - 3 * u, by, 6 * u, 2 * u, u, k.line);
    c.fillRect(cx - u, by + u / 2, u / 2 + 1, u / 2 + 1, k.line);
    c.fillRect(cx + u / 2, by + u / 2, u / 2 + 1, u / 2 + 1, k.line);
  } else if (strstr(id, "ant")) {
    for (int s = -1; s <= 1; s += 2) {
      const int x0 = cx + s * hw * 30 / 100, y0 = top + u;
      const int x1 = cx + s * hw * 45 / 100, y1 = top - 3 * u;
      const int x2 = cx + s * (hw + 2 * u) + s * wig, y2 = top - 5 * u;
      thickLine(c, x0, y0, x1, y1, u / 2 + 1, k.main);
      thickLine(c, x1, y1, x2, y2, u / 2 + 1, k.main);
      c.fillCircle(x2, y2, u, k.inner);
      c.drawCircle(x2, y2, u, k.line);
    }
  } else if (strstr(id, "dragon")) {
    // Spiky beard around the chin, puffing in and out.
    const int r = hw + u + wig;
    for (int a = 25; a <= 155; a += 13) {
      const float t = a * 3.14159f / 180.0f;
      const float ca = cosf(t), sa = sinf(t);
      const int bx = cx + (int)(ca * (r - u)), by = cy + (int)(sa * (r - u)) + u;
      const int tx = cx + (int)(ca * (r + 2 * u)), ty = cy + (int)(sa * (r + 2 * u)) + u;
      const int px = (int)(-sa * u), py = (int)(ca * u);
      outlinedTri(c, bx - px, by - py, bx + px, by + py, tx, ty, k.main, k.line);
    }
    for (int i = -2; i <= 2; ++i) {
      const int bx = cx + i * 2 * u, by = top + u;
      outlinedTri(c, bx - u, by, bx + u, by, bx, by - 2 * u, k.inner, k.line);
    }
  }
}

}  // namespace pixel_art
