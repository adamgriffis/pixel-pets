#pragma once
// Parent page for the pets: rules (limits, care pace), passports, rename,
// release. http://<pet-ip>/pets
#include <Arduino.h>
#include "target_caps.h"

#if TARGET_HAS_WIFI
class WebServer;
namespace pets_web {
void   registerRoutes(WebServer& web);
String parentPageSection();
}
#endif
