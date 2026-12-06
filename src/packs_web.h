#pragma once
// Parent-page controls for content packs: list, choose the active pet,
// upload a .pxpk, delete. Lives apart from packs.cpp so the simulator can
// build packs without a web server.
#include <Arduino.h>
#include "target_caps.h"

#if TARGET_HAS_WIFI
class WebServer;
namespace packs_web {
void   registerRoutes(WebServer& web);
String parentPageSection(bool german);
}
#endif
