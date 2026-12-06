#pragma once
// Text that names the pet's owner (owner.h). Pure, so tests can run it.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace owner {

constexpr size_t kMaxLen = 16;   // with the terminator

// Keeps letters, digits, spaces, '-' and '\'' (the device font is ASCII),
// trims and squeezes spaces, and cuts to kMaxLen - 1.
inline void clean(const char* in, char* out, size_t n) {
  size_t o = 0;
  bool space = false;
  for (const char* p = in ? in : ""; *p && o + 1 < n && o + 1 < kMaxLen; ++p) {
    const char ch = *p;
    const bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                    ch == '-' || ch == '\'';
    if (ch == ' ') { space = o > 0; continue; }
    if (!ok) continue;
    if (space) { out[o++] = ' '; space = false; if (o + 1 >= n || o + 1 >= kMaxLen) break; }
    out[o++] = ch;
  }
  out[o] = 0;
}

// "GOOD MORNING" + "Sam" -> "GOOD MORNING, SAM!"; no owner -> "GOOD MORNING!".
inline void addressed(const char* words, const char* name, char* out, size_t n) {
  char up[kMaxLen];
  snprintf(up, sizeof up, "%s", name ? name : "");
  for (char* p = up; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32;
  if (up[0]) snprintf(out, n, "%s, %s!", words, up);
  else snprintf(out, n, "%s!", words);
}

// "Sam" -> "SAM'S"; "James" -> "JAMES'"; no owner -> "".
inline void possessive(const char* name, char* out, size_t n) {
  char up[kMaxLen];
  snprintf(up, sizeof up, "%s", name ? name : "");
  for (char* p = up; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 32;
  const size_t l = strlen(up);
  if (!l) { if (n) out[0] = 0; return; }
  snprintf(out, n, up[l - 1] == 'S' ? "%s'" : "%s'S", up);
}

}  // namespace owner
