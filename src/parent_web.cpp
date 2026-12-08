#include "parent_web.h"

#include <esp_random.h>
#include "parent_access.h"
#include "parent_pin_logic.h"

namespace parent_web {
namespace {
WebServer* g_web = nullptr;
char       g_token[17] = "";        // one session at a time
uint32_t   g_expiresSec = 0;

uint32_t nowSec() { return millis() / 1000; }

void newSession() {
  snprintf(g_token, sizeof g_token, "%08lx%08lx", (unsigned long)esp_random(),
           (unsigned long)esp_random());
  g_expiresSec = nowSec() + parent_pin::kWebSessionSec;
  String c = "pp=";
  c += g_token;
  c += "; Path=/; HttpOnly; SameSite=Strict; Max-Age=";
  c += String(parent_pin::kWebSessionSec);
  g_web->sendHeader("Set-Cookie", c);
}

void endSession() {
  g_token[0] = '\0';
  g_web->sendHeader("Set-Cookie", "pp=; Path=/; Max-Age=0");
}

void redirect(const char* to) {
  g_web->sendHeader("Location", to, true);
  g_web->send(303, "text/plain", "");
}

const char kHead[] PROGMEM =
  "<!DOCTYPE html><html><head><meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>" TARGET_NAME "</title><style>"
  "body{font-family:sans-serif;background:#1a0030;color:#eee;padding:20px;max-width:420px;margin:auto}"
  "h1{color:#cda3ff;text-align:center}form{background:#3a1f55;padding:14px;border-radius:8px}"
  "label{display:block;margin-top:6px;color:#cda3ff}"
  "input{width:100%;padding:10px;font-size:22px;letter-spacing:6px;text-align:center;box-sizing:border-box;"
  "border-radius:6px;border:1px solid #555;background:#2a1245;color:#eee}"
  "button{margin-top:14px;width:100%;padding:12px;background:#cda3ff;color:#1a0030;font-weight:bold;"
  "border:none;border-radius:6px;font-size:16px}.note{color:#aaa;font-size:13px}.err{color:#ff9db0}"
  "</style></head><body>";

const char kPinInput[] PROGMEM =
  "<input name='pin' type='password' inputmode='numeric' pattern='[0-9]{4}' maxlength='4' "
  "autocomplete='off' required autofocus>";

String lockText(uint32_t left) {
  uint32_t n = 0;
  const char* unit = parent_pin::waitUnit(left, n);
  String s = "Too many wrong tries. Try again in ";
  s += String(n);
  s += " ";
  for (const char* p = unit; *p; ++p) s += (char)(*p - 'A' + 'a');
  s += ".";
  return s;
}

void sendPinPage(const char* error) {
  String h = FPSTR(kHead);
  h += F("<h1>" TARGET_NAME "</h1>");
  if (!parent_access::pinSet()) {
    h += F("<form method='POST' action='/pin'><label>Choose a 4-digit parent PIN</label>");
    h += FPSTR(kPinInput);
    h += F("<button type='submit'>Save PIN</button>"
           "<p class='note'>The PIN keeps kids out of this page. The pet also asks for it "
           "before it turns on the parent page or starts WiFi setup.</p></form>");
  } else {
    h += F("<form method='POST' action='/login'><label>Parent PIN</label>");
    h += FPSTR(kPinInput);
    h += F("<button type='submit'>Open</button></form>"
           "<p class='note'>Forgot the PIN? Connect the pet over USB, open the serial "
           "monitor and type PIN RESET.</p>");
  }
  if (error && error[0]) { h += F("<p class='err'>"); h += error; h += F("</p>"); }
  h += F("</body></html>");
  g_web->send(200, "text/html; charset=utf-8", h);
}

void handleLogin() {
  const String pin = g_web->arg("pin");
  if (parent_access::checkPin(pin.c_str())) {
    newSession();
    redirect("/");
    return;
  }
  const uint32_t left = parent_access::lockLeftSec();
  sendPinPage(left ? lockText(left).c_str() : "That PIN is not right.");
}

// First PIN (no login needed), or a new PIN from a logged-in parent.
void handlePin() {
  if (parent_access::pinSet() && !allowed()) { redirect("/"); return; }
  const String pin = g_web->arg("pin");
  if (!parent_access::setPin(pin.c_str())) {
    if (parent_access::pinSet()) { redirect("/?pin=bad"); return; }
    sendPinPage("Use exactly 4 digits.");
    return;
  }
  newSession();
  redirect("/?pin=saved");
}

void handleLogout() {
  endSession();
  redirect("/");
}

bool cookieMatches() {
  if (!g_token[0] || !g_web->hasHeader("Cookie")) return false;
  const String c = g_web->header("Cookie");
  String want = "pp=";
  want += g_token;
  int at = c.indexOf(want);
  if (at < 0) return false;
  const int end = at + want.length();
  const bool startOk = at == 0 || c[at - 1] == ' ' || c[at - 1] == ';';
  const bool endOk = end == (int)c.length() || c[end] == ';';
  return startOk && endOk;
}
}  // namespace

void registerRoutes(WebServer& web) {
  g_web = &web;
  static const char* kHeaders[] = {"Cookie"};
  web.collectHeaders(kHeaders, 1);
  web.on("/login", HTTP_POST, handleLogin);
  web.on("/logout", HTTP_POST, handleLogout);
  web.on("/pin", HTTP_POST, handlePin);
}

bool allowed() {
  if (!g_web || !parent_access::pinSet()) return false;
  if (!cookieMatches() || (int32_t)(g_expiresSec - nowSec()) <= 0) return false;
  g_expiresSec = nowSec() + parent_pin::kWebSessionSec;   // sliding
  return true;
}

bool gate() {
  if (allowed()) return true;
  if (g_web->method() == HTTP_GET) sendPinPage(nullptr);
  else                             redirect("/");
  return false;
}

String parentPageSection() {
  String h;
  h += F("<h2>Parent PIN and network name</h2>");
  if (g_web && g_web->hasArg("pin"))
    h += g_web->arg("pin") == "saved" ? F("<p class='note' style='color:#cda3ff'>PIN saved.</p>")
                                      : F("<p class='note' style='color:#ff9db0'>Use exactly 4 digits.</p>");
  h += F("<form method='POST' action='/pin'><label>New parent PIN</label>"
         "<input name='pin' type='password' inputmode='numeric' pattern='[0-9]{4}' maxlength='4' "
         "autocomplete='off' required><button type='submit'>Change PIN</button></form>"
         "<form method='POST' action='/net' style='margin-top:10px'><label>Network name</label>"
         "<input name='host' maxlength='20' value='");
  h += parent_access::hostName();
  h += F("'><button type='submit'>Save name</button><p class='note'>This page is at http://");
  h += parent_access::hostName();
  h += F(".local and the setup WiFi is ");
  h += parent_access::hotspotName();
  h += F(". Letters, numbers and hyphens. Leave it empty for the default.</p></form>"
         "<form method='POST' action='/logout' style='margin-top:10px'>"
         "<button type='submit'>Lock this page</button></form>");
  return h;
}

}  // namespace parent_web
