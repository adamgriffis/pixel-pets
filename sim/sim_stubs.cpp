// Offline stand-ins for the network modules (net.cpp, webradio.cpp,
// pip_link.cpp), which talk to ESP-IDF WiFi / ESP-NOW / I2S directly and
// are not built for the simulator. Everything reports "not connected".
#include <emscripten.h>
#include "net.h"
#include "webradio.h"
#include "pip_link.h"

// ── WiFi credentials + connection ───────────────────────────────────────────
bool            wifiHasCreds() { return false; }
uint8_t         wifiSlotsCount() { return 0; }
const WifiCred* wifiSlot(uint8_t) { return nullptr; }
const char*     wifiCachedSsid() { return ""; }
bool wifiLoadCreds() { return false; }
void wifiAddCreds(const char*, const char*) {}
void wifiClearCreds() {}
void wifiBeginAsync() {}
bool wifiSyncTimeAndDisconnect(uint32_t, uint32_t) { return false; }
bool wifiSyncTimeKeepConnected(uint32_t, uint32_t) { return false; }
bool wifiConnect(uint32_t) { return false; }
bool wifiSyncTime(uint32_t) { return false; }
void wifiPowerOff() {}
bool wifiKeepAlive(const char*) { return false; }
bool wifiRelease(const char*) { return false; }
bool wifiKeepAliveActive() { return false; }
bool wifiIsConnected() { return false; }

// ── Captive-portal setup: fail straight away ───────────────────────────────
static WifiSetupState g_setup = WifiSetupState::Idle;
void           wifiSetupBegin() { g_setup = WifiSetupState::Failed; }
void           wifiSetupCancel() { g_setup = WifiSetupState::Idle; }
void           wifiSetupTick() {}
WifiSetupState wifiSetupGetState() { return g_setup; }
const char*    wifiSetupPendingSsid() { return ""; }
uint8_t        wifiSetupScanCount() { return 0; }

// ── ESP-NOW + friends ───────────────────────────────────────────────────────
const uint8_t kEspNowBroadcastMac[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
const uint8_t kEspNowProtoMagic[4]   = {'P', 'X', 'P', 'T'};
bool openEspNowRadio(const char*) { return false; }
void closeEspNowRadio() {}

static FriendsState g_friends = FriendsState::Idle;
static uint32_t     g_friendsSince = 0;
void         friendsBegin(uint8_t, uint8_t) { g_friends = FriendsState::NoFriend; g_friendsSince = millis(); }
void         friendsEnd() { g_friends = FriendsState::Idle; }
void         friendsTick(uint32_t) {}
FriendsState friendsGetState() { return g_friends; }
uint32_t     friendsStateStartedAt() { return g_friendsSince; }
uint8_t      friendsPeerAnimal() { return 0; }
uint32_t     friendsSearchSecondsLeft() { return 0; }
void         friendsSendItem(uint8_t) {}
void         friendsSignalDone() {}
bool         friendsLocalDone() { return false; }
bool         friendsRemoteDone() { return false; }
void         friendsTriggerRendezvous() {}
bool         friendsLocalReadyActive() { return false; }
bool         friendsRemoteReadyActive() { return false; }
uint8_t              friendsRxItemCount() { return 0; }
const FriendsRxItem* friendsRxItem(uint8_t) { return nullptr; }
void                 friendsClearRxQueue() {}

// ── Parent web UI ───────────────────────────────────────────────────────────
static ParentServerState g_parent = ParentServerState::Off;
void              parentServerEnable() { g_parent = ParentServerState::Failed; }
void              parentServerDisable() { g_parent = ParentServerState::Off; }
void              parentServerTick() {}
ParentServerState parentServerGetState() { return g_parent; }
const char*       parentServerGetIp() { return "0.0.0.0"; }
void              parentServerSetStats(const ParentServerStats&) {}
bool    parentServerHasPendingLimit() { return false; }
uint8_t parentServerPendingLimit() { return 0; }
void    parentServerClearPendingLimit() {}
// The simulator page's "Ring" button stands in for the parent page.
static bool g_simRing = false;
extern "C" EMSCRIPTEN_KEEPALIVE void sim_ring() { g_simRing = true; }
bool    parentServerTakeFindRequest() { const bool r = g_simRing; g_simRing = false; return r; }
bool    parentServerStayOn() { return false; }
void    parentServerBootStart() {}

// ── Web radio ───────────────────────────────────────────────────────────────
namespace webradio {
static State g_state = State::Off;
void  start(uint8_t) { g_state = State::Error; }
void  stop() { g_state = State::Off; }
void  tick(uint32_t) {}
State state() { return g_state; }
void  setVolume(uint8_t) {}
}  // namespace webradio

// ── Pip companion link ──────────────────────────────────────────────────────
namespace pip_link {
void begin(bool) {}
void end() {}
bool isActive() { return false; }
void pause() {}
void resume() {}
void tick(uint32_t) {}
void setTreatHandler(TreatHandler) {}
void setWandHandler(WandHandler) {}
}  // namespace pip_link

// ── OTA: nothing to update in the browser ──────────────────────────────────
#include "ota.h"
namespace ota {
const char* version() { return "sim"; }
uint32_t    build() { return 0; }
CheckResult check() { return CheckResult::Disabled; }
bool        updateAvailable() { return false; }
const char* availableVersion() { return ""; }
bool        applyAvailable() { return false; }
const char* lastError() { return "simulator"; }
}  // namespace ota

// ── Storage: Emscripten's in-memory FS; packs are preloaded at /fs/packs ───
#include "storage.h"
namespace storage {
bool begin() { return true; }
bool mounted() { return true; }
}  // namespace storage
