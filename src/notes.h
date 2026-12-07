#pragma once
// Grown-up messages for the kid, set on the parent page (/pets):
// a note the pet shows once, and up to kMaxChores daily reminders.
// NVS "notes"/"n".
#include <stdint.h>

namespace notes {

constexpr int kNoteLen   = 64;    // with the NUL
constexpr int kChoreLen  = 25;
constexpr int kMaxChores = 4;

struct Chore {
  uint16_t minute = 0;            // minute of the day, 0..1439
  uint8_t  days   = 0x7F;         // bit 0 = Sunday ... bit 6 = Saturday
  char     text[kChoreLen] = "";  // empty = slot unused
};

void        begin();

// The note: set by a parent, shown on the device until the kid taps it.
const char* note();
bool        noteUnread();
void        setNote(const char* text);   // "" clears it
void        markRead();

const Chore& chore(int i);
void         setChore(int i, const Chore& c);   // text "" clears the slot

// Call about once a second with local time. Returns the chore index that is
// due right now (once per day per chore), or -1.
int          dueChore(uint32_t localSec);

// Keeps printable ASCII, folds lower case to upper case for the pixel font,
// squeezes spaces. Used for the note and chore text.
void         clean(const char* in, char* out, int n);

}  // namespace notes
