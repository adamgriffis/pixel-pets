// Platform glue for the simulator: Arduino timing, Serial, FreeRTOS task
// shims and an NVS (Preferences) store that persists to localStorage.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <M5Unified.h>
#include <map>
#include <vector>
#include <random>
#include <chrono>
#include <thread>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

SimSerial Serial;
SimESP ESP;
SimWiFi WiFi;

static const auto kBoot = std::chrono::steady_clock::now();
// Seeded from the clock so each visit rolls new names and skins.
static std::mt19937 g_rng((uint32_t)std::chrono::system_clock::now().time_since_epoch().count());

// The device clock. On a real pet, millis() only runs while the device is on
// and someone can see it. In a browser the page keeps running in a background
// tab, and a phone or laptop that wakes up makes the clock jump forward. The
// firmware then catches up on all that time at once, so hunger, happiness and
// energy drain while nobody is playing. This clock stops while the tab is
// hidden and drops any jump longer than kMaxGapUs, so closed or hidden time
// counts as "off": the meters stay where they were.
static constexpr uint64_t kMaxGapUs = 2000000;   // the loop never stalls 2 s on its own
static uint64_t g_lastRawUs = 0;
static uint64_t g_pausedUs  = 0;

static bool pageHidden() {
#ifdef __EMSCRIPTEN__
  return EM_ASM_INT({ return (typeof document !== 'undefined' && document.hidden) ? 1 : 0; }) != 0;
#else
  return false;
#endif
}

static uint64_t deviceUs() {
  const uint64_t raw = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - kBoot).count();
  const uint64_t gap = raw - g_lastRawUs;
  if (gap > kMaxGapUs || pageHidden()) g_pausedUs += gap;
  g_lastRawUs = raw;
  return raw - g_pausedUs;
}

uint32_t millis() { return (uint32_t)(deviceUs() / 1000); }
uint32_t micros() { return (uint32_t)deviceUs(); }

// Every blocking wait in the firmware also has to keep the SDL window alive
// (repaint + mouse/keyboard events), because on the device the panel and
// touch controller run on their own.
void sim_pump();
void delay(uint32_t ms) {
  uint32_t end = millis() + ms;
  do {
    sim_pump();
    uint32_t now = millis();
    uint32_t left = end > now ? end - now : 0;
#ifdef __EMSCRIPTEN__
    emscripten_sleep(left > 16 ? 16 : left);
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(left > 16 ? 16 : left));
#endif
  } while ((int32_t)(end - millis()) > 0);
}
void yield() {}

long random(long mx) { return mx <= 0 ? 0 : (long)(g_rng() % (uint32_t)mx); }
long random(long mn, long mx) { return mx <= mn ? mn : mn + random(mx - mn); }
void randomSeed(unsigned long s) { if (s) g_rng.seed((uint32_t)s); }
uint32_t esp_random() { return g_rng(); }

void SimESP::restart() {
  printf("[sim] ESP.restart() — reloading page\n");
#ifdef __EMSCRIPTEN__
  EM_ASM({ location.reload(); });
#endif
  exit(0);
}

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char*, uint32_t, void* p,
                                   UBaseType_t, TaskHandle_t* h, int) {
  if (h) *h = nullptr;
  fn(p);  // no threads in the browser: run to completion inline
  return pdPASS;
}
BaseType_t xTaskCreate(TaskFunction_t fn, const char* n, uint32_t s, void* p,
                       UBaseType_t pr, TaskHandle_t* h) {
  return xTaskCreatePinnedToCore(fn, n, s, p, pr, h, 0);
}
void vTaskDelete(TaskHandle_t) {}
void vTaskDelay(uint32_t ticks) { delay(ticks); }

// ── Preferences / NVS ────────────────────────────────────────────────────────
// One map for all namespaces, keyed "ns/key". Values are raw bytes.
static std::map<std::string, std::vector<uint8_t>> g_nvs;
static bool g_nvs_loaded = false;

static std::string hexEncode(const std::vector<uint8_t>& v) {
  static const char* h = "0123456789abcdef";
  std::string s; s.reserve(v.size() * 2);
  for (uint8_t b : v) { s += h[b >> 4]; s += h[b & 15]; }
  return s;
}

static void nvsSave() {
  std::string out;
  for (auto& kv : g_nvs) { out += kv.first; out += '='; out += hexEncode(kv.second); out += '\n'; }
#ifdef __EMSCRIPTEN__
  EM_ASM({ try { localStorage.setItem('pixelpets.nvs', UTF8ToString($0)); } catch (e) {} }, out.c_str());
#else
  if (FILE* f = fopen("sim_nvs.txt", "w")) { fwrite(out.data(), 1, out.size(), f); fclose(f); }
#endif
}

static void nvsLoad() {
  if (g_nvs_loaded) return;
  g_nvs_loaded = true;
  std::string in;
#ifdef __EMSCRIPTEN__
  char* s = (char*)EM_ASM_PTR({
    var v = null; try { v = localStorage.getItem('pixelpets.nvs'); } catch (e) {}
    return v ? stringToNewUTF8(v) : 0;
  });
  if (s) { in = s; free(s); }
#else
  if (FILE* f = fopen("sim_nvs.txt", "r")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) in.append(b, n); fclose(f); }
#endif
  size_t pos = 0;
  while (pos < in.size()) {
    size_t nl = in.find('\n', pos); if (nl == std::string::npos) nl = in.size();
    std::string line = in.substr(pos, nl - pos); pos = nl + 1;
    size_t eq = line.find('='); if (eq == std::string::npos) continue;
    std::vector<uint8_t> v;
    for (size_t i = eq + 1; i + 1 < line.size(); i += 2) v.push_back((uint8_t)strtoul(line.substr(i, 2).c_str(), nullptr, 16));
    g_nvs[line.substr(0, eq)] = v;
  }
}

bool Preferences::begin(const char* ns, bool) { nvsLoad(); ns_ = ns ? ns : ""; return true; }
bool Preferences::clear() {
  std::string p = ns_ + "/";
  for (auto it = g_nvs.begin(); it != g_nvs.end();) it = it->first.rfind(p, 0) == 0 ? g_nvs.erase(it) : std::next(it);
  nvsSave(); return true;
}
bool Preferences::remove(const char* k) { bool r = g_nvs.erase(ns_ + "/" + k) > 0; nvsSave(); return r; }
bool Preferences::isKey(const char* k) { return g_nvs.count(ns_ + "/" + k) > 0; }
size_t Preferences::putBytes(const char* k, const void* v, size_t n) {
  auto& slot = g_nvs[ns_ + "/" + k];
  std::vector<uint8_t> nv((const uint8_t*)v, (const uint8_t*)v + n);
  if (slot != nv) { slot = nv; nvsSave(); }
  return n;
}
size_t Preferences::getBytesLength(const char* k) {
  auto it = g_nvs.find(ns_ + "/" + k); return it == g_nvs.end() ? 0 : it->second.size();
}
size_t Preferences::getBytes(const char* k, void* buf, size_t n) {
  auto it = g_nvs.find(ns_ + "/" + k);
  if (it == g_nvs.end()) return 0;
  size_t c = std::min(n, it->second.size());
  memcpy(buf, it->second.data(), c);
  return c;
}
String Preferences::getString(const char* k, const String& d) {
  auto it = g_nvs.find(ns_ + "/" + k);
  if (it == g_nvs.end()) return d;
  return String(std::string(it->second.begin(), it->second.end()).c_str());
}
size_t Preferences::getString(const char* k, char* buf, size_t n) {
  String s = getString(k, String());
  if (!n) return 0;
  s.toCharArray(buf, (unsigned)n);
  return strlen(buf) + 1;
}

// The browser clock is already correct; the firmware only sets the clock
// from the RTC/NTP, so ignoring it is harmless.
extern "C" int settimeofday(const struct timeval*, const struct timezone*) { return 0; }
