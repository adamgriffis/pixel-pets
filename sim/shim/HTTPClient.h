// HTTP shim: the simulator is offline, every request fails cleanly so the
// firmware's normal "no network" paths run.
#pragma once
#include "Arduino.h"
#define HTTP_CODE_OK 200
class HTTPClient {
 public:
  void setConnectTimeout(int32_t) {}
  void setTimeout(uint16_t) {}
  void setReuse(bool) {}
  void setUserAgent(const String&) {}
  void addHeader(const String&, const String&) {}
  bool begin(const String&) { return true; }
  bool begin(const char*) { return true; }
  int GET() { return -1; }
  int POST(const String&) { return -1; }
  String getString() { return String(); }
  int getSize() { return -1; }
  void end() {}
};
