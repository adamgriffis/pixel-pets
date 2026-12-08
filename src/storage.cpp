#include "storage.h"
#include <LittleFS.h>

namespace storage {
namespace { bool g_mounted = false; }

bool begin() {
  if (g_mounted) return true;
  if (!LittleFS.begin(true, kStorageRoot, 8, "storage")) {
    Serial.println(F("[storage] LittleFS mount failed"));
    return false;
  }
  g_mounted = true;
  Serial.printf("[storage] mounted %s, %u/%u KB used\n", kStorageRoot,
                (unsigned)(LittleFS.usedBytes() / 1024),
                (unsigned)(LittleFS.totalBytes() / 1024));
  return true;
}

bool mounted() { return g_mounted; }
}  // namespace storage
