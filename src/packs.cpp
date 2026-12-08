#include "packs.h"

#include <math.h>
#include "storage.h"
#include "skins.h"

#include <Preferences.h>
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>

namespace packs {

namespace {

constexpr uint8_t kFormatVersionMin = 1, kFormatVersionMax = 3;
constexpr size_t  kHeaderFixed   = 4 + 4 + 24 + 32;   // magic..name
constexpr size_t  kMaxPackBytes  = 512 * 1024;

PackInfo g_list[kMaxPacks];
uint8_t  g_count = 0;
char     g_activeId[25] = "";
char     g_lastError[96] = "";

// The loaded active pack.
struct Loaded {
  bool      ok = false;
  char      id[25] = "";
  char      name[33] = "";
  uint8_t   cell = 0;
  uint8_t   frames[kPackStateCount] = {};
  uint16_t  frameMs[kPackStateCount] = {};
  uint16_t  palette[256] = {};    // the pack's own colours
  uint16_t  skin[256] = {};       // what's drawn: morph + per-pet jitter
  uint8_t   paletteLen = 0;
  uint8_t   morphCount = 1;
  uint16_t* morphPal = nullptr;   // morphCount * 256, 0 = natural colours
  uint8_t*  pixels = nullptr;     // all frames back to back
  uint32_t  firstFrame[kPackStateCount] = {};   // frame index of each state's first frame
} g_pet;

void setError(const char* m) {
  strncpy(g_lastError, m, sizeof g_lastError - 1);
  g_lastError[sizeof g_lastError - 1] = 0;
  Serial.printf("[packs] %s\n", g_lastError);
}

String packDir()  { return String(kStorageRoot) + "/packs"; }
String packPath(const char* id) { return packDir() + "/" + id + ".pxpk"; }

bool validId(const char* id) {
  size_t n = strlen(id);
  if (n == 0 || n > 24) return false;
  for (size_t i = 0; i < n; ++i) {
    char ch = id[i];
    if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) return false;
  }
  return true;
}

// Parsed header + where the payload starts. Checks every length against
// the file size so a bad upload can't make us read past the end.
struct Header {
  uint8_t  cell, stateCount, paletteLen;
  char     id[25], name[33];
  uint8_t  frames[kPackStateCount];
  uint16_t frameMs[kPackStateCount];
  long     paletteOffset, pixelOffset, tailOffset;
  uint32_t totalFrames;
  uint8_t  version;
};

// Format v3 tail: colour morphs, then an optional egg sprite.
struct Tail {
  uint8_t morphCount = 0;
  char    names[skins::kMaxMorphs][16] = {};
  uint8_t weights[skins::kMaxMorphs] = {};
  long    palOffset[skins::kMaxMorphs] = {};   // 0 = natural colours
  uint8_t eggPalLen = 0, eggFrames = 0;   // frame 0 egg, frame 1 nest
  long    eggPalOffset = 0, eggPixOffset = 0;
};

bool readHeader(FILE* f, long fileSize, Header& h) {
  uint8_t fixed[kHeaderFixed];
  if (fread(fixed, 1, sizeof fixed, f) != sizeof fixed) { setError("file too short"); return false; }
  if (memcmp(fixed, "PXPK", 4) != 0) { setError("not a .pxpk file"); return false; }
  if (fixed[4] < kFormatVersionMin || fixed[4] > kFormatVersionMax) { setError("unsupported pack version"); return false; }
  h.cell = fixed[5]; h.stateCount = fixed[6]; h.paletteLen = fixed[7];
  if (h.cell < 8 || h.cell > 96) { setError("bad cell size"); return false; }
  if (h.stateCount < kPackCoreStates || h.stateCount > kPackStateCount ||
      (fixed[4] == 1 && h.stateCount != kPackCoreStates)) { setError("wrong state count"); return false; }
  if (h.paletteLen == 0) { setError("empty palette"); return false; }
  memcpy(h.id, fixed + 8, 24);   h.id[24] = 0;
  memcpy(h.name, fixed + 32, 32); h.name[32] = 0;
  if (!validId(h.id)) { setError("bad pack id"); return false; }
  memset(h.frames, 0, sizeof h.frames);
  memset(h.frameMs, 0, sizeof h.frameMs);
  if (fread(h.frames, 1, h.stateCount, f) != h.stateCount) { setError("truncated"); return false; }
  uint8_t ms[kPackStateCount * 2];
  if (fread(ms, 1, 2u * h.stateCount, f) != 2u * h.stateCount) { setError("truncated"); return false; }
  h.totalFrames = 0;
  for (uint8_t s = 0; s < h.stateCount; ++s) {
    h.frameMs[s] = (uint16_t)(ms[2 * s] | (ms[2 * s + 1] << 8));
    if ((s < kPackCoreStates && h.frames[s] == 0) || h.frames[s] > 8) { setError("bad frame count"); return false; }
    if (h.frameMs[s] < 50) h.frameMs[s] = 50;
    h.totalFrames += h.frames[s];
  }
  h.paletteOffset = ftell(f);
  h.pixelOffset   = h.paletteOffset + 2L * h.paletteLen;
  long need = h.pixelOffset + (long)h.totalFrames * h.cell * h.cell;
  h.version = fixed[4];
  h.tailOffset = need;
  if (h.version >= 3 ? fileSize <= need : fileSize != need) { setError("size doesn't match header"); return false; }
  return true;
}

// Reads the v3 tail. A v1/v2 pack has one natural morph and no egg.
bool readTail(FILE* f, long fileSize, const Header& h, Tail& t) {
  t = Tail();
  if (h.version < 3) {
    t.morphCount = 1;
    strcpy(t.names[0], "Natural");
    t.weights[0] = 1;
    return true;
  }
  long pos = h.tailOffset;
  auto bad = [&]() { setError("bad pack tail"); return false; };
  uint8_t tag[5];
  if (fseek(f, pos, SEEK_SET) != 0 || fread(tag, 1, 5, f) != 5 || memcmp(tag, "MRPH", 4) != 0) return bad();
  t.morphCount = tag[4];
  if (t.morphCount == 0 || t.morphCount > skins::kMaxMorphs) return bad();
  pos += 5;
  for (uint8_t m = 0; m < t.morphCount; ++m) {
    uint8_t rec[18];
    if (fread(rec, 1, 18, f) != 18) return bad();
    memcpy(t.names[m], rec, 15); t.names[m][15] = 0;
    t.weights[m] = rec[16] ? rec[16] : 1;
    pos += 18;
    if (rec[17]) {
      t.palOffset[m] = pos;
      pos += 2L * h.paletteLen;
      if (pos > fileSize || fseek(f, pos, SEEK_SET) != 0) return bad();
    }
  }
  uint8_t egg[5];
  if (fread(egg, 1, 5, f) != 5 || memcmp(egg, "EGG", 4) != 0) return bad();
  t.eggPalLen = egg[4];
  pos += 5;
  if (t.eggPalLen) {
    t.eggPalOffset = pos;
    uint8_t n = 0;
    if (fseek(f, pos + 2L * t.eggPalLen, SEEK_SET) != 0 || fread(&n, 1, 1, f) != 1 || n == 0 || n > 2) return bad();
    t.eggFrames = n;
    t.eggPixOffset = pos + 2L * t.eggPalLen + 1;
    pos = t.eggPixOffset + (long)n * h.cell * h.cell;
  }
  if (pos != fileSize) return bad();
  return true;
}

bool readPal(FILE* f, long offset, uint8_t len, uint16_t* out) {
  uint8_t raw[512];
  if (fseek(f, offset, SEEK_SET) != 0 || fread(raw, 1, 2u * len, f) != 2u * len) return false;
  for (uint16_t i = 0; i < len; ++i) out[i + 1] = (uint16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
  out[0] = 0;
  return true;
}

long fileSizeOf(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

void unload() {
  free(g_pet.pixels);
  free(g_pet.morphPal);
  g_pet = Loaded();
}

bool load(const char* id) {
  unload();
  String path = packPath(id);
  long size = fileSizeOf(path.c_str());
  if (size <= 0) { setError("pack not found"); return false; }
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) { setError("cannot open pack"); return false; }
  Header h;
  bool ok = readHeader(f, size, h);
  if (ok) {
    uint8_t pal[512];
    ok = fread(pal, 1, 2u * h.paletteLen, f) == 2u * h.paletteLen;
    for (uint16_t i = 0; ok && i < h.paletteLen; ++i)
      g_pet.palette[i + 1] = (uint16_t)(pal[2 * i] | (pal[2 * i + 1] << 8));
    // readHeader caps cell (96) and frames (8 per state); this keeps the
    // allocation bounded even if those limits change.
    constexpr size_t kMaxPixelBytes = (size_t)kPackStateCount * 8 * 96 * 96;
    size_t bytes = (size_t)h.totalFrames * h.cell * h.cell;
    if (bytes > kMaxPixelBytes) { setError("pack too large"); ok = false; }
    g_pet.pixels = ok ? (uint8_t*)malloc(bytes) : nullptr;
    ok = g_pet.pixels && fread(g_pet.pixels, 1, bytes, f) == bytes;
    if (!ok) setError("could not read frames");
    Tail t;
    if (ok) ok = readTail(f, size, h, t);
    if (ok) {
      g_pet.morphCount = t.morphCount;
      g_pet.morphPal = (uint16_t*)calloc((size_t)t.morphCount * 256, sizeof(uint16_t));
      ok = g_pet.morphPal != nullptr;
      for (uint8_t m = 0; ok && m < t.morphCount; ++m) {
        uint16_t* dst = g_pet.morphPal + (size_t)m * 256;
        if (t.palOffset[m]) ok = readPal(f, t.palOffset[m], h.paletteLen, dst);
        else memcpy(dst, g_pet.palette, sizeof g_pet.palette);
      }
    }
  }
  fclose(f);
  if (!ok) { unload(); return false; }
  g_pet.cell = h.cell;
  g_pet.paletteLen = h.paletteLen;
  memcpy(g_pet.skin, g_pet.palette, sizeof g_pet.skin);
  uint32_t first = 0;
  for (uint8_t s = 0; s < kPackStateCount; ++s) {
    g_pet.frames[s] = h.frames[s];
    g_pet.frameMs[s] = h.frameMs[s];
    g_pet.firstFrame[s] = first;
    first += h.frames[s];
  }
  snprintf(g_pet.id, sizeof g_pet.id, "%s", h.id);
  snprintf(g_pet.name, sizeof g_pet.name, "%s", h.name);
  g_pet.ok = true;
  Serial.printf("[packs] loaded %s (%u frames)\n", h.id, (unsigned)h.totalFrames);
  return true;
}

}  // namespace

void scan() {
  g_count = 0;
  String dir = packDir();
  mkdir(dir.c_str(), 0775);
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (dirent* e = readdir(d)) {
    const char* n = e->d_name;
    size_t len = strlen(n);
    if (len < 6 || strcmp(n + len - 5, ".pxpk") != 0 || g_count >= kMaxPacks) continue;
    String path = dir + "/" + n;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) continue;
    Header h;
    if (readHeader(f, fileSizeOf(path.c_str()), h)) {
      snprintf(g_list[g_count].id, sizeof g_list[g_count].id, "%s", h.id);
      snprintf(g_list[g_count].name, sizeof g_list[g_count].name, "%s", h.name);
      ++g_count;
    }
    fclose(f);
  }
  closedir(d);
  Serial.printf("[packs] %u pet pack(s) installed\n", (unsigned)g_count);
}

uint8_t count() { return g_count; }
const PackInfo* info(uint8_t i) { return i < g_count ? &g_list[i] : nullptr; }

const char* activeId() { return g_activeId; }
bool hasActivePet() { return g_pet.ok; }
const char* activeName() { return g_pet.ok ? g_pet.name : ""; }
const char* lastError() { return g_lastError; }

bool setActive(const char* id) {
  if (!id) id = "";
  if (id[0] && !load(id)) return false;
  if (!id[0]) unload();
  strncpy(g_activeId, id, sizeof g_activeId - 1);
  Preferences p;
  p.begin("packs", false);
  p.putString("active", g_activeId);
  p.end();
  return true;
}

void begin() {
  if (!storage::begin()) return;
  scan();
  Preferences p;
  p.begin("packs", true);
  String id = p.getString("active", "");
  p.end();
  if (id.length() && load(id.c_str())) {
    strncpy(g_activeId, id.c_str(), sizeof g_activeId - 1);
  }
}

// Draws a cell centred on (cx, cy) at scaleQ/4 x (4 = 1x, 8 = 2x, 6 = 1.5x).
// Fractional scales use nearest-neighbour: some source pixels get one more
// screen pixel than others, which keeps the hard pixel-art edges.
static void drawFrameQ(M5Canvas& c, const uint8_t* px, const uint16_t* pal, int cell,
                       int cx, int cy, int scaleQ, bool flipX) {
  const int size = cell * scaleQ / 4;
  const int x0 = cx - size / 2;
  const int y0 = cy - size / 2;
  auto edge = [&](int i) { return i * scaleQ / 4; };
  for (int y = 0; y < cell; ++y) {
    const int ry = edge(y), rh = edge(y + 1) - ry;
    if (rh <= 0) continue;
    const uint8_t* row = px + y * cell;
    int x = 0;
    while (x < cell) {
      uint8_t idx = row[x];
      int run = 1;
      while (x + run < cell && row[x + run] == idx) ++run;
      if (idx) {
        const int sx = flipX ? cell - x - run : x;
        const int rx = edge(sx), rw = edge(sx + run) - rx;
        if (rw > 0) c.fillRect(x0 + rx, y0 + ry, rw, rh, pal[idx]);
      }
      x += run;
    }
  }
}

static void drawFrame(M5Canvas& c, const uint8_t* px, const uint16_t* pal, int cell,
                      int cx, int cy, int scale, bool flipX) {
  drawFrameQ(c, px, pal, cell, cx, cy, scale * 4, flipX);
}

namespace {
// First idle frame, morph palettes and egg of an installed pack, for pickers
// and the den. Loaded on first use.
struct Preview {
  char      id[25];
  uint8_t   cell, paletteLen, morphCount;
  uint16_t  pal[256];
  uint16_t* morphPal;       // morphCount * 256
  uint8_t*  px;
  Tail      tail;
  uint16_t  eggPal[256];
  uint8_t*  eggPx;
};
Preview g_prev[kMaxPacks] = {};

int indexOf(const char* id) {
  for (uint8_t i = 0; i < g_count; ++i) if (strcmp(g_list[i].id, id) == 0) return i;
  return -1;
}

Preview* preview(uint8_t i) {
  if (i >= g_count) return nullptr;
  Preview& p = g_prev[i];
  if (p.px && strcmp(p.id, g_list[i].id) == 0) return &p;
  free(p.px); free(p.morphPal); free(p.eggPx);
  p = Preview{};
  String path = packPath(g_list[i].id);
  long size = fileSizeOf(path.c_str());
  FILE* f = size > 0 ? fopen(path.c_str(), "rb") : nullptr;
  if (!f) return nullptr;
  Header h;
  bool ok = readHeader(f, size, h);
  if (ok) ok = readPal(f, h.paletteOffset, h.paletteLen, p.pal);
  if (ok) {
    p.px = (uint8_t*)malloc((size_t)h.cell * h.cell);
    ok = p.px && fseek(f, h.pixelOffset, SEEK_SET) == 0 &&
         fread(p.px, 1, (size_t)h.cell * h.cell, f) == (size_t)h.cell * h.cell;
  }
  if (ok) ok = readTail(f, size, h, p.tail);
  if (ok) {
    p.morphCount = p.tail.morphCount;
    p.morphPal = (uint16_t*)calloc((size_t)p.morphCount * 256, sizeof(uint16_t));
    ok = p.morphPal != nullptr;
    for (uint8_t m = 0; ok && m < p.morphCount; ++m) {
      uint16_t* dst = p.morphPal + (size_t)m * 256;
      if (p.tail.palOffset[m]) ok = readPal(f, p.tail.palOffset[m], h.paletteLen, dst);
      else memcpy(dst, p.pal, sizeof p.pal);
    }
  }
  if (ok && p.tail.eggPalLen) {
    const size_t bytes = (size_t)p.tail.eggFrames * h.cell * h.cell;
    p.eggPx = (uint8_t*)malloc(bytes);
    ok = p.eggPx && readPal(f, p.tail.eggPalOffset, p.tail.eggPalLen, p.eggPal) &&
         fseek(f, p.tail.eggPixOffset, SEEK_SET) == 0 && fread(p.eggPx, 1, bytes, f) == bytes;
  }
  fclose(f);
  if (!ok) { free(p.px); free(p.morphPal); free(p.eggPx); p = Preview{}; return nullptr; }
  p.cell = h.cell;
  p.paletteLen = h.paletteLen;
  strcpy(p.id, g_list[i].id);
  return &p;
}

void skinFor(const uint16_t* morphPal, uint8_t len, uint32_t seed, uint16_t* out) {
  out[0] = 0;
  skins::jitter(morphPal + 1, out + 1, len, seed);
}
}  // namespace

void drawPreview(M5Canvas& c, uint8_t i, int cx, int cy, int scale) {
  Preview* p = preview(i);
  if (p) drawFrame(c, p->px, p->pal, p->cell, cx, cy, scale, false);
}

void drawPetPreview(M5Canvas& c, const char* id, uint8_t morph, uint32_t seed,
                    int cx, int cy, int scaleQ) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (!p) return;
  if (morph >= p->morphCount) morph = 0;
  uint16_t pal[256];
  skinFor(p->morphPal + (size_t)morph * 256, p->paletteLen, seed, pal);
  drawFrameQ(c, p->px, pal, p->cell, cx, cy, scaleQ, false);
}

bool previewData(const char* id, uint8_t morph, uint32_t seed, uint16_t* pal, const uint8_t** px) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (!p || p->cell != 64) return false;
  if (morph >= p->morphCount) morph = 0;
  memset(pal, 0, 256 * sizeof(uint16_t));
  skinFor(p->morphPal + (size_t)morph * 256, p->paletteLen, seed, pal);
  *px = p->px;
  return true;
}

uint8_t morphsOf(const char* id, uint8_t* weights) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (!p) return 0;
  if (weights) memcpy(weights, p->tail.weights, p->morphCount);
  return p->morphCount;
}

const char* morphName(const char* id, uint8_t morph) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (!p || morph >= p->morphCount) return "";
  return p->tail.names[morph];
}

bool hasEgg(const char* id) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  return p && p->eggPx;
}

void drawNest(M5Canvas& c, const char* id, int cx, int cy, int scaleQ) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (p && p->eggPx && p->tail.eggFrames > 1)
    drawFrameQ(c, p->eggPx + (size_t)p->cell * p->cell, p->eggPal, p->cell, cx, cy, scaleQ, false);
}

void drawEgg(M5Canvas& c, const char* id, int cx, int cy, int scaleQ) {
  const int i = indexOf(id);
  Preview* p = i >= 0 ? preview((uint8_t)i) : nullptr;
  if (!p) return;
  if (p->eggPx) { drawFrameQ(c, p->eggPx, p->eggPal, p->cell, cx, cy, scaleQ, false); return; }
  // No egg art in this pack: a plain speckled egg.
  const int r = 9 * scaleQ / 4, h = 12 * scaleQ / 4;
  c.fillEllipse(cx, cy + 2, r, h, lgfx::color565(0xFF, 0xF4, 0xDC));
  c.drawEllipse(cx, cy + 2, r, h, lgfx::color565(0x1E, 0x28, 0x50));
}

bool hasState(PetState state) {
  return g_pet.ok && (uint8_t)state < kPackStateCount && g_pet.frames[(uint8_t)state] > 0;
}

static PetState fallback(PetState s) {
  switch (s) {
    case PetState::Eating:
    case PetState::Playing:
    case PetState::Laughing: return PetState::Happy;
    case PetState::Bath:
    case PetState::Walk:     return PetState::Idle;
    case PetState::Sad:      return PetState::Hungry;
    default:                 return PetState::Idle;
  }
}

void setSkin(uint8_t morph, uint32_t seed) {
  if (!g_pet.ok) return;
  if (morph >= g_pet.morphCount) morph = 0;
  skinFor(g_pet.morphPal + (size_t)morph * 256, g_pet.paletteLen, seed, g_pet.skin);
}

void drawActiveQ(M5Canvas& c, int cx, int cy, PetState state, uint32_t now_ms, int scaleQ,
                 bool flipX) {
  if (!g_pet.ok) return;
  if (!hasState(state)) state = fallback(state);
  uint8_t s = (uint8_t)state < kPackStateCount ? (uint8_t)state : 0;
  uint8_t fi = (uint8_t)((now_ms / g_pet.frameMs[s]) % g_pet.frames[s]);
  const int cell = g_pet.cell;
  const uint8_t* px = g_pet.pixels + (size_t)(g_pet.firstFrame[s] + fi) * cell * cell;
  drawFrameQ(c, px, g_pet.skin, cell, cx, cy, scaleQ, flipX);
}

namespace {
// The head top of one frame in cell pixels: the middle of the topmost row
// that is at least half opaque within the middle third (so ears, tails and a
// single tuft or horn tip don't count and a hat sits on the crown).
bool headTopCell(const uint8_t* px, int cell, float& mid, int& top) {
  const int lo = cell / 3, hi = cell - cell / 3;
  for (int y = 0; y < cell; ++y) {
    int first = -1, last = -1, n = 0;
    for (int x = lo; x < hi; ++x)
      if (px[y * cell + x]) { if (first < 0) first = x; last = x; ++n; }
    if (n * 2 < hi - lo) continue;
    mid = (first + last + 1) / 2.0f;
    top = y;
    return true;
  }
  return false;
}

const uint8_t* currentFrame(PetState state, uint32_t now_ms) {
  if (!hasState(state)) state = fallback(state);
  uint8_t s = (uint8_t)state < kPackStateCount ? (uint8_t)state : 0;
  uint8_t fi = (uint8_t)((now_ms / g_pet.frameMs[s]) % g_pet.frames[s]);
  return g_pet.pixels + (size_t)(g_pet.firstFrame[s] + fi) * g_pet.cell * g_pet.cell;
}
}  // namespace

bool headTop(PetState state, uint32_t now_ms, int scaleQ, bool flipX, int& dx, int& dy) {
  if (!g_pet.ok) return false;
  const int cell = g_pet.cell;
  float mid;
  int top;
  if (!headTopCell(currentFrame(state, now_ms), cell, mid, top)) return false;
  if (flipX) mid = cell - mid;
  dx = (int)((mid - cell / 2.0f) * scaleQ / 4);
  dy = (top - cell / 2) * scaleQ / 4;
  return true;
}

bool followPoint(PetState state, uint32_t now_ms, int scaleQ, bool flipX, float ax, float ay,
                 int& dx, int& dy) {
  if (!g_pet.ok) return false;
  const int cell = g_pet.cell;
  float mid0 = cell / 2.0f, mid = mid0;
  int top0 = 0, top = 0;
  const uint8_t* ref = g_pet.pixels + (size_t)g_pet.firstFrame[0] * cell * cell;
  if (headTopCell(ref, cell, mid0, top0) && headTopCell(currentFrame(state, now_ms), cell, mid, top)) {
    ax += mid - mid0;
    ay += top - top0;
  }
  if (flipX) ax = cell - ax;
  dx = (int)lroundf((ax - cell / 2.0f) * scaleQ / 4);
  dy = (int)lroundf((ay - cell / 2.0f) * scaleQ / 4);
  return true;
}

void drawActive(M5Canvas& c, int cx, int cy, PetState state, uint32_t now_ms, int scale,
                bool flipX) {
  drawActiveQ(c, cx, cy, state, now_ms, scale * 4, flipX);
}

bool installFromFile(const char* tmpPath) {
  long size = fileSizeOf(tmpPath);
  if (size <= 0 || size > (long)kMaxPackBytes) { setError("pack missing or too big"); return false; }
  FILE* f = fopen(tmpPath, "rb");
  if (!f) { setError("cannot read upload"); return false; }
  Header h;
  bool ok = readHeader(f, size, h);
  fclose(f);
  if (!ok) { ::remove(tmpPath); return false; }
  String dst = packPath(h.id);
  ::remove(dst.c_str());
  if (rename(tmpPath, dst.c_str()) != 0) { setError("could not store pack"); ::remove(tmpPath); return false; }
  scan();
  // Re-load if the child's current pet was just updated.
  if (strcmp(g_activeId, h.id) == 0) load(h.id);
  Serial.printf("[packs] installed %s\n", h.id);
  return true;
}

bool remove(const char* id) {
  if (!validId(id)) { setError("bad pack id"); return false; }
  if (strcmp(g_activeId, id) == 0) setActive("");
  bool ok = ::remove(packPath(id).c_str()) == 0;
  scan();
  return ok;
}

}  // namespace packs
