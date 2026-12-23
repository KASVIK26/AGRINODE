#include "storage.h"
#include <FS.h>
#include <SD_MMC.h>
#include <algorithm>

namespace {
bool mounted = false;

String baseName(const String &path) {
  return path.substring(path.lastIndexOf('/') + 1);
}

// The oldest `limit` files in a folder (names sort by age), without listing them all in memory.
std::vector<String> oldestIn(const char *folder, uint16_t limit) {
  std::vector<String> names;
  if (!mounted) return names;
  File dir = SD_MMC.open(folder);
  if (!dir) return names;
  for (String path = dir.getNextFileName(); path.length(); path = dir.getNextFileName()) {
    String name = baseName(path);
    auto at = std::lower_bound(names.begin(), names.end(), name);
    if (at - names.begin() < limit) {
      names.insert(at, name);
      if (names.size() > limit) names.pop_back();
    }
  }
  for (String &name : names) name = String(folder) + "/" + name;
  return names;
}

bool writeWhole(const String &path, const uint8_t *data, size_t size) {
  File file = SD_MMC.open(path, FILE_WRITE);
  if (!file) return false;
  bool ok = file.write(data, size) == size;
  file.close();
  if (!ok) SD_MMC.remove(path);
  return ok;
}
}  // namespace

namespace storage {

bool begin() {
  if (mounted) return true;
  SD_MMC.setPins(pins::SD_CLK, pins::SD_CMD, pins::SD_D0);
  mounted = SD_MMC.begin("/sdcard", true) && SD_MMC.cardType() != CARD_NONE;
  if (mounted) {
    for (const char *folder : { "/log", "/queue", "/pending", "/photo", "/failed" }) SD_MMC.mkdir(folder);
  }
  return mounted;
}

void end() {
  if (mounted) SD_MMC.end();
  mounted = false;
}

bool ready() {
  return mounted;
}

bool selfTest() {
  if (!begin()) return false;
  const char *path = "/selftest.txt";
  String text = "agrinode " + String(millis());
  if (!writeWhole(path, (const uint8_t *)text.c_str(), text.length())) return false;
  bool same = readFile(path) == text;
  SD_MMC.remove(path);
  return same;
}

bool appendLog(const Reading &r, const State &s) {
  if (!mounted) return false;
  String path = "/log/" + (r.timeValid ? localStamp(r.time, "%Y%m%d") : String("no-clock")) + ".csv";
  bool isNew = !SD_MMC.exists(path);
  File file = SD_MMC.open(path, FILE_APPEND);
  if (!file) return false;
  if (isNew) file.println(csvHeader());
  bool ok = file.println(toCsv(r, s)) > 0;
  file.close();
  return ok;
}

bool enqueue(uint32_t seq, const String &json) {
  if (!mounted || queueCount() >= limits::QUEUE_MAX) return false;
  char path[32];
  snprintf(path, sizeof(path), "/queue/%08lu.json", (unsigned long)seq);
  return writeWhole(path, (const uint8_t *)json.c_str(), json.length());
}

uint16_t queueCount() {
  if (!mounted) return 0;
  File dir = SD_MMC.open("/queue");
  if (!dir) return 0;
  uint16_t count = 0;
  while (dir.getNextFileName().length()) count++;
  return count;
}

std::vector<String> oldestQueued(uint16_t limit) {
  return oldestIn("/queue", limit);
}

std::vector<String> pendingPhotos(uint16_t limit) {
  return oldestIn("/pending", limit);
}

String readFile(const String &path) {
  File file = SD_MMC.open(path, FILE_READ);
  if (!file) return "";
  String text = file.readString();
  file.close();
  return text;
}

void remove(const String &path) {
  SD_MMC.remove(path);
}

bool savePhoto(const String &name, const uint8_t *data, size_t size) {
  return mounted && writeWhole("/pending/" + name, data, size);
}

void markPhotoSent(const String &path) {
  String target = "/photo/" + baseName(path);
  SD_MMC.remove(target);
  SD_MMC.rename(path, target);
}

// The count is on the card, so it survives a restart in the middle of an upload.
uint8_t notePhotoAttempt(const String &path) {
  const char *counter = "/photo_try.txt";
  String name = baseName(path);
  String saved = SD_MMC.exists(counter) ? readFile(counter) : String();
  int space = saved.lastIndexOf(' ');
  int tries = space > 0 && saved.substring(0, space) == name ? saved.substring(space + 1).toInt() : 0;
  tries = constrain(tries, 0, 200) + 1;
  String text = name + " " + String(tries);
  writeWhole(counter, (const uint8_t *)text.c_str(), text.length());
  return tries;
}

void setAsidePhoto(const String &path) {
  String target = "/failed/" + baseName(path);
  SD_MMC.remove(target);
  SD_MMC.rename(path, target);
}

uint64_t freeMegabytes() {
  return mounted ? (SD_MMC.totalBytes() - SD_MMC.usedBytes()) / (1024 * 1024) : 0;
}

}  // namespace storage
