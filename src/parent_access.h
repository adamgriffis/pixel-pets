#pragma once
// Parent access: the 4-digit PIN (parent_pin_logic.h) and the pet's own
// network name. Both live in NVS namespace "parent".
//
// The PIN guards the parent web page and, on the pet, turning on PARENT
// PAGE or starting WIFI setup. No PIN set means no lock: a parent sets one
// on the parent page during setup. A forgotten PIN is cleared over USB
// serial (type "PIN RESET" in the serial monitor).
#include <stddef.h>
#include <stdint.h>

namespace parent_access {

bool     pinSet();
bool     setPin(const char* pin);          // false if not 4 digits
void     clearPin();
// One try from the web page or the number pad. False when wrong or locked.
bool     checkPin(const char* pin);
uint32_t lockLeftSec();                    // 0 when not locked

// The pet's PARENT PAGE / WIFI controls stay open for a few minutes after
// the right PIN, so a parent isn't asked twice in a row.
bool     deviceOpen();
void     openDevice();

// Network name: "<name>.local" and the "<name>-setup" hotspot.
const char* hostName();
const char* hotspotName();
bool        setHostName(const char* typed);   // "" goes back to the default

// Reads serial input for "PIN RESET". Call from loop().
void     serialTick();

}  // namespace parent_access
