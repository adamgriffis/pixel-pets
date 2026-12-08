#include "owner.h"

#include <Preferences.h>

// Optional build-time default, never committed (see .gitignore).
#if !TARGET_SIM && defined(__has_include)
#if __has_include("owner.local.h")
#include "owner.local.h"
#endif
#endif
#ifndef PIXEL_PETS_OWNER
#if TARGET_SIM
#define PIXEL_PETS_OWNER "Sam"   // placeholder for the public simulator
#else
#define PIXEL_PETS_OWNER ""
#endif
#endif

namespace owner {
namespace {
char g_name[kMaxLen] = "";
bool g_loaded = false;
}  // namespace

const char* name() {
  if (!g_loaded) {
    g_loaded = true;
    char raw[kMaxLen] = PIXEL_PETS_OWNER;
    Preferences p;
    if (p.begin("pets", true)) {
      if (p.isKey("owner")) p.getString("owner", raw, sizeof raw);
      p.end();
    }
    clean(raw, g_name, sizeof g_name);
  }
  return g_name;
}

void setName(const char* n) {
  clean(n, g_name, sizeof g_name);
  g_loaded = true;
  Preferences p;
  if (!p.begin("pets", false)) return;
  p.putString("owner", g_name);
  p.end();
}

}  // namespace owner
