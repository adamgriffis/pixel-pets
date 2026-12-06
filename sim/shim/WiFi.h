// WiFi shim: the simulator is always offline. Only types/calls that
// compile into main.cpp are needed; net.cpp itself is not built.
#pragma once
#include "Arduino.h"
typedef enum { WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3, WL_DISCONNECTED = 6 } wl_status_t;
typedef enum { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 } wifi_mode_t;
class IPAddress {
 public:
  IPAddress() {}
  String toString() const { return "0.0.0.0"; }
};
class SimWiFi {
 public:
  wl_status_t status() { return WL_DISCONNECTED; }
  bool isConnected() { return false; }
  bool mode(wifi_mode_t) { return true; }
  wifi_mode_t getMode() { return WIFI_OFF; }
  bool disconnect(bool = false, bool = false) { return true; }
  IPAddress localIP() { return IPAddress(); }
  String macAddress() { return "02:00:00:00:00:01"; }
  String SSID() { return ""; }
  int RSSI() { return 0; }
};
extern SimWiFi WiFi;
