#pragma once
// The device's one LittleFS partition ("storage", 8 MB on CoreS3), mounted
// at kStorageRoot. Mounted once and shared: photo_store keeps selfies in
// it, packs keeps content packs under /fs/packs. Because it's registered
// with the ESP-IDF VFS, plain fopen("/fs/...") works as well as LittleFS.
#include <Arduino.h>

constexpr const char* kStorageRoot = "/fs";

namespace storage {
bool begin();      // idempotent; formats the partition on first boot
bool mounted();
}
