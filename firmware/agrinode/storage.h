// microSD: daily CSV log, upload queue and photos.
//   /log/YYYYMMDD.csv   every reading, never deleted by the node
//   /queue/NNNNNNNN.json  waiting for the server, deleted after it confirms
//   /pending/*.jpg      photos waiting; moved to /photo/ after upload
//   /photo/*.jpg
//   /failed/*.jpg       photos that would not upload, kept for reading off the card
#pragma once
#include "record.h"
#include <vector>

namespace storage {
bool begin();
void end();
bool ready();
bool selfTest();  // write, read back, delete

bool appendLog(const Reading &r, const State &s);
bool enqueue(uint32_t seq, const String &json);
uint16_t queueCount();
std::vector<String> oldestQueued(uint16_t limit);  // full paths, oldest first
std::vector<String> pendingPhotos(uint16_t limit);
String readFile(const String &path);
void remove(const String &path);
bool savePhoto(const String &name, const uint8_t *data, size_t size);
void markPhotoSent(const String &path);
uint8_t notePhotoAttempt(const String &path);  // counts one more try, returns the total
void setAsidePhoto(const String &path);
uint64_t freeMegabytes();
}  // namespace storage
