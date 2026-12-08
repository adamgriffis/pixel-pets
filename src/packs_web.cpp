#include "packs_web.h"
#include "parent_web.h"
#include <fcntl.h>
#include <unistd.h>

#if TARGET_HAS_WIFI
#include <WebServer.h>
#include <stdio.h>
#include "packs.h"
#include "pets.h"
#include "storage.h"

namespace packs_web {
namespace {

WebServer* g_web = nullptr;
FILE*      g_upload = nullptr;
bool       g_uploadTooBig = false;
size_t     g_uploadBytes = 0;
constexpr size_t kMaxUpload = 512 * 1024;

String tmpPath() { return String(kStorageRoot) + "/packs/upload.tmp"; }

String esc(const char* s) {
  String o;
  for (; *s; ++s) {
    switch (*s) {
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '&': o += "&amp;"; break;
      case '\'': o += "&#39;"; break;
      case '"': o += "&quot;"; break;
      default: o += *s;
    }
  }
  return o;
}

void backHome() {
  g_web->sendHeader("Location", "/packs", true);
  g_web->send(303, "text/plain", "");
}

void handleChoose() {
  if (!parent_web::gate()) return;
  String id = g_web->arg("id");
  if (!packs::setActive(id.c_str())) {
    g_web->send(400, "text/plain", String("Could not switch pet: ") + packs::lastError());
    return;
  }
  backHome();
}

#if TARGET_PIXEL_UI
// Pets of this species on the device (a pack in use can't be removed).
int petsUsing(const char* id) {
  int n = 0;
  for (uint8_t i = 0; i < pets::count(); ++i) if (strcmp(pets::at(i)->species, id) == 0) ++n;
  return n;
}
#else
int petsUsing(const char*) { return 0; }
#endif

void handleDelete() {
  if (!parent_web::gate()) return;
  const String id = g_web->arg("id");
  if (petsUsing(id.c_str()) > 0) {
    g_web->send(409, "text/plain", "A pet on this device is this species. Release it first.");
    return;
  }
  packs::remove(id.c_str());
  backHome();
}

void handleUploadChunk() {
  if (!parent_web::allowed()) return;   // drop data from a visitor without the PIN
  HTTPUpload& up = g_web->upload();
  switch (up.status) {
    case UPLOAD_FILE_START:
      if (g_upload) fclose(g_upload);
      g_uploadBytes = 0;
      g_uploadTooBig = false;
      g_upload = nullptr;
      if (storage::begin()) {
        const int fd = open(tmpPath().c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) g_upload = fdopen(fd, "wb");
        if (fd >= 0 && !g_upload) close(fd);
      }
      break;
    case UPLOAD_FILE_WRITE:
      g_uploadBytes += up.currentSize;
      if (g_uploadBytes > kMaxUpload) g_uploadTooBig = true;
      if (g_upload && !g_uploadTooBig) fwrite(up.buf, 1, up.currentSize, g_upload);
      break;
    case UPLOAD_FILE_END:
    case UPLOAD_FILE_ABORTED:
      if (g_upload) { fclose(g_upload); g_upload = nullptr; }
      if (up.status == UPLOAD_FILE_ABORTED) remove(tmpPath().c_str());
      break;
  }
}

void handleUploadDone() {
  if (!parent_web::gate()) return;
  if (g_uploadTooBig) {
    remove(tmpPath().c_str());
    g_web->send(413, "text/plain", "Pack is larger than 512 KB");
    return;
  }
  if (!packs::installFromFile(tmpPath().c_str())) {
    g_web->send(400, "text/plain", String("Pack rejected: ") + packs::lastError());
    return;
  }
  backHome();
}

void handlePage() {
  if (!parent_web::gate()) return;
  String h;
  h.reserve(2000);
  h += F("<!DOCTYPE html><html><head><meta charset='utf-8'>"
         "<meta name='viewport' content='width=device-width,initial-scale=1'>"
         "<title>Pets</title><style>body{font-family:sans-serif;background:#1a0030;color:#eee;"
         "padding:20px;max-width:480px;margin:auto}h1{color:#cda3ff;text-align:center;margin-top:0}"
         "form{background:#3a1f55;padding:12px;border-radius:8px;margin-bottom:12px}"
         "select,input{width:100%;padding:8px;font-size:16px;box-sizing:border-box}"
         "button{margin-top:10px;width:100%;padding:12px;background:#cda3ff;color:#1a0030;"
         "font-weight:bold;border:none;border-radius:6px;font-size:16px}"
         "li{display:flex;justify-content:space-between;align-items:center;padding:6px 0}"
         "li form{margin:0;padding:0;background:none}li button{margin:0;width:auto;padding:6px 10px;"
         "background:#55305f;color:#eee}a{color:#cda3ff}</style></head><body><h1>Pets</h1>");
#if !TARGET_PIXEL_UI
  h += F("<form method='POST' action='/pet'><label>Active pet</label><select name='id'>"
         "<option value=''>Built-in (bear / cat / dog)</option>");
  for (uint8_t i = 0; i < packs::count(); ++i) {
    const packs::PackInfo* p = packs::info(i);
    h += F("<option value='"); h += esc(p->id); h += '\'';
    if (strcmp(p->id, packs::activeId()) == 0) h += F(" selected");
    h += '>'; h += esc(p->name); h += F("</option>");
  }
  h += F("</select><button type='submit'>Switch pet</button></form>");
#endif

  h += F("<form method='POST' action='/packs' enctype='multipart/form-data'>"
         "<label>Add a pet (.pxpk)</label><input type='file' name='pack' accept='.pxpk' required>"
         "<button type='submit'>Upload</button></form>");
  if (packs::count()) {
    h += F("<ul style='list-style:none;padding:0'>");
    for (uint8_t i = 0; i < packs::count(); ++i) {
      const packs::PackInfo* p = packs::info(i);
      h += F("<li><span>"); h += esc(p->name);
      const int using_ = petsUsing(p->id);
      if (using_ > 0) {
        h += F("</span><span>"); h += using_; h += using_ == 1 ? F(" pet uses this") : F(" pets use this");
        h += F("</span></li>");
        continue;
      }
      h += F("</span><form method='POST' action='/pet/delete'><input type='hidden' name='id' value='");
      h += esc(p->id);
      h += F("'><button type='submit'>Remove</button></form></li>");
    }
    h += F("</ul>");
  }
  h += F("<p><a href='/pets'>Pets</a> &middot; <a href='/'>Back</a></p></body></html>");
  g_web->send(200, "text/html; charset=utf-8", h);
}

}  // namespace

void registerRoutes(WebServer& web) {
  g_web = &web;
  web.on("/pet", HTTP_POST, handleChoose);
  web.on("/pet/delete", HTTP_POST, handleDelete);
  web.on("/packs", HTTP_GET, handlePage);
  web.on("/packs", HTTP_POST, handleUploadDone, handleUploadChunk);
}

// The main parent page refreshes every 10 s, which would reset a file
// picker, so pet management has its own page and the main page links to it.
String parentPageSection(bool de) {
  String h;
  h += F("<h2 style='color:#cda3ff;font-size:18px'>");
  h += de ? F("Haustier") : F("Pet");
  h += F("</h2><p>");
  h += packs::hasActivePet() ? esc(packs::activeName())
                             : String(de ? "Eingebaut" : "Built-in");
  h += F(" &middot; <a style='color:#cda3ff' href='/packs'>");
  h += de ? F("Haustiere verwalten") : F("Manage pets");
  h += F("</a></p>");
  return h;
}

}  // namespace packs_web
#endif
