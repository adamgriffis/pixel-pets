#include "pets.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <Preferences.h>
#include <string.h>
#include <time.h>

#include "packs.h"
#include "pet_names.h"
#include "skins.h"
#include "target_caps.h"

namespace pets {
namespace {

struct Saved {
  char     magic[4];             // "PXPR"
  uint16_t version;
  uint8_t  count;
  int8_t   active;
  uint32_t nextUid;
  Pet      pets[kMaxPets];
};

Saved    g_s{};
Settings g_set{};
bool     g_activeChanged = false;

struct Album {
  uint8_t    count;
  char       fresh[25];          // newest unseen card
  AlbumEntry e[kAlbumMax];
};
Album g_album{};

void saveAlbum() {
  Preferences p;
  if (!p.begin("roster", false)) return;
  p.putBytes("album", &g_album, sizeof g_album);
  p.end();
}

void unlockAlbum(const Pet& pet, uint32_t now) {
  if (albumFind(pet.species) || g_album.count >= kAlbumMax) return;
  AlbumEntry& a = g_album.e[g_album.count++];
  a = AlbumEntry{};
  strncpy(a.species, pet.species, sizeof a.species - 1);
  strncpy(a.byName, pet.name, sizeof a.byName - 1);
  a.unlockedAt = now;
  strncpy(g_album.fresh, pet.species, sizeof g_album.fresh - 1);
  saveAlbum();
}

void loadSettings() {
  Preferences p;
  if (!p.begin("pets", true)) return;
  g_set.maxGrowing = p.getUChar("mg", 1);
  g_set.maxPets    = p.getUChar("mp", 5);
  g_set.pace       = (growth::Pace)p.getUChar("pace", 0);
  p.end();
  if (g_set.maxGrowing < 1 || g_set.maxGrowing > 3) g_set.maxGrowing = 1;
  if (g_set.maxPets < 1 || g_set.maxPets > kMaxPets) g_set.maxPets = 5;
  if ((uint8_t)g_set.pace > 1) g_set.pace = growth::Pace::Easy;
}

void reset() {
  g_s = Saved{};
  memcpy(g_s.magic, "PXPR", 4);
  g_s.version = kSaveVersion;
  g_s.active = -1;
  g_s.nextUid = 1;
}

bool speciesInstalled(const char* id) {
  for (uint8_t i = 0; i < packs::count(); ++i)
    if (strcmp(packs::info(i)->id, id) == 0) return true;
  return false;
}

uint32_t mix(uint32_t v) {
  v ^= v >> 16; v *= 0x7feb352dU; v ^= v >> 15; v *= 0x846ca68bU; v ^= v >> 16;
  return v;
}

}  // namespace

void save() {
  Preferences p;
  if (!p.begin("roster", false)) return;
  p.putBytes("data", &g_s, sizeof g_s);
  p.end();
}

void begin() {
  loadSettings();
  reset();
  Preferences p;
  if (p.begin("roster", true)) {
    Saved tmp;
    const size_t n = p.getBytesLength("data");
    if (n == sizeof tmp && p.getBytes("data", &tmp, sizeof tmp) == sizeof tmp &&
        memcmp(tmp.magic, "PXPR", 4) == 0) {
      if (tmp.version == kSaveVersion && tmp.count <= kMaxPets) {
        g_s = tmp;
      } else {
        // Saved under other rules: never resume it (design doc: Saves).
        Serial.printf("[pets] roster version %u != %u, starting fresh\n", tmp.version, kSaveVersion);
      }
    } else if (n) {
      Serial.println(F("[pets] roster unreadable, starting fresh"));
    }
    p.end();
  }
  if (p.begin("roster", true)) {
    if (p.getBytesLength("album") == sizeof g_album) p.getBytes("album", &g_album, sizeof g_album);
    if (g_album.count > kAlbumMax) g_album = Album{};
    p.end();
  }
  if (g_s.active >= g_s.count) g_s.active = g_s.count ? 0 : -1;
  if (g_s.active >= 0) setActive((uint8_t)g_s.active);
}

uint8_t count() { return g_s.count; }
Pet* at(uint8_t i) { return i < g_s.count ? &g_s.pets[i] : nullptr; }
int activeIndex() { return g_s.active; }
Pet* active() { return g_s.active >= 0 ? &g_s.pets[g_s.active] : nullptr; }

bool setActive(uint8_t i) {
  if (i >= g_s.count) return false;
  Pet& p = g_s.pets[i];
  g_s.active = (int8_t)i;
  if (!packs::setActive(p.species)) return false;
  packs::setSkin(p.morph, p.skinSeed);
  return true;
}

const Settings& settings() { return g_set; }

void setSettings(const Settings& s) {
  g_set = s;
  if (g_set.maxGrowing < 1) g_set.maxGrowing = 1;
  if (g_set.maxGrowing > 3) g_set.maxGrowing = 3;
  if (g_set.maxPets < 1) g_set.maxPets = 1;
  if (g_set.maxPets > kMaxPets) g_set.maxPets = kMaxPets;
  Preferences p;
  if (!p.begin("pets", false)) return;
  p.putUChar("mg", g_set.maxGrowing);
  p.putUChar("mp", g_set.maxPets);
  p.putUChar("pace", (uint8_t)g_set.pace);
  p.end();
}

bool isGrowing(const Pet& p) { return p.g.stage != growth::Stage::Adult; }

uint8_t growingCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < g_s.count; ++i) if (isGrowing(g_s.pets[i])) ++n;
  return n;
}

AdoptBlock adoptBlock() {
  if (packs::count() == 0) return AdoptBlock::NoSpecies;
  if (g_s.count >= g_set.maxPets || g_s.count >= kMaxPets) return AdoptBlock::Full;
  if (growingCount() >= g_set.maxGrowing) return AdoptBlock::Growing;
  return AdoptBlock::None;
}

void rollName(Pet& p, uint32_t seed) {
  const char* taken[kMaxPets];
  int n = 0;
  for (uint8_t i = 0; i < g_s.count; ++i)
    if (&g_s.pets[i] != &p) taken[n++] = g_s.pets[i].name;
  pet_names::pick(seed, taken, n, p.name, sizeof p.name);
}

Pet* adopt(const char* species, uint32_t now, uint32_t seed) {
  if (adoptBlock() != AdoptBlock::None || !speciesInstalled(species)) return nullptr;
  Pet& p = g_s.pets[g_s.count];
  p = Pet{};
  p.uid = g_s.nextUid++;
  strncpy(p.species, species, sizeof p.species - 1);
  p.needs = Needs{80, 80, 80};
  p.adoptedAt = now;
  p.g.lastTick = now;
  ++g_s.count;
  rollName(p, seed);
  setActive(g_s.count - 1);
  save();
  return &p;
}

void hatch(Pet& p, uint32_t now, uint32_t seed) {
  uint8_t weights[skins::kMaxMorphs] = {};
  const uint8_t n = packs::morphsOf(p.species, weights);
  // Prefer a morph no other pet of this species has (skins feel unique).
  bool taken[skins::kMaxMorphs] = {};
  for (uint8_t i = 0; i < g_s.count; ++i) {
    const Pet& o = g_s.pets[i];
    if (&o != &p && strcmp(o.species, p.species) == 0 && o.morph < skins::kMaxMorphs) taken[o.morph] = true;
  }
  p.morph = (uint8_t)skins::pickMorph(weights, n ? n : 1, seed, taken);
  p.skinSeed = mix(seed ^ p.uid) | 1;   // never 0 (0 = exact pack colours)
  growth::hatch(p.g, now);
  p.hatchedAt = now;
  p.needs = Needs{90, 90, 70};
  p.growingStage = (uint8_t)growth::Stage::Baby;
  if (active() == &p) packs::setSkin(p.morph, p.skinSeed);
  save();
}

void rename(uint8_t i, const char* name) {
  if (i >= g_s.count || !name || !name[0]) return;
  strncpy(g_s.pets[i].name, name, sizeof g_s.pets[i].name - 1);
  g_s.pets[i].name[sizeof g_s.pets[i].name - 1] = 0;
  save();
}

uint8_t albumCount() { return g_album.count; }
const AlbumEntry* albumFind(const char* species) {
  for (uint8_t i = 0; i < g_album.count; ++i)
    if (strcmp(g_album.e[i].species, species) == 0) return &g_album.e[i];
  return nullptr;
}
const char* albumNewSpecies() { return g_album.fresh; }
void albumSeen() { if (g_album.fresh[0]) { g_album.fresh[0] = 0; saveAlbum(); } }

bool takeActiveChanged() { const bool c = g_activeChanged; g_activeChanged = false; return c; }

void release(uint8_t i) {
  if (i >= g_s.count) return;
  if ((int)i == g_s.active) g_activeChanged = true;
  for (uint8_t k = i; k + 1 < g_s.count; ++k) g_s.pets[k] = g_s.pets[k + 1];
  --g_s.count;
  if (g_s.count == 0) {
    g_s.active = -1;
    packs::setActive("");
  } else {
    int a = g_s.active;
    if (a == i) a = i < g_s.count ? i : g_s.count - 1;
    else if (a > i) --a;
    setActive((uint8_t)a);
  }
  save();
}

bool tick(uint32_t now, bool activeSick) {
  if (now == 0) return false;
  bool changed = false;
  for (uint8_t i = 0; i < g_s.count; ++i) {
    Pet& p = g_s.pets[i];
    const bool sick = (int)i == g_s.active && activeSick;
    if (growth::advance(p.g, now, g_set.pace, sick)) {
      changed = true;
      p.flags |= kFlagGrewUp;
      if ((int)i != g_s.active) p.flags |= kFlagNews;
      if (p.g.stage == growth::Stage::Adult && !p.adultAt) {
        p.adultAt = now;
        unlockAlbum(p, now);
      }
    }
  }
  if (changed) save();
  return changed;
}

#if TARGET_SIM
// Simulator only: "skip ahead" buttons move the pets' clock forward so the
// five days of growing up can be tried in minutes. Kept across reloads.
static uint32_t g_skew = 0;
static bool     g_skewLoaded = false;
void growUpNow() {
  Pet* p = active();
  if (!p || p->g.stage == growth::Stage::Egg || p->g.stage == growth::Stage::Adult) return;
  p->g.growthHalfSec = growth::kAdultHours * 7200u;
  save();
}

void skipTime(uint32_t sec) {
  g_skew += sec;
  Preferences p;
  if (p.begin("pets", false)) { p.putUInt("skew", g_skew); p.end(); }
}
static uint32_t skew() {
  if (!g_skewLoaded) {
    g_skewLoaded = true;
    Preferences p;
    if (p.begin("pets", true)) { g_skew = p.getUInt("skew", 0); p.end(); }
  }
  return g_skew;
}
#else
static uint32_t skew() { return 0; }
#endif

static uint32_t localNowRaw();
uint32_t localNow() {
  const uint32_t t = localNowRaw();
  return t ? t + skew() : 0;
}

static uint32_t localNowRaw() {
  m5::rtc_datetime_t dt;
  if (M5.Rtc.getDateTime(&dt) && dt.date.year >= 2024)
    return growth::localSeconds(dt.date.year, dt.date.month, dt.date.date,
                                dt.time.hours, dt.time.minutes, dt.time.seconds);
  time_t t = time(nullptr);   // the simulator has no RTC
  struct tm lt;
  if (t > 1704067200 && localtime_r(&t, &lt))
    return growth::localSeconds(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                                lt.tm_hour, lt.tm_min, lt.tm_sec);
  return 0;
}

uint8_t eggChoices(uint32_t seed, char out[3][25]) {
  const uint8_t n = packs::count();
  if (!n) return 0;
  uint8_t picked[3];
  uint8_t k = 0;
  for (uint8_t tries = 0; k < 3 && tries < 40; ++tries) {
    const uint8_t i = (uint8_t)(mix(seed + tries * 7919u) % n);
    bool dup = false;
    for (uint8_t j = 0; j < k; ++j) if (picked[j] == i) dup = true;
    if (dup && n >= 3) continue;
    picked[k++] = i;
  }
  for (uint8_t j = 0; j < k; ++j) {
    strncpy(out[j], packs::info(picked[j])->id, 24);
    out[j][24] = 0;
  }
  return k;
}

int homeScaleQ(const Pet& p) {
  switch (p.g.stage) {
    case growth::Stage::Baby: return 5;
    case growth::Stage::Kid:  return 6;
    default:                  return 8;
  }
}

}  // namespace pets
