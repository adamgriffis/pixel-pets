// NVS shim: a flat key/value store. sim_platform.cpp persists it to the
// browser's localStorage so the pet survives a page reload.
#pragma once
#include "Arduino.h"

class Preferences {
 public:
  bool begin(const char* ns, bool readOnly = false);
  void end() {}
  bool clear();
  bool remove(const char* key);
  bool isKey(const char* key);

  size_t putUChar(const char* k, uint8_t v)   { return putBytes(k, &v, sizeof v); }
  size_t putChar(const char* k, int8_t v)     { return putBytes(k, &v, sizeof v); }
  size_t putUShort(const char* k, uint16_t v) { return putBytes(k, &v, sizeof v); }
  size_t putShort(const char* k, int16_t v)   { return putBytes(k, &v, sizeof v); }
  size_t putUInt(const char* k, uint32_t v)   { return putBytes(k, &v, sizeof v); }
  size_t putInt(const char* k, int32_t v)     { return putBytes(k, &v, sizeof v); }
  size_t putULong(const char* k, uint32_t v)  { return putBytes(k, &v, sizeof v); }
  size_t putLong(const char* k, int32_t v)    { return putBytes(k, &v, sizeof v); }
  size_t putULong64(const char* k, uint64_t v){ return putBytes(k, &v, sizeof v); }
  size_t putFloat(const char* k, float v)     { return putBytes(k, &v, sizeof v); }
  size_t putBool(const char* k, bool v)       { uint8_t b = v; return putBytes(k, &b, 1); }
  size_t putString(const char* k, const char* v) { return putBytes(k, v, strlen(v) + 1); }
  size_t putString(const char* k, const String& v) { return putString(k, v.c_str()); }
  size_t putBytes(const char* k, const void* v, size_t n);

  uint8_t  getUChar(const char* k, uint8_t d = 0)    { return get(k, d); }
  int8_t   getChar(const char* k, int8_t d = 0)      { return get(k, d); }
  uint16_t getUShort(const char* k, uint16_t d = 0)  { return get(k, d); }
  int16_t  getShort(const char* k, int16_t d = 0)    { return get(k, d); }
  uint32_t getUInt(const char* k, uint32_t d = 0)    { return get(k, d); }
  int32_t  getInt(const char* k, int32_t d = 0)      { return get(k, d); }
  uint32_t getULong(const char* k, uint32_t d = 0)   { return get(k, d); }
  int32_t  getLong(const char* k, int32_t d = 0)     { return get(k, d); }
  uint64_t getULong64(const char* k, uint64_t d = 0) { return get(k, d); }
  float    getFloat(const char* k, float d = 0)      { return get(k, d); }
  bool     getBool(const char* k, bool d = false)    { uint8_t b = d; return get(k, b) != 0; }
  String   getString(const char* k, const String& d = String());
  size_t   getString(const char* k, char* buf, size_t n);
  size_t   getBytesLength(const char* k);
  size_t   getBytes(const char* k, void* buf, size_t n);

 private:
  template <class T> T get(const char* k, T d) {
    T v; return getBytes(k, &v, sizeof v) == sizeof v ? v : d;
  }
  std::string ns_;
};
