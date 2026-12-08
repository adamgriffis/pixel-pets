#include "tug_link.h"
#include "target_caps.h"

#if TARGET_HAS_WIFI && !defined(TARGET_SIM)
#include <Arduino.h>
#include <WiFi.h>
#include <esp_idf_version.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <string.h>
#include "net.h"

namespace tug {
namespace {

// Packet bytes after the shared header ([0..9], net.h):
//   [10] phase: 0 = looking, 1 = playing
//   [11..12] tap count (little-endian)
//   [13..15] session nonce, random per begin()
volatile bool g_open = false;
uint8_t  g_myId[4] = {};
uint32_t g_nonce = 0;
bool     g_found = false;
uint32_t g_foundAt = 0, g_lastSend = 0;
uint8_t  g_peerMac[6] = {};
uint32_t g_peerNonce = 0;
uint16_t g_myTaps = 0;
volatile uint16_t g_peerTaps = 0;
volatile bool     g_heard = false;
volatile uint32_t g_heardNonce = 0;
uint8_t  g_heardMac[6] = {};

void onRecv(const uint8_t* mac, const uint8_t* d, int len) {
  if (!g_open || !mac || !d || len != kEspNowPacketLen) return;
  if (memcmp(d, kEspNowProtoMagic, 4) != 0 || d[5] != kMsgTug) return;
  if (memcmp(d + 6, g_myId, 4) == 0) return;   // our own echo
  const uint32_t nonce = d[13] | (d[14] << 8) | ((uint32_t)d[15] << 16);
  if (g_found && nonce != g_peerNonce) return;  // somebody else's game
  g_peerTaps = (uint16_t)(d[11] | (d[12] << 8));
  if (!g_heard) {
    memcpy(g_heardMac, mac, 6);
    g_heardNonce = nonce;
    g_heard = true;
  }
}

void send() {
  uint8_t b[kEspNowPacketLen] = {};
  memcpy(b, kEspNowProtoMagic, 4);
  b[4] = kEspNowProtoVersion;
  b[5] = kMsgTug;
  memcpy(b + 6, g_myId, 4);
  b[10] = g_found ? 1 : 0;
  b[11] = g_myTaps & 0xFF;
  b[12] = g_myTaps >> 8;
  b[13] = g_nonce & 0xFF;
  b[14] = (g_nonce >> 8) & 0xFF;
  b[15] = (g_nonce >> 16) & 0xFF;
  esp_now_send(g_found ? g_peerMac : kEspNowBroadcastMac, b, sizeof b);
}

void addPeer(const uint8_t* mac) {
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = kEspNowChannel;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

}  // namespace

void begin() {
  if (g_open) return;
  g_nonce = esp_random() & 0xFFFFFF;
  g_found = false;
  g_heard = false;
  g_myTaps = 0;
  g_peerTaps = 0;
  g_lastSend = 0;
  openEspNowRadio("tug");
  uint8_t mac[6] = {};
  WiFi.macAddress(mac);
  memcpy(g_myId, mac + 2, 4);
  if (esp_now_init() != ESP_OK) return;
#if ESP_IDF_VERSION_MAJOR >= 5
  esp_now_register_recv_cb([](const esp_now_recv_info_t* info, const uint8_t* d, int len) {
    onRecv(info ? info->src_addr : nullptr, d, len);
  });
#else
  esp_now_register_recv_cb(onRecv);
#endif
  addPeer(kEspNowBroadcastMac);
  esp_wifi_set_ps(WIFI_PS_NONE);
  g_open = true;
}

void end() {
  if (!g_open) return;
  g_open = false;
  esp_now_unregister_recv_cb();
  esp_now_deinit();
  closeEspNowRadio();
}

void tick(uint32_t now) {
  if (!g_open) return;
  if (!g_found && g_heard) {
    memcpy(g_peerMac, g_heardMac, 6);
    g_peerNonce = g_heardNonce;
    addPeer(g_peerMac);
    g_found = true;
    g_foundAt = now;
    g_peerTaps = 0;
  }
  // Looking: a hello every 250 ms. Playing: the count every 120 ms (unicast,
  // with ACK and retries), which also tells the partner we found them.
  if (now - g_lastSend >= (g_found ? 120u : 250u + (esp_random() % 60))) {
    g_lastSend = now;
    send();
  }
}

bool     partnerFound() { return g_found; }
uint32_t foundAtMs() { return g_foundAt; }
void     sendTaps(uint16_t taps) { g_myTaps = taps; }
uint16_t partnerTaps() { return g_peerTaps; }

}  // namespace tug

#else  // no Wi-Fi radio (simulator, Pip): nobody to find

namespace tug {
void     begin() {}
void     end() {}
void     tick(uint32_t) {}
bool     partnerFound() { return false; }
uint32_t foundAtMs() { return 0; }
void     sendTaps(uint16_t) {}
uint16_t partnerTaps() { return 0; }
}  // namespace tug

#endif
