// OV5640 still photo. The CAM DIP switch must be ON.
#pragma once
#include <Arduino.h>

namespace photo {
// Takes one full-size photo and saves it to SD under /pending/<name>.
// With save = false it only checks that a frame arrives. `bytes` gets the JPEG size.
bool capture(const String &name, uint8_t quality, bool save, size_t &bytes);
// Takes one photo into a new PSRAM buffer. The caller must free() it.
uint8_t *grab(uint8_t quality, size_t &bytes);
}  // namespace photo
