#pragma once
// Sibling tug-of-war over ESP-NOW: two pets on the Tug screen find each
// other, count down together and swap tap counts while they pull.
// Uses msgType kMsgTug on the shared 16-byte "GOOG" packet (net.h);
// Friends must be closed (only one ESP-NOW receiver at a time).
// The simulator and builds without Wi-Fi get a stub that never finds anyone.
#include <stdint.h>

namespace tug {

constexpr uint8_t  kMsgTug   = 8;       // Friends uses 0..7, Pip-link 16..31
constexpr uint32_t kFindMs   = 10000;   // look this long before offering a pet match

void     begin();             // opens the radio and starts looking
void     end();
void     tick(uint32_t now);  // every frame while open
bool     partnerFound();      // a partner answered (both start the countdown)
uint32_t foundAtMs();         // millis() when the partner was found
void     sendTaps(uint16_t taps);
uint16_t partnerTaps();       // latest count heard from the partner

}  // namespace tug
