#pragma once

#include <Arduino.h>

// microSD access for config import/export. The card is on the SPI bus shared
// with the display, so all reads/writes must happen on the main loop (never
// from the async web task) to avoid colliding with LVGL's display flushes.

namespace storage {

extern const char* CONFIG_PATH;  // "/begonia/begonia-conf.json"

// Mount the card. Returns true if a card is present. Call once from setup().
bool begin();

// Whether a card was mounted (cached; safe to call from any task).
bool available();

bool exists(const char* path);
bool writeText(const char* path, const String& data);
bool readText(const char* path, String& out);

}  // namespace storage
