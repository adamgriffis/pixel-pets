#pragma once
// PIN login for the parent web page (parent_access.h). Every parent route
// calls gate() first; upload chunk handlers call allowed() and drop data
// from a visitor who has not logged in.
#include "target_caps.h"
#include <Arduino.h>
#include <WebServer.h>

namespace parent_web {

// Collects the Cookie header and adds /login, /logout and /pin. Call before
// web.begin().
void   registerRoutes(WebServer& web);
// True when this request carries a live session cookie (and extends it).
bool   allowed();
// allowed(), or answers the request itself: the PIN page for a GET, a
// redirect to it for anything else. Returns false when it answered.
bool   gate();
// "Parent PIN" and "Network name" forms for the bottom of the parent page.
String parentPageSection();

}  // namespace parent_web
