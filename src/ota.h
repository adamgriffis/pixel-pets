#pragma once
// Firmware updates over WiFi.
//
// Two ways in, both driven from the parent web page (net.cpp), so a parent
// is always the one who starts an update:
//
//   1. Upload:  the page at /update takes a firmware.bin from the parent's
//               phone or laptop and flashes it into the idle OTA slot.
//   2. Online:  if the build sets PIXELPETS_OTA_MANIFEST_URL, the boot sync
//               fetches a small JSON manifest and the parent page offers
//               "Install update" when the manifest's build number is newer.
//
//   Manifest:   { "version": "v0.3.0", "build": 42,
//                 "url": "https://…/firmware.bin", "md5": "<32 hex>" }
//
// The new image is verified (size, ESP image header, MD5 when given) before
// the boot partition is switched, so a bad download leaves the running
// firmware untouched. The device reboots into the new image afterwards.

#include <Arduino.h>
#include "target_caps.h"

#if TARGET_HAS_WIFI
class WebServer;
#endif

namespace ota {

// Version string baked in at build time (PIXELPETS_VERSION env var in CI,
// "dev" for local builds) and its monotonically increasing build number
// (PIXELPETS_BUILD, 0 for local builds).
const char* version();
uint32_t    build();

enum class CheckResult : uint8_t {
  Disabled,    // no manifest URL compiled in
  UpToDate,
  Available,
  Failed,      // network / parse error; see lastError()
};

// Fetch the manifest. Needs a connected STA. Cheap (one small HTTPS GET),
// safe to call from the boot-sync task.
CheckResult check();

bool        updateAvailable();
const char* availableVersion();   // "" when none

// Download the available update, flash it, reboot. Blocks for ~20–60 s and
// draws its own progress screen. Returns false (without rebooting) on any
// failure; the running firmware stays as it was.
bool applyAvailable();

const char* lastError();

#if TARGET_HAS_WIFI
// Adds GET/POST /update (upload page) and POST /ota/install to the parent
// web server.
void registerRoutes(WebServer& web);

// Call from the parent server's tick: performs an install that the web page
// requested, after the HTTP response has gone out.
void tick();

// Small HTML fragment for the parent page: version + update controls.
String parentPageSection(bool german);
#endif

}  // namespace ota
