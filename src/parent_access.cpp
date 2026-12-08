#include "parent_access.h"

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>

#include "parent_pin_logic.h"
#include "target_caps.h"

#if !TARGET_SIM
#include <esp_mac.h>
#include <esp_random.h>
#endif

namespace parent_access {
namespace {
constexpr const char* kNs = "parent";

bool              g_loaded = false;
uint32_t          g_hash = 0, g_salt = 0;
parent_pin::Guard g_guard;
uint32_t          g_openUntilSec = 0;
bool              g_everOpened = false;
char              g_host[net_name::kMaxLen + 1] = "";
char              g_hotspot[net_name::kMaxLen + 8] = "";

uint32_t nowSec() { return millis() / 1000; }

void defaultHost(char* out, size_t n) {
  uint8_t mac[6] = {0, 0, 0, 0, 0x5e, 0x11};
#if !TARGET_SIM
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
#endif
  net_name::fallback(TARGET_MDNS_NAME, mac, out, n);
}

void load() {
  if (g_loaded) return;
  g_loaded = true;
  char typed[net_name::kMaxLen + 1] = "";
  Preferences p;
  if (p.begin(kNs, true)) {
    g_hash = p.getUInt("pinh", 0);
    g_salt = p.getUInt("pins", 0);
    if (p.isKey("host")) p.getString("host", typed, sizeof typed);
    p.end();
  }
  if (!net_name::clean(typed, g_host, sizeof g_host)) defaultHost(g_host, sizeof g_host);
  net_name::hotspot(g_host, g_hotspot, sizeof g_hotspot);
}
}  // namespace

bool pinSet() { load(); return g_hash != 0; }

bool setPin(const char* pin) {
  load();
  if (!parent_pin::valid(pin)) return false;
#if TARGET_SIM
  g_salt = (uint32_t)random(1, 0x7fffffff);
#else
  g_salt = esp_random();
#endif
  g_hash = parent_pin::hash(pin, g_salt);
  Preferences p;
  if (p.begin(kNs, false)) {
    p.putUInt("pins", g_salt);
    p.putUInt("pinh", g_hash);
    p.end();
  }
  parent_pin::recordOk(g_guard);
  return true;
}

void clearPin() {
  load();
  g_hash = 0;
  Preferences p;
  if (p.begin(kNs, false)) {
    p.remove("pinh");
    p.remove("pins");
    p.end();
  }
  parent_pin::recordOk(g_guard);
}

bool checkPin(const char* pin) {
  load();
  return parent_pin::check(g_guard, pin, g_hash, g_salt, nowSec());
}

uint32_t lockLeftSec() { return parent_pin::lockLeft(g_guard, nowSec()); }

bool deviceOpen() {
  if (!pinSet()) return true;
  return g_everOpened && (int32_t)(g_openUntilSec - nowSec()) > 0;
}
void openDevice() {
  g_everOpened   = true;
  g_openUntilSec = nowSec() + parent_pin::kDeviceOpenSec;
}

const char* hostName()    { load(); return g_host; }
const char* hotspotName() { load(); return g_hotspot; }

bool setHostName(const char* typed) {
  load();
  char clean[net_name::kMaxLen + 1];
  const bool ok = net_name::clean(typed, clean, sizeof clean);
  Preferences p;
  if (p.begin(kNs, false)) {
    if (ok) p.putString("host", clean);
    else    p.remove("host");
    p.end();
  }
  if (ok) strcpy(g_host, clean);
  else    defaultHost(g_host, sizeof g_host);
  net_name::hotspot(g_host, g_hotspot, sizeof g_hotspot);
  return ok;
}

void serialTick() {
#if !TARGET_SIM
  static char line[16];
  static uint8_t n = 0;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[n] = '\0';
      if (strcasecmp(line, "PIN RESET") == 0) {
        clearPin();
        Serial.println(F("[parent] PIN cleared. Set a new one on the parent page."));
      }
      n = 0;
    } else if (n + 1 < sizeof line) {
      line[n++] = (char)c;
    } else {
      n = 0;
    }
  }
#endif
}

}  // namespace parent_access
