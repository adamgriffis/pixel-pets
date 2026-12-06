// Minimal Arduino API shim for the browser/desktop simulator.
// Only what Pixel Pets' core modules actually use. Keep it small.
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <algorithm>
#include <string>

using std::min;
using std::max;

typedef bool boolean;
typedef uint8_t byte;

#ifndef PROGMEM
#define PROGMEM
#endif
#define F(s) (s)
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define pgm_read_ptr(p) (*(void* const*)(p))
#define IRAM_ATTR
#define RTC_DATA_ATTR
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

#ifndef PI
#define PI 3.14159265358979323846
#endif
#define DEG_TO_RAD 0.017453292519943295
#define RAD_TO_DEG 57.29577951308232

template <class T, class L, class H>
inline T constrain(T x, L lo, H hi) { return x < (T)lo ? (T)lo : (x > (T)hi ? (T)hi : x); }
inline long map(long x, long in_min, long in_max, long out_min, long out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

uint32_t millis();
uint32_t micros();
void delay(uint32_t ms);
void yield();
long random(long max);
long random(long min, long max);
void randomSeed(unsigned long);
uint32_t esp_random();
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return 0; }
inline int analogRead(int) { return 0; }
inline bool setCpuFrequencyMhz(uint32_t) { return true; }
inline uint32_t getCpuFrequencyMhz() { return 240; }

// ── String (subset of Arduino's) ────────────────────────────────────────────
class String {
 public:
  String() {}
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  String(char c) : s_(1, c) {}
  String(int v) : s_(std::to_string(v)) {}
  String(unsigned v) : s_(std::to_string(v)) {}
  String(long v) : s_(std::to_string(v)) {}
  String(unsigned long v) : s_(std::to_string(v)) {}
  String(float v, int dec = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", dec, v); s_ = b; }
  String(double v, int dec = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", dec, v); s_ = b; }
  const char* c_str() const { return s_.c_str(); }
  unsigned length() const { return (unsigned)s_.size(); }
  bool isEmpty() const { return s_.empty(); }
  char operator[](unsigned i) const { return i < s_.size() ? s_[i] : 0; }
  char charAt(unsigned i) const { return (*this)[i]; }
  String& operator+=(const String& o) { s_ += o.s_; return *this; }
  String& operator+=(const char* o) { s_ += o ? o : ""; return *this; }
  String& operator+=(char c) { s_ += c; return *this; }
  String& operator+=(int v) { s_ += std::to_string(v); return *this; }
  String& operator+=(unsigned v) { s_ += std::to_string(v); return *this; }
  String& operator+=(long v) { s_ += std::to_string(v); return *this; }
  String& operator+=(unsigned long v) { s_ += std::to_string(v); return *this; }
  bool concat(const String& o) { s_ += o.s_; return true; }
  bool concat(const char* o) { s_ += o ? o : ""; return true; }
  bool concat(char c) { s_ += c; return true; }
  bool operator==(const String& o) const { return s_ == o.s_; }
  bool operator==(const char* o) const { return s_ == (o ? o : ""); }
  bool operator!=(const String& o) const { return s_ != o.s_; }
  bool operator!=(const char* o) const { return !(*this == o); }
  bool operator<(const String& o) const { return s_ < o.s_; }
  bool equals(const String& o) const { return s_ == o.s_; }
  bool equalsIgnoreCase(const String& o) const { return strcasecmp(s_.c_str(), o.s_.c_str()) == 0; }
  bool startsWith(const String& p) const { return s_.rfind(p.s_, 0) == 0; }
  bool endsWith(const String& p) const { return s_.size() >= p.s_.size() && s_.compare(s_.size() - p.s_.size(), p.s_.size(), p.s_) == 0; }
  int indexOf(char c, unsigned from = 0) const { auto i = s_.find(c, from); return i == std::string::npos ? -1 : (int)i; }
  int indexOf(const String& t, unsigned from = 0) const { auto i = s_.find(t.s_, from); return i == std::string::npos ? -1 : (int)i; }
  int lastIndexOf(char c) const { auto i = s_.rfind(c); return i == std::string::npos ? -1 : (int)i; }
  String substring(unsigned from) const { return from >= s_.size() ? String() : String(s_.substr(from)); }
  String substring(unsigned from, unsigned to) const { if (from > to) std::swap(from, to); return from >= s_.size() ? String() : String(s_.substr(from, to - from)); }
  void trim() { auto b = s_.find_first_not_of(" \t\r\n"); auto e = s_.find_last_not_of(" \t\r\n"); s_ = b == std::string::npos ? "" : s_.substr(b, e - b + 1); }
  void toLowerCase() { for (auto& c : s_) c = (char)tolower((unsigned char)c); }
  void toUpperCase() { for (auto& c : s_) c = (char)toupper((unsigned char)c); }
  void replace(const String& a, const String& b) { if (a.s_.empty()) return; size_t p = 0; while ((p = s_.find(a.s_, p)) != std::string::npos) { s_.replace(p, a.s_.size(), b.s_); p += b.s_.size(); } }
  void reserve(unsigned n) { s_.reserve(n); }
  long toInt() const { return atol(s_.c_str()); }
  float toFloat() const { return (float)atof(s_.c_str()); }
  void remove(unsigned idx, unsigned cnt = (unsigned)-1) { if (idx < s_.size()) s_.erase(idx, cnt); }
  void toCharArray(char* buf, unsigned n) const { if (!n) return; strncpy(buf, s_.c_str(), n - 1); buf[n - 1] = 0; }
  const std::string& std() const { return s_; }
  // ArduinoJson writer support
  size_t write(uint8_t c) { s_ += (char)c; return 1; }
  size_t write(const uint8_t* p, size_t n) { s_.append((const char*)p, n); return n; }
 private:
  std::string s_;
};
inline String operator+(const String& a, const String& b) { String r(a); r += b; return r; }
inline String operator+(const String& a, const char* b) { String r(a); r += b; return r; }
inline String operator+(const char* a, const String& b) { String r(a); r += b; return r; }
inline String operator+(const String& a, char b) { String r(a); r += b; return r; }
inline String operator+(const String& a, int b) { String r(a); r += b; return r; }
inline String operator+(const String& a, unsigned b) { String r(a); r += b; return r; }
inline String operator+(const String& a, long b) { String r(a); r += b; return r; }
inline String operator+(const String& a, unsigned long b) { String r(a); r += b; return r; }

// ── Serial → stdout (browser console) ───────────────────────────────────────
class SimSerial {
 public:
  void begin(unsigned long) {}
  void end() {}
  operator bool() const { return true; }
  int available() { return 0; }
  int read() { return -1; }
  void flush() { fflush(stdout); }
  size_t print(const char* s) { return (size_t)printf("%s", s ? s : ""); }
  size_t print(const String& s) { return print(s.c_str()); }
  size_t print(char c) { return (size_t)printf("%c", c); }
  size_t print(int v) { return (size_t)printf("%d", v); }
  size_t print(unsigned v) { return (size_t)printf("%u", v); }
  size_t print(long v) { return (size_t)printf("%ld", v); }
  size_t print(unsigned long v) { return (size_t)printf("%lu", v); }
  size_t print(double v, int d = 2) { return (size_t)printf("%.*f", d, v); }
  size_t println() { return (size_t)printf("\n"); }
  template <class T> size_t println(const T& v) { size_t n = print(v); return n + println(); }
  size_t println(double v, int d) { size_t n = print(v, d); return n + println(); }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    va_list ap; va_start(ap, fmt); int n = vprintf(fmt, ap); va_end(ap); return n < 0 ? 0 : (size_t)n;
  }
  size_t write(uint8_t c) { return print((char)c); }
  size_t write(const uint8_t* p, size_t n) { return fwrite(p, 1, n, stdout); }
};
extern SimSerial Serial;

// ── ESP class ────────────────────────────────────────────────────────────────
class SimESP {
 public:
  void restart();
  uint32_t getFreeHeap() { return 200000; }
  uint32_t getMinFreeHeap() { return 150000; }
  uint32_t getMaxAllocHeap() { return 100000; }
  uint32_t getFreePsram() { return 8 * 1024 * 1024; }
  uint32_t getPsramSize() { return 8 * 1024 * 1024; }
  const char* getSdkVersion() { return "sim"; }
};
extern SimESP ESP;

// ── FreeRTOS bits used by main.cpp: tasks run synchronously ─────────────────
typedef void (*TaskFunction_t)(void*);
typedef void* TaskHandle_t;
typedef int BaseType_t;
typedef unsigned UBaseType_t;
#define pdPASS 1
#define pdTRUE 1
#define pdFALSE 0
#define portMAX_DELAY 0xFFFFFFFFu
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(x) (x)
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, uint32_t stack,
                                   void* param, UBaseType_t prio, TaskHandle_t* handle, int core);
BaseType_t xTaskCreate(TaskFunction_t fn, const char* name, uint32_t stack,
                       void* param, UBaseType_t prio, TaskHandle_t* handle);
void vTaskDelete(TaskHandle_t);
void vTaskDelay(uint32_t ticks);
