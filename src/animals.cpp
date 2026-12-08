#include "animals.h"

#include <M5Unified.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

#include "storage.h"

namespace animals {
namespace {

void pathFor(char* out, size_t n, const char* name, const char* ext) {
  snprintf(out, n, "%s/animals/%s.%s", kStorageRoot, name, ext);
}

void chomp(char* s) {
  size_t l = strlen(s);
  while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ')) s[--l] = 0;
}

// Calls fn(line) for each non-empty line until it returns true.
template <typename Fn>
bool eachLine(const char* path, Fn fn) {
  FILE* f = fopen(path, "r");
  if (!f) return false;
  char line[200];
  bool hit = false;
  while (!hit && fgets(line, sizeof line, f)) {
    chomp(line);
    if (line[0]) hit = fn(line);
  }
  fclose(f);
  return hit;
}

char     g_callId[24] = "";
uint8_t* g_call = nullptr;
size_t   g_callLen = 0;

}  // namespace

int factCount(const char* speciesId) {
  if (!speciesId || !speciesId[0]) return 0;
  char p[80];
  pathFor(p, sizeof p, speciesId, "txt");
  int n = 0;
  eachLine(p, [&](const char*) { ++n; return false; });
  return n;
}

bool fact(const char* speciesId, uint32_t pick, char* out, size_t n) {
  const int count = factCount(speciesId);
  if (count == 0 || n == 0) return false;
  char p[80];
  pathFor(p, sizeof p, speciesId, "txt");
  int want = (int)(pick % (uint32_t)count), i = 0;
  return eachLine(p, [&](const char* line) {
    if (i++ != want) return false;
    strncpy(out, line, n - 1);
    out[n - 1] = 0;
    return true;
  });
}

bool habitatFact(const char* sceneId, char* out, size_t n) {
  if (!sceneId || n == 0) return false;
  char p[80];
  pathFor(p, sizeof p, "habitats", "txt");
  const size_t idLen = strlen(sceneId);
  return eachLine(p, [&](const char* line) {
    if (strncmp(line, sceneId, idLen) != 0 || line[idLen] != '=') return false;
    strncpy(out, line + idLen + 1, n - 1);
    out[n - 1] = 0;
    return true;
  });
}

bool hasCall(const char* speciesId) {
  if (!speciesId || !speciesId[0]) return false;
  char p[80];
  pathFor(p, sizeof p, speciesId, "wav");
  struct stat st;
  return stat(p, &st) == 0 && st.st_size > 44;
}

bool isExtinct(const char* speciesId) {
  if (!speciesId || !speciesId[0]) return false;
  char p[80];
  pathFor(p, sizeof p, speciesId, "fossil");
  struct stat st;
  return stat(p, &st) == 0;
}

bool drawPhoto(M5Canvas& c, const char* speciesId, int x, int y) {
  if (!speciesId || !speciesId[0]) return false;
  char p[80];
  pathFor(p, sizeof p, speciesId, "photo");
  FILE* f = fopen(p, "rb");
  if (!f) return false;
  uint8_t hdr[4];
  bool ok = fread(hdr, 1, 4, f) == 4;
  const int w = hdr[0] | hdr[1] << 8, h = hdr[2] | hdr[3] << 8;
  ok = ok && w > 0 && w <= 320 && h > 0 && h <= 240;
  // One row at a time: no big buffer.
  static uint16_t row[320];
  for (int r = 0; ok && r < h; ++r) {
    if (fread(row, 2, w, f) != (size_t)w) break;
    c.pushImage(x, y + r, w, 1, (const lgfx::swap565_t*)row);
  }
  fclose(f);
  return ok;
}

bool photoCredit(const char* speciesId, char* out, size_t n) {
  if (!speciesId || !speciesId[0] || n == 0) return false;
  char p[80];
  pathFor(p, sizeof p, speciesId, "credit");
  return eachLine(p, [&](const char* line) {
    strncpy(out, line, n - 1);
    out[n - 1] = 0;
    return true;
  });
}

bool playCall(const char* speciesId) {
  if (!speciesId || !speciesId[0]) return false;
  if (strcmp(g_callId, speciesId) != 0) {
    free(g_call);
    g_call = nullptr;
    g_callLen = 0;
    strncpy(g_callId, speciesId, sizeof g_callId - 1);
    g_callId[sizeof g_callId - 1] = 0;
    char p[80];
    pathFor(p, sizeof p, speciesId, "wav");
    // Open once and size the open file, so it can't change in between.
    FILE* f = fopen(p, "rb");
    long size = -1;
    if (f && fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (f && size > 44 && size < 200000 && fseek(f, 0, SEEK_SET) == 0) {
#if defined(ESP_PLATFORM)
      g_call = (uint8_t*)heap_caps_malloc((size_t)size, MALLOC_CAP_SPIRAM);
#else
      g_call = (uint8_t*)malloc((size_t)size);
#endif
      if (g_call && fread(g_call, 1, (size_t)size, f) == (size_t)size) {
        g_callLen = (size_t)size;
      } else {
        free(g_call);
        g_call = nullptr;
      }
    }
    if (f) fclose(f);
  }
  if (!g_call) return false;
  M5.Speaker.playWav(g_call, g_callLen, 1, -1, true);
  return true;
}

}  // namespace animals
