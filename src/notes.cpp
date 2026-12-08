#include "notes.h"

#include <Preferences.h>
#include <string.h>
#include "games_logic.h"

namespace notes {
namespace {

// Bump kVersion when the layout changes; other versions are dropped.
constexpr uint8_t kVersion = 1;
struct Saved {
  char    magic[4];
  uint8_t version;
  uint8_t unread;
  uint8_t pad[2];
  char    note[kNoteLen];
  Chore   chores[kMaxChores];
};
Saved g{};
int32_t g_firedDay[kMaxChores] = {-1, -1, -1, -1};

void fresh() {
  g = Saved{};
  memcpy(g.magic, "PXNT", 4);
  g.version = kVersion;
}

void save() {
  Preferences p;
  if (p.begin("notes", false)) { p.putBytes("n", &g, sizeof g); p.end(); }
}

}  // namespace

void clean(const char* in, char* out, int n) {
  int k = 0;
  bool space = true;   // drops leading spaces
  for (; in && *in && k < n - 1; ++in) {
    char ch = *in;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
      if (space) continue;
      out[k++] = ' ';
      space = true;
      continue;
    }
    if (ch < 33 || ch > 126) continue;
    out[k++] = ch;
    space = false;
  }
  while (k > 0 && out[k - 1] == ' ') --k;
  out[k] = 0;
}

void begin() {
  fresh();
  Preferences p;
  if (!p.begin("notes", true)) return;
  Saved s;
  if (p.getBytesLength("n") == sizeof s && p.getBytes("n", &s, sizeof s) == sizeof s &&
      memcmp(s.magic, "PXNT", 4) == 0 && s.version == kVersion)
    g = s;
  p.end();
  g.note[kNoteLen - 1] = 0;
  for (auto& c : g.chores) c.text[kChoreLen - 1] = 0;
}

const char* note() { return g.note; }
bool noteUnread() { return g.unread && g.note[0]; }

void setNote(const char* text) {
  clean(text, g.note, kNoteLen);
  g.unread = g.note[0] ? 1 : 0;
  save();
}

void markRead() {
  if (!g.unread) return;
  g.unread = 0;
  save();
}

const Chore& chore(int i) {
  static const Chore none{};
  return i >= 0 && i < kMaxChores ? g.chores[i] : none;
}

void setChore(int i, const Chore& c) {
  if (i < 0 || i >= kMaxChores) return;
  Chore k = c;
  clean(c.text, k.text, kChoreLen);
  if (k.minute > 1439) k.minute = 1439;
  k.days &= 0x7F;
  g.chores[i] = k;
  g_firedDay[i] = -1;
  save();
}

int dueChore(uint32_t localSec) {
  if (!localSec) return -1;
  const int32_t day = (int32_t)(localSec / 86400u);
  const int weekday = (int)((day + 4) % 7);   // 1970-01-01 was a Thursday
  const int minute = (int)(localSec % 86400u / 60u);
  for (int i = 0; i < kMaxChores; ++i) {
    const Chore& c = g.chores[i];
    if (!c.text[0] || g_firedDay[i] == day) continue;
    if (games::choreDue(c.minute, c.days, weekday, minute)) {
      g_firedDay[i] = day;
      return i;
    }
  }
  return -1;
}

}  // namespace notes
