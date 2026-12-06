#include "packs.h"
#include "storage.h"

#include <Preferences.h>
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>

namespace packs {

namespace {

constexpr uint8_t kFormatVersionMin = 1, kFormatVersionMax = 2;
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
  uint16_t  palette[256] = {};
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
  long     paletteOffset, pixelOffset;
  uint32_t totalFrames;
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
  if (fileSize != need) { setError("size doesn't match header"); return false; }
  return true;
}

long fileSizeOf(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

void unload() {
  free(g_pet.pixels);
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
    size_t bytes = (size_t)h.totalFrames * h.cell * h.cell;
    g_pet.pixels = ok ? (uint8_t*)malloc(bytes) : nullptr;
    ok = g_pet.pixels && fread(g_pet.pixels, 1, bytes, f) == bytes;
    if (!ok) setError("could not read frames");
  }
  fclose(f);
  if (!ok) { unload(); return false; }
  g_pet.cell = h.cell;
  uint32_t first = 0;
  for (uint8_t s = 0; s < kPackStateCount; ++s) {
    g_pet.frames[s] = h.frames[s];
    g_pet.frameMs[s] = h.frameMs[s];
    g_pet.firstFrame[s] = first;
    first += h.frames[s];
  }
  strcpy(g_pet.id, h.id);
  strcpy(g_pet.name, h.name);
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
      strcpy(g_list[g_count].id, h.id);
      strcpy(g_list[g_count].name, h.name);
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

static void drawFrame(M5Canvas& c, const uint8_t* px, const uint16_t* pal, int cell,
                      int cx, int cy, int scale, bool flipX) {
  const int x0 = cx - cell * scale / 2;
  const int y0 = cy - cell * scale / 2;
  // One fillRect per horizontal run of equal colour: a few hundred calls
  // per frame instead of one per pixel.
  for (int y = 0; y < cell; ++y) {
    const uint8_t* row = px + y * cell;
    int x = 0;
    while (x < cell) {
      uint8_t idx = row[x];
      int run = 1;
      while (x + run < cell && row[x + run] == idx) ++run;
      if (idx) {
        const int dx = flipX ? cell - x - run : x;
        c.fillRect(x0 + dx * scale, y0 + y * scale, run * scale, scale, pal[idx]);
      }
      x += run;
    }
  }
}

namespace {
struct Preview { char id[25]; uint8_t cell; uint16_t pal[256]; uint8_t* px; };
Preview g_prev[kMaxPacks] = {};
}

void drawPreview(M5Canvas& c, uint8_t i, int cx, int cy, int scale) {
  if (i >= g_count) return;
  Preview& p = g_prev[i];
  if (!p.px || strcmp(p.id, g_list[i].id) != 0) {
    free(p.px);
    p = Preview{};
    String path = packPath(g_list[i].id);
    long size = fileSizeOf(path.c_str());
    FILE* f = size > 0 ? fopen(path.c_str(), "rb") : nullptr;
    if (!f) return;
    Header h;
    bool ok = readHeader(f, size, h);
    uint8_t raw[512];
    if (ok) ok = fread(raw, 1, 2u * h.paletteLen, f) == 2u * h.paletteLen;
    if (ok) {
      for (uint16_t k = 0; k < h.paletteLen; ++k) p.pal[k + 1] = (uint16_t)(raw[2 * k] | (raw[2 * k + 1] << 8));
      p.px = (uint8_t*)malloc((size_t)h.cell * h.cell);
      ok = p.px && fread(p.px, 1, (size_t)h.cell * h.cell, f) == (size_t)h.cell * h.cell;
    }
    fclose(f);
    if (!ok) { free(p.px); p.px = nullptr; return; }
    p.cell = h.cell;
    strcpy(p.id, g_list[i].id);
  }
  drawFrame(c, p.px, p.pal, p.cell, cx, cy, scale, false);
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

void drawActive(M5Canvas& c, int cx, int cy, PetState state, uint32_t now_ms, int scale,
                bool flipX) {
  if (!g_pet.ok) return;
  if (!hasState(state)) state = fallback(state);
  uint8_t s = (uint8_t)state < kPackStateCount ? (uint8_t)state : 0;
  uint8_t fi = (uint8_t)((now_ms / g_pet.frameMs[s]) % g_pet.frames[s]);
  const int cell = g_pet.cell;
  const uint8_t* px = g_pet.pixels + (size_t)(g_pet.firstFrame[s] + fi) * cell * cell;
  drawFrame(c, px, g_pet.palette, cell, cx, cy, scale, flipX);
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
