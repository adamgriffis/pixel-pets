#pragma once
// Pure logic for the parent PIN and the pet's network name. No Arduino
// headers, so test/test_parent_pin runs it on the host.
//
// The PIN keeps kids out of the parent page and the pet's PARENT PAGE and
// WIFI controls. It is 4 digits, so it is a lock for curious kids, not for
// attackers: anyone with 10,000 tries or a USB cable gets past it. The
// guard below makes guessing slow (5 wrong tries lock it for 5 minutes).
#include <stddef.h>
#include <stdint.h>

namespace parent_pin {

constexpr int      kLen            = 4;
constexpr uint8_t  kMaxTries       = 5;           // wrong tries before a lock
constexpr uint32_t kLockSec        = 5 * 60;      // how long the lock lasts
constexpr uint32_t kWebSessionSec  = 30 * 60;     // page stays open after login
constexpr uint32_t kDeviceOpenSec  = 5 * 60;      // pet's controls stay open

// Exactly kLen digits, nothing else.
inline bool valid(const char* pin) {
  if (!pin) return false;
  int n = 0;
  for (; pin[n]; ++n)
    if (pin[n] < '0' || pin[n] > '9' || n >= kLen) return false;
  return n == kLen;
}

// Salted FNV-1a, stretched. It keeps the PIN from sitting in flash as
// plain text; with only 10,000 PINs it cannot stop a brute force.
inline uint32_t hash(const char* pin, uint32_t salt) {
  uint32_t h = 2166136261u;
  auto mix = [&h](uint8_t b) { h ^= b; h *= 16777619u; };
  for (int round = 0; round < 1000; ++round) {
    for (int i = 0; i < 4; ++i) mix((uint8_t)(salt >> (8 * i)));
    for (const char* p = pin; *p; ++p) mix((uint8_t)*p);
    salt = h;
  }
  return h ? h : 1;   // 0 means "no PIN set" in storage
}

// Wrong-try counter shared by the web page and the pet's number pad.
// Times are monotonic seconds (millis() / 1000).
struct Guard {
  uint8_t  fails     = 0;
  uint32_t lockUntil = 0;
};

inline uint32_t lockLeft(const Guard& g, uint32_t nowSec) {
  return (int32_t)(g.lockUntil - nowSec) > 0 ? g.lockUntil - nowSec : 0;
}
inline bool locked(const Guard& g, uint32_t nowSec) { return lockLeft(g, nowSec) > 0; }

inline void recordFail(Guard& g, uint32_t nowSec) {
  if (++g.fails >= kMaxTries) {
    g.fails     = 0;
    g.lockUntil = nowSec + kLockSec;
  }
}
inline void recordOk(Guard& g) { g.fails = 0; g.lockUntil = 0; }

// One check against the stored hash. A locked guard refuses every try,
// right or wrong, so the lock cannot be skipped.
inline bool check(Guard& g, const char* pin, uint32_t storedHash, uint32_t salt,
                  uint32_t nowSec) {
  if (locked(g, nowSec)) return false;
  if (storedHash && valid(pin) && hash(pin, salt) == storedHash) {
    recordOk(g);
    return true;
  }
  recordFail(g, nowSec);
  return false;
}

// "Try again in 3 min" / "in 40 s" for a lock with `left` seconds to go.
inline const char* waitUnit(uint32_t left, uint32_t& amount) {
  if (left >= 60) { amount = (left + 59) / 60; return amount == 1 ? "MINUTE" : "MINUTES"; }
  amount = left;
  return amount == 1 ? "SECOND" : "SECONDS";
}

}  // namespace parent_pin

namespace net_name {

constexpr size_t kMaxLen = 20;   // chars, without the terminator

// Turns a typed name into a hostname: lowercase letters, digits and single
// hyphens, no hyphen at either end. "Pet of Sam!" -> "pet-of-sam".
// Returns false (and writes "") when nothing usable is left.
inline bool clean(const char* in, char* out, size_t n) {
  if (!out || n == 0) return false;
  size_t w = 0;
  const size_t cap = (n - 1 < kMaxLen) ? n - 1 : kMaxLen;
  bool pendingHyphen = false;
  for (const char* p = in ? in : ""; *p && w < cap; ++p) {
    char c = *p;
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    const bool keep = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (!keep) {
      if (c == ' ' || c == '-' || c == '_' || c == '.') pendingHyphen = w > 0;
      continue;
    }
    if (pendingHyphen) {
      if (w + 1 >= cap) break;
      out[w++] = '-';
      pendingHyphen = false;
    }
    out[w++] = c;
  }
  out[w] = '\0';
  return w > 0;
}

// Default name when a parent has not picked one: the build's base name plus
// the last two bytes of the MAC, so two pets on one WiFi never clash.
inline void fallback(const char* base, const uint8_t mac[6], char* out, size_t n) {
  char raw[32];
  static const char kHex[] = "0123456789abcdef";
  size_t w = 0;
  for (const char* p = base; *p && w < 14; ++p) raw[w++] = *p;
  raw[w++] = '-';
  for (int i = 4; i < 6; ++i) {
    raw[w++] = kHex[mac[i] >> 4];
    raw[w++] = kHex[mac[i] & 15];
  }
  raw[w] = '\0';
  clean(raw, out, n);
}

// The setup hotspot's name: the network name plus "-setup".
inline void hotspot(const char* host, char* out, size_t n) {
  size_t w = 0;
  for (const char* p = host; *p && w + 1 < n; ++p) out[w++] = *p;
  for (const char* p = "-setup"; *p && w + 1 < n; ++p) out[w++] = *p;
  out[w] = '\0';
}

}  // namespace net_name
