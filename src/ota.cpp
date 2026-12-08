#include "ota.h"
#include "parent_web.h"

#if TARGET_HAS_WIFI

#include <HTTPClient.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <M5Unified.h>

#ifndef PIXELPETS_VERSION
#define PIXELPETS_VERSION ""
#endif
#ifndef PIXELPETS_BUILD
#define PIXELPETS_BUILD ""
#endif
#ifndef PIXELPETS_OTA_MANIFEST_URL
#define PIXELPETS_OTA_MANIFEST_URL ""
#endif

namespace ota {

namespace {

constexpr uint32_t kHttpTimeoutMs   = 10000;
constexpr size_t   kMaxManifestSize = 2048;

bool     g_available      = false;
char     g_availVersion[32] = "";
uint32_t g_availBuild     = 0;
String   g_availUrl;
char     g_availMd5[33]   = "";
char     g_lastError[96]  = "";
bool     g_installPending = false;
uint32_t g_installAt      = 0;

// Upload state (POST /update arrives in chunks).
bool     g_uploadOk       = false;
size_t   g_uploadBytes    = 0;

void setError(const char* msg) {
  strncpy(g_lastError, msg, sizeof(g_lastError) - 1);
  g_lastError[sizeof(g_lastError) - 1] = 0;
  Serial.printf("[ota] %s\n", g_lastError);
}

// Full-screen progress drawn straight to the panel: the pet's render loop
// is not running while an update blocks.
void drawProgress(const char* title, int pct) {
  auto& d = M5.Display;
  static int lastPct = -2;
  if (pct == lastPct) return;
  if (lastPct == -2 || pct < 0) {
    d.fillScreen(TFT_BLACK);
    d.setTextDatum(middle_center);
    d.setTextColor(TFT_WHITE, TFT_BLACK);
    d.setTextSize(2);
    d.drawString(title, d.width() / 2, d.height() / 2 - 30);
    d.setTextSize(1);
    d.drawString("Bitte nicht ausschalten / Please keep on", d.width() / 2, d.height() / 2 + 40);
    d.drawRect(40, d.height() / 2 - 8, d.width() - 80, 16, TFT_WHITE);
  }
  lastPct = pct;
  if (pct >= 0) {
    int w = (d.width() - 84) * pct / 100;
    d.fillRect(42, d.height() / 2 - 6, w, 12, 0xCD1F);  // the parent page's lilac
  }
}

void onFlashProgress(size_t done, size_t total) {
  if (total) drawProgress("Update...", (int)(done * 100 / total));
}

bool isHexMd5(const char* s) {
  if (!s || strlen(s) != 32) return false;
  for (const char* p = s; *p; ++p) if (!isxdigit((unsigned char)*p)) return false;
  return true;
}

// Writes the HTTP body at `url` into the idle OTA slot. Leaves the boot
// partition alone unless every check passes.
bool downloadAndFlash(const String& url, const char* md5) {
  WiFiClientSecure tls;
  // The manifest is fetched over HTTPS but without certificate pinning; the
  // MD5 from the manifest guards against truncated or corrupted downloads.
  // See docs/ota.md for the threat model.
  tls.setInsecure();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(kHttpTimeoutMs);
  if (!http.begin(tls, url)) { setError("could not open firmware URL"); return false; }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    snprintf(g_lastError, sizeof g_lastError, "firmware download HTTP %d", code);
    Serial.printf("[ota] %s\n", g_lastError);
    http.end();
    return false;
  }
  int len = http.getSize();
  if (len <= 0) { setError("firmware size unknown"); http.end(); return false; }
  if (!Update.begin((size_t)len, U_FLASH)) {
    snprintf(g_lastError, sizeof g_lastError, "no room for %d bytes: %s", len, Update.errorString());
    Serial.printf("[ota] %s\n", g_lastError);
    http.end();
    return false;
  }
  if (isHexMd5(md5)) Update.setMD5(md5);
  drawProgress("Update...", -1);
  Update.onProgress(onFlashProgress);
  size_t written = Update.writeStream(*http.getStreamPtr());
  http.end();
  if (written != (size_t)len || !Update.end(true)) {
    snprintf(g_lastError, sizeof g_lastError, "flash failed (%u/%d): %s",
             (unsigned)written, len, Update.errorString());
    Serial.printf("[ota] %s\n", g_lastError);
    Update.abort();
    drawProgress("Update fehlgeschlagen / failed", -1);
    delay(2500);
    return false;
  }
  Serial.println(F("[ota] update written, rebooting"));
  drawProgress("Fertig! / Done!", 100);
  delay(800);
  ESP.restart();
  return true;  // not reached
}

// ── Parent web routes ───────────────────────────────────────────────────────

const char kUploadPage[] =
  "<!DOCTYPE html><html><head><meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>" TARGET_NAME " update</title>"
  "<style>body{font-family:sans-serif;background:#1a0030;color:#eee;padding:20px;"
  "max-width:480px;margin:auto}h1{color:#cda3ff;text-align:center;margin-top:0}"
  "form{background:#3a1f55;padding:14px;border-radius:8px}input{width:100%;margin:10px 0}"
  "button{width:100%;padding:12px;background:#cda3ff;color:#1a0030;font-weight:bold;"
  "border:none;border-radius:6px;font-size:16px}.note{color:#aaa;font-size:12px}"
  "a{color:#cda3ff}</style></head><body><h1>Firmware</h1>"
  "<form method='POST' action='/update' enctype='multipart/form-data'>"
  "<input type='file' name='firmware' accept='.bin' required>"
  "<button type='submit'>Upload + install</button>"
  "<p class='note'>Use the app image (<b>firmware.bin</b>), not the full flash image. "
  "The pet restarts when done. If anything fails, the current firmware keeps running.</p>"
  "</form><p><a href='/'>Back</a></p></body></html>";

WebServer* g_web = nullptr;

void handleUploadPage() {
  if (!parent_web::gate()) return;
  g_web->send(200, "text/html; charset=utf-8", kUploadPage);
}

void handleUploadChunk() {
  if (!parent_web::allowed()) return;   // drop data from a visitor without the PIN
  HTTPUpload& up = g_web->upload();
  switch (up.status) {
    case UPLOAD_FILE_START:
      g_uploadOk = false;
      g_uploadBytes = 0;
      Serial.printf("[ota] upload start: %s\n", up.filename.c_str());
      // Size is unknown with multipart; let Update use the whole slot.
      if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) setError(Update.errorString());
      drawProgress("Update...", -1);
      break;
    case UPLOAD_FILE_WRITE:
      if (Update.isRunning() && Update.write(up.buf, up.currentSize) != up.currentSize) {
        setError(Update.errorString());
        Update.abort();
      }
      g_uploadBytes += up.currentSize;
      break;
    case UPLOAD_FILE_END:
      if (Update.isRunning() && Update.end(true)) {
        g_uploadOk = true;
        Serial.printf("[ota] upload ok, %u bytes\n", (unsigned)g_uploadBytes);
      } else if (!g_lastError[0]) {
        setError(Update.errorString());
      }
      break;
    case UPLOAD_FILE_ABORTED:
      Update.abort();
      setError("upload aborted");
      break;
  }
}

void handleUploadDone() {
  if (!parent_web::gate()) return;
  if (g_uploadOk) {
    g_web->send(200, "text/html; charset=utf-8",
                "<meta http-equiv='refresh' content='15;url=/'>"
                "<body style='font-family:sans-serif;background:#1a0030;color:#eee;padding:20px'>"
                "Installed. The pet is restarting&hellip;</body>");
    drawProgress("Fertig! / Done!", 100);
    delay(800);
    ESP.restart();
  } else {
    String msg = "Update failed: ";
    msg += g_lastError;
    g_web->send(500, "text/plain", msg);
    drawProgress("Update fehlgeschlagen / failed", -1);
    delay(2500);
    ESP.restart();  // the pet's own screen was overwritten; a restart redraws it cleanly
  }
}

void handleInstall() {
  if (!parent_web::gate()) return;
  if (!g_available) {
    g_web->sendHeader("Location", "/", true);
    g_web->send(303, "text/plain", "");
    return;
  }
  g_web->send(200, "text/html; charset=utf-8",
              "<meta http-equiv='refresh' content='60;url=/'>"
              "<body style='font-family:sans-serif;background:#1a0030;color:#eee;padding:20px'>"
              "Installing the update. Watch the pet's screen; it restarts when done.</body>");
  // Run it from tick(), after this response has been flushed.
  g_installPending = true;
  g_installAt = millis();
}

}  // namespace

const char* version() {
  static const char* v = (PIXELPETS_VERSION[0] ? PIXELPETS_VERSION : "dev");
  return v;
}

uint32_t build() { return (uint32_t)strtoul(PIXELPETS_BUILD, nullptr, 10); }

CheckResult check() {
  const char* url = PIXELPETS_OTA_MANIFEST_URL;
  if (!url[0]) return CheckResult::Disabled;
  if (WiFi.status() != WL_CONNECTED) { setError("not connected"); return CheckResult::Failed; }

  WiFiClientSecure tls;
  tls.setInsecure();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(kHttpTimeoutMs);
  if (!http.begin(tls, url)) { setError("could not open manifest URL"); return CheckResult::Failed; }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    snprintf(g_lastError, sizeof g_lastError, "manifest HTTP %d", code);
    http.end();
    return CheckResult::Failed;
  }
  if (http.getSize() > (int)kMaxManifestSize) { setError("manifest too large"); http.end(); return CheckResult::Failed; }
  String body = http.getString();
  http.end();

  JsonDocument doc;
  if (deserializeJson(doc, body)) { setError("manifest is not JSON"); return CheckResult::Failed; }
  uint32_t    newBuild = doc["build"] | 0u;
  const char* newVer   = doc["version"] | "";
  const char* fwUrl    = doc["url"] | "";
  const char* md5      = doc["md5"] | "";
  if (!fwUrl[0] || newBuild == 0) { setError("manifest missing build/url"); return CheckResult::Failed; }

  Serial.printf("[ota] running %s (build %u), manifest %s (build %u)\n",
                version(), (unsigned)build(), newVer, (unsigned)newBuild);
  if (newBuild <= build()) { g_available = false; return CheckResult::UpToDate; }

  g_available  = true;
  g_availBuild = newBuild;
  g_availUrl   = fwUrl;
  strncpy(g_availVersion, newVer, sizeof(g_availVersion) - 1);
  strncpy(g_availMd5, isHexMd5(md5) ? md5 : "", sizeof(g_availMd5) - 1);
  return CheckResult::Available;
}

bool        updateAvailable()  { return g_available; }
const char* availableVersion() { return g_available ? g_availVersion : ""; }
const char* lastError()        { return g_lastError; }

bool applyAvailable() {
  if (!g_available) { setError("no update available"); return false; }
  if (WiFi.status() != WL_CONNECTED) { setError("not connected"); return false; }
  return downloadAndFlash(g_availUrl, g_availMd5);
}

void registerRoutes(WebServer& web) {
  g_web = &web;
  web.on("/update", HTTP_GET, handleUploadPage);
  web.on("/update", HTTP_POST, handleUploadDone, handleUploadChunk);
  web.on("/ota/install", HTTP_POST, handleInstall);
}

void tick() {
  if (g_installPending && millis() - g_installAt > 500) {
    g_installPending = false;
    if (!applyAvailable()) ESP.restart();  // failure screen was drawn; restart to redraw the pet
  }
}

String parentPageSection(bool de) {
  String h;
  h.reserve(600);
  h += F("<h2 style='color:#cda3ff;font-size:18px'>Firmware</h2><table>");
  h += F("<tr><th>Version</th><td>");
  h += version();
  if (build()) { h += F(" (#"); h += String(build()); h += ')'; }
  h += F("</td></tr></table>");
  if (g_available) {
    h += F("<form method='POST' action='/ota/install'><p>");
    h += de ? F("Neue Version verfuegbar: ") : F("New version available: ");
    h += g_availVersion;
    h += F("</p><button type='submit'>");
    h += de ? F("Update installieren") : F("Install update");
    h += F("</button></form>");
  }
  h += F("<p><a style='color:#cda3ff' href='/update'>");
  h += de ? F("Firmware-Datei hochladen") : F("Upload a firmware file");
  h += F("</a></p>");
  return h;
}

}  // namespace ota

#else  // !TARGET_HAS_WIFI — no-ops so callers need no #if

namespace ota {
const char* version() { return "dev"; }
uint32_t    build() { return 0; }
CheckResult check() { return CheckResult::Disabled; }
bool        updateAvailable() { return false; }
const char* availableVersion() { return ""; }
bool        applyAvailable() { return false; }
const char* lastError() { return "no WiFi on this target"; }
}  // namespace ota

#endif
