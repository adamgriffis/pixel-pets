// Parent page for the pets (design doc: "More than one pet" and "Pet
// passport"): limits and care pace, a passport card per pet with Rename and
// Release, and a Print button. http://<pet-ip>/pets
#include "pets_web.h"
#include "parent_web.h"

#if TARGET_HAS_WIFI
#include <WebServer.h>
#include <stdio.h>
#include "growth_logic.h"
#include "packs.h"
#include "pets.h"
#include "owner.h"
#include "steps.h"
#include "notes.h"
#include "wallet.h"
#include "games_logic.h"

namespace pets_web {
namespace {

WebServer* g_web = nullptr;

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

void backToPets() {
  g_web->sendHeader("Location", "/pets", true);
  g_web->send(303, "text/plain", "");
}

String dateText(uint32_t t) {
  if (!t) return "-";
  static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int y, m, d;
  growth::dateOf(t, y, m, d);
  char b[24];
  snprintf(b, sizeof b, "%s %d, %d", kMonths[(m - 1) % 12], d, y);
  return b;
}

const char* stageText(growth::Stage s) {
  switch (s) {
    case growth::Stage::Egg:   return "Egg";
    case growth::Stage::Baby:  return "Baby";
    case growth::Stage::Kid:   return "Kid";
    case growth::Stage::Adult: return "Adult";
  }
  return "";
}

String speciesName(const char* id) {
  for (uint8_t i = 0; i < packs::count(); ++i)
    if (strcmp(packs::info(i)->id, id) == 0) return packs::info(i)->name;
  return id;
}

String favoriteFood(const pets::Pet& p) {
  static const char* const kFoods[] = {"Apples", "Berries", "Fish"};
  int best = -1;
  for (int k = 0; k < 3; ++k)
    if (p.foodCounts[k] && (best < 0 || p.foodCounts[k] > p.foodCounts[best])) best = k;
  return best < 0 ? String("Not tried yet") : String(kFoods[best]);
}

String plural(uint32_t n, const char* one, const char* many) {
  return String(n) + " " + (n == 1 ? one : many);
}

void row(String& h, const char* k, const String& v) {
  h += F("<tr><th>"); h += k; h += F("</th><td>"); h += v; h += F("</td></tr>");
}

void handlePage() {
  if (!parent_web::gate()) return;
  const pets::Settings& st = pets::settings();
  const uint32_t now = pets::localNow();
  String h;
  h.reserve(6000);
  h += F("<!DOCTYPE html><html><head><meta charset='utf-8'>"
         "<meta name='viewport' content='width=device-width,initial-scale=1'>"
         "<title>Pets</title><style>body{font-family:sans-serif;background:#1a0030;color:#eee;"
         "padding:20px;max-width:520px;margin:auto}h1,h2{color:#cda3ff}h1{text-align:center;margin-top:0}"
         "form{background:#3a1f55;padding:12px;border-radius:8px;margin-bottom:12px}"
         "select,input{width:100%;padding:8px;font-size:16px;box-sizing:border-box}"
         "label{display:block;margin-top:8px}"
         "button{margin-top:10px;width:100%;padding:12px;background:#cda3ff;color:#1a0030;"
         "font-weight:bold;border:none;border-radius:6px;font-size:16px}"
         ".card{background:#fff7dd;color:#1e2850;border:3px solid #1e2850;border-radius:10px;"
         "padding:12px;margin:12px 0;display:grid;grid-template-columns:96px 1fr;gap:10px;break-inside:avoid}"
         ".card h3{margin:0 0 6px;font-size:20px}.card table{border-collapse:collapse;font-size:14px}"
         ".card th{text-align:left;padding:1px 8px 1px 0;font-weight:600;color:#5a5a7a}"
         "canvas{width:96px;height:96px;image-rendering:pixelated;background:#cfe6ff;border-radius:6px}"
         ".acts{grid-column:1/3;display:flex;gap:8px}.acts form{flex:1;margin:0;padding:0;background:none}"
         ".acts input{padding:6px}.acts button{margin-top:4px;padding:8px}"
         "a{color:#cda3ff}@media print{body{background:#fff;color:#000}form,.acts,.noprint{display:none}}"
         "</style></head><body><h1>Pets</h1>");

  h += F("<form method='POST' action='/pets/settings'><h2 style='margin:0'>Rules</h2>"
         "<label>Your child's name (the pets use it)<input name='owner' maxlength='15' value='");
  h += esc(owner::name());
  h += F("'></label><label>Pets growing at once<select name='mg'>");
  for (int i = 1; i <= 3; ++i) {
    h += F("<option"); if (i == st.maxGrowing) h += F(" selected"); h += '>'; h += i; h += F("</option>");
  }
  h += F("</select></label><label>Pets in total<select name='mp'>");
  for (int i = 1; i <= pets::kMaxPets; ++i) {
    h += F("<option"); if (i == st.maxPets) h += F(" selected"); h += '>'; h += i; h += F("</option>");
  }
  h += F("</select></label><label>Care needed to grow<select name='pace'>");
  h += F("<option value='0'"); if (st.pace == growth::Pace::Easy) h += F(" selected");
  h += F(">Easy: one visit a day</option><option value='1'");
  if (st.pace == growth::Pace::Normal) h += F(" selected");
  h += F(">Normal: two visits a day</option></select></label>"
         "<label>Daily step goal (0 hides the ring)<input type='number' name='sg' min='0' max='");
  h += step_goal::kMax;
  h += F("' step='500' value='");
  h += steps::goal();
  h += F("'></label><p style='margin:4px 0 0;font-size:14px'>Today so far: ");
  h += plural(steps::today(), "step", "steps");
  h += F(". The home screen shows a ring that fills up as your child walks.</p>"
         "<button type='submit'>Save rules</button></form>");

  // Steps: the last 7 days as bars, today on the right, and the streak.
  {
    const uint32_t goal = steps::goal();
    uint32_t vals[7];
    vals[6] = steps::today();
    for (int i = 0; i < 6; ++i) vals[5 - i] = steps::history(i);
    uint32_t top = goal ? goal : 1;
    for (uint32_t v : vals) if (v != games::kNoRecord && v > top) top = v;
    h += F("<form><h2 style='margin:0'>Steps this week</h2><div style='display:flex;gap:6px;align-items:flex-end;"
           "height:120px;margin-top:10px;position:relative'>");
    static const char* const kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const uint32_t ln = pets::localNow();
    const int todayWd = ln ? (int)((ln / 86400u + 4) % 7) : -1;
    for (int k = 0; k < 7; ++k) {
      const uint32_t v = vals[k];
      const bool none = v == games::kNoRecord;
      const bool hit = k == 6 ? step_goal::reached(v, goal) : steps::met(5 - k);
      const int pct = none ? 0 : (int)((uint64_t)v * 100 / top);
      h += F("<div style='flex:1;text-align:center;font-size:11px'><div title='");
      h += none ? String("no record") : String(v);
      h += F("' style='height:"); h += pct; h += F("px;background:");
      h += hit ? F("#ffbe3c") : F("#78e678");
      h += F(";border-radius:3px 3px 0 0'></div>");
      h += todayWd < 0 ? String(k == 6 ? "Today" : "") : String(k == 6 ? "Today" : kDays[(todayWd + k + 1) % 7]);
      h += F("</div>");
    }
    h += F("</div><p style='margin:8px 0 0;font-size:14px'>Gold bars met the goal. Streak: ");
    h += plural(steps::streak(), "day", "days");
    h += F(" in a row (best ");
    h += plural(steps::bestStreak(), "day", "days");
    h += F(").</p></form>");
  }

  // A note the pet shows once, and daily reminders.
  h += F("<form method='POST' action='/pets/note'><h2 style='margin:0'>Note for your child</h2>"
         "<label>The pet shows it on the home screen until it is tapped"
         "<input name='note' maxlength='63' value='");
  h += esc(notes::note());
  h += F("'></label><p style='margin:4px 0 0;font-size:14px'>");
  h += notes::note()[0] ? (notes::noteUnread() ? F("Not read yet.") : F("Read.")) : F("No note.");
  h += F(" Leave it empty to clear it.</p><button type='submit'>Send note</button></form>");

  h += F("<form method='POST' action='/pets/chores'><h2 style='margin:0'>Reminders</h2>"
         "<p style='margin:4px 0;font-size:14px'>The pet shows a reminder at this time on the days you tick "
         "(or up to 30 minutes later, if the device was asleep). Leave the text empty to turn one off.</p>");
  static const char* const kDayLetters[7] = {"S", "M", "T", "W", "T", "F", "S"};
  for (int i = 0; i < notes::kMaxChores; ++i) {
    const notes::Chore& ch = notes::chore(i);
    char t[8];
    snprintf(t, sizeof t, "%02u:%02u", (unsigned)(ch.minute / 60), (unsigned)(ch.minute % 60));
    h += F("<div style='display:flex;gap:6px;margin-top:8px'><input type='time' name='t"); h += i;
    h += F("' value='"); h += t; h += F("' style='width:7em'><input name='x"); h += i;
    h += F("' maxlength='24' placeholder='Brush teeth' value='"); h += esc(ch.text); h += F("'></div><div>");
    for (int d = 0; d < 7; ++d) {
      h += F("<label style='display:inline;margin-right:6px'><input type='checkbox' style='width:auto' name='d");
      h += i; h += d; h += '\''; if (ch.days & (1u << d)) h += F(" checked"); h += '>'; h += kDayLetters[d];
      h += F("</label>");
    }
    h += F("</div>");
  }
  h += F("<button type='submit'>Save reminders</button></form>");

  // Coins from games, walking and care, and what was bought.
  h += F("<form><h2 style='margin:0'>Coins and shop</h2><p style='margin:4px 0 0;font-size:14px'>");
  h += plural(wallet::coins(), "coin", "coins");
  h += F(" saved (");
  h += plural(wallet::careCoins(), "coin", "coins");
  h += F(" earned in all from walking, a happy pet and growing up; the rest come from games). Bought: ");
  bool any = false;
  for (int i = 0; i < shop::kCount; ++i) {
    if (!wallet::owns(i)) continue;
    if (any) h += F(", ");
    any = true;
    String n = shop::kItems[i].name;
    n.toLowerCase();
    h += n;
  }
  if (!any) h += F("nothing yet");
  h += F(".</p></form>");

  h += F("<h2>Pet passports</h2><p class='noprint'><button type='button' onclick='print()'>Print passports</button></p>");
  if (pets::count() == 0) h += F("<p>No pets yet. Your child can adopt an egg on the device.</p>");
  for (uint8_t i = 0; i < pets::count(); ++i) {
    const pets::Pet& p = *pets::at(i);
    h += F("<div class='card'><canvas width='64' height='64' data-i='"); h += i; h += F("'></canvas><div><h3>");
    h += esc(p.name); h += F("</h3><table>");
    if (owner::name()[0]) row(h, "Owner", esc(owner::name()));
    row(h, "Species", esc(speciesName(p.species).c_str()));
    row(h, "Stage", stageText(p.g.stage));
    if (p.g.stage != growth::Stage::Egg) {
      row(h, "Birthday", dateText(p.hatchedAt));
      if (now > p.hatchedAt) row(h, "Age", plural((now - p.hatchedAt) / 86400u, "day", "days"));
      row(h, "Colors", esc(packs::morphName(p.species, p.morph)));
      if (p.g.stage == growth::Stage::Adult) {
        row(h, "Grown up", dateText(p.adultAt));
      } else {
        const uint32_t pct = 100 - growth::hoursToAdult(p.g) * 100 / growth::kAdultHours;
        row(h, "Growing", String(pct) + "% (care meter " + growth::carePoints(p.g) + "/100)");
      }
      row(h, "Favorite food", favoriteFood(p));
    } else {
      row(h, "Adopted", dateText(p.adoptedAt));
      row(h, "Warmth", String(p.g.warmth) + "%");
    }
    h += F("</table></div><div class='acts'>"
           "<form method='POST' action='/pets/rename'><input type='hidden' name='i' value='");
    h += i;
    h += F("'><input name='name' maxlength='15' placeholder='New name'><button type='submit'>Rename</button></form>"
           "<form method='POST' action='/pets/release' onsubmit=\"return confirm('Release ");
    h += esc(p.name);
    h += F(" back to the wild? This can\\'t be undone.')\"><input type='hidden' name='i' value='");
    h += i;
    h += F("'><button type='submit'>Release</button></form></div></div>");
  }
  // Draw each passport sprite from /pets/sprite (64x64 indices + RGB565 palette).
  h += F("<script>document.querySelectorAll('canvas[data-i]').forEach(async c=>{"
         "const r=await fetch('/pets/sprite?i='+c.dataset.i);if(!r.ok)return;"
         "const b=new Uint8Array(await r.arrayBuffer());const x=c.getContext('2d');"
         "const im=x.createImageData(64,64);for(let k=0;k<4096;k++){const j=b[512+k];if(!j)continue;"
         "const v=b[2*j]|b[2*j+1]<<8;im.data[4*k]=(v>>11)*255/31;im.data[4*k+1]=((v>>5)&63)*255/63;"
         "im.data[4*k+2]=(v&31)*255/31;im.data[4*k+3]=255}x.putImageData(im,0,0)})</script>");
  h += F("<p class='noprint'><a href='/packs'>Species packs</a> &middot; <a href='/'>Back</a></p></body></html>");
  g_web->send(200, "text/html; charset=utf-8", h);
}

void handleNote() {
  if (!parent_web::gate()) return;
  notes::setNote(g_web->arg("note").c_str());
  backToPets();
}

void handleChores() {
  if (!parent_web::gate()) return;
  for (int i = 0; i < notes::kMaxChores; ++i) {
    notes::Chore ch;
    const String t = g_web->arg(String("t") + i);
    const int hh = t.substring(0, 2).toInt(), mm = t.length() >= 5 ? t.substring(3, 5).toInt() : 0;
    ch.minute = (uint16_t)((hh < 0 ? 0 : hh > 23 ? 23 : hh) * 60 + (mm < 0 ? 0 : mm > 59 ? 59 : mm));
    ch.days = 0;
    for (int d = 0; d < 7; ++d)
      if (g_web->hasArg(String("d") + i + d)) ch.days |= (uint8_t)(1u << d);
    snprintf(ch.text, sizeof ch.text, "%s", g_web->arg(String("x") + i).c_str());
    if (!ch.days) ch.days = 0x7F;   // no days ticked: every day
    notes::setChore(i, ch);
  }
  backToPets();
}

void handleSettings() {
  if (!parent_web::gate()) return;
  pets::Settings s = pets::settings();
  s.maxGrowing = (uint8_t)g_web->arg("mg").toInt();
  s.maxPets    = (uint8_t)g_web->arg("mp").toInt();
  s.pace       = g_web->arg("pace").toInt() == 1 ? growth::Pace::Normal : growth::Pace::Easy;
  pets::setSettings(s);
  if (g_web->hasArg("owner")) owner::setName(g_web->arg("owner").c_str());
  if (g_web->hasArg("sg")) steps::setGoal(step_goal::clamp(g_web->arg("sg").toInt()));
  backToPets();
}

int petArg() {
  const int i = g_web->arg("i").toInt();
  return i >= 0 && i < pets::count() ? i : -1;
}

void handleRename() {
  if (!parent_web::gate()) return;
  const int i = petArg();
  String n = g_web->arg("name");
  n.trim();
  if (i >= 0 && n.length()) pets::rename((uint8_t)i, n.c_str());
  backToPets();
}

void handleRelease() {
  if (!parent_web::gate()) return;
  const int i = petArg();
  if (i >= 0) pets::release((uint8_t)i);
  backToPets();
}

void handleSprite() {
  if (!parent_web::gate()) return;
  const int i = petArg();
  const pets::Pet* p = i >= 0 ? pets::at((uint8_t)i) : nullptr;
  static uint8_t buf[512 + 4096];
  uint16_t pal[256];
  const uint8_t* px = nullptr;
  if (!p || p->g.stage == growth::Stage::Egg ||
      !packs::previewData(p->species, p->morph, p->skinSeed, pal, &px)) {
    g_web->send(404, "text/plain", "");
    return;
  }
  for (int k = 0; k < 256; ++k) { buf[2 * k] = pal[k] & 0xFF; buf[2 * k + 1] = pal[k] >> 8; }
  memcpy(buf + 512, px, 4096);
  g_web->send_P(200, "application/octet-stream", (const char*)buf, sizeof buf);
}

}  // namespace

void registerRoutes(WebServer& web) {
  g_web = &web;
  web.on("/pets", HTTP_GET, handlePage);
  web.on("/pets/settings", HTTP_POST, handleSettings);
  web.on("/pets/note", HTTP_POST, handleNote);
  web.on("/pets/chores", HTTP_POST, handleChores);
  web.on("/pets/rename", HTTP_POST, handleRename);
  web.on("/pets/release", HTTP_POST, handleRelease);
  web.on("/pets/sprite", HTTP_GET, handleSprite);
}

String parentPageSection() {
  String h;
  h += F("<h2 style='color:#cda3ff;font-size:18px'>Pets</h2><p>");
  h += pets::count();
  h += pets::count() == 1 ? F(" pet") : F(" pets");
  if (const pets::Pet* p = pets::active()) { h += F(" &middot; out now: "); h += esc(p->name); }
  h += F(" &middot; <a style='color:#cda3ff' href='/pets'>Rules and passports</a></p>");
  return h;
}

}  // namespace pets_web
#endif
