/*
  AGRINODE field node firmware (see ../README.md)

  Normal wake:  sensors -> soil -> save to SD -> daily photo -> upload -> sleep
                (upload goes over WiFi first if WIFI_SSID is set in secrets.h, else 4G)
  Live mode:    asked for by the server; stays awake and sends every 10 s
  Bench mode:   type b within 10 s of a power-on or RESET (115200 baud)

  Rules built into the order of work:
   - data is written to SD before the modem is powered
   - the soil sensor is read only while the modem is OFF (shared pins)
   - a wake that hangs is restarted, and repeated crashes skip modem and camera

  Board switches: CAM ON, 4G OFF, HUB OFF, USB OFF. Battery switch ON.
  NOT tested on hardware as a whole.
*/
#include <Arduino.h>
#include <SD_MMC.h>
#include <WiFi.h>
#include <sys/time.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "node_config.h"
#include "record.h"
#include "sensors.h"
#include "storage.h"
#include "photo.h"
#include "modem.h"
#include "net.h"
#include "dashboard.h"

State state;
Settings settings;
esp_timer_handle_t deadline = nullptr;
uint16_t liveSeconds = 0;  // live mode interval from the last server reply, 0 = off
uint32_t soilReadAt = 0;
RTC_DATA_ATTR bool batteryLow = false;  // below the cutoff and not yet recovered
// The step in progress. RTC_NOINIT memory is left alone by a crash or restart (RTC_DATA
// is reloaded by one). It holds noise after a power loss, so a second byte checks it.
RTC_NOINIT_ATTR uint8_t stage;
RTC_NOINIT_ATTR uint8_t stageCheck;
uint8_t crashStage = ST_NONE;  // what the previous run was doing when it died

void mark(Stage s) {
  stage = s;
  stageCheck = (uint8_t)~s;
}

// Call once at start-up: picks up the step of a run that died, then starts afresh.
void noteCrash() {
  esp_reset_reason_t why = esp_reset_reason();
  bool died = why != ESP_RST_POWERON && why != ESP_RST_DEEPSLEEP;
  if (died && stageCheck == (uint8_t)~stage && stage != ST_NONE) {
    crashStage = stage;
    Serial.printf("The last run died during: %s\n", stageName(crashStage));
  }
  mark(ST_NONE);
}

// ---------------------------------------------------------------- basics

void led(uint8_t r, uint8_t g, uint8_t b) {
  rgbLedWrite(pins::RGB, g, r, b);  // red and green are swapped on this board
}

void startDeadline() {
  esp_timer_create_args_t args = {};
  args.callback = [](void *) { esp_restart(); };
  args.name = "deadline";
  if (!deadline) esp_timer_create(&args, &deadline);
  esp_timer_start_once(deadline, (uint64_t)limits::CYCLE_DEADLINE_S * 1000000ULL);
}

void stopDeadline() {
  if (deadline) esp_timer_stop(deadline);
}

// Outputs that must be safe before anything else, including after deep sleep.
void safePins() {
  pinMode(pins::MODEM_PWR, OUTPUT);
  digitalWrite(pins::MODEM_PWR, LOW);
  sensors::soilPinsIdle();
  gpio_hold_dis((gpio_num_t)pins::MODEM_PWR);
  gpio_hold_dis((gpio_num_t)pins::SENSOR_PWR);
  gpio_deep_sleep_hold_dis();
}

bool timeIsSet() {
  return time(nullptr) > 1767225600;  // 1 January 2026
}

void deepSleep(uint32_t seconds) {
  mark(ST_SLEEP);
  sensors::sleep();
  sensors::soilPinsIdle();
  storage::end();
  digitalWrite(pins::MODEM_PWR, LOW);
  led(0, 0, 0);
  gpio_hold_en((gpio_num_t)pins::MODEM_PWR);
  gpio_hold_en((gpio_num_t)pins::SENSOR_PWR);
  gpio_deep_sleep_hold_en();
  Serial.printf("Sleeping %lu s.\n", (unsigned long)seconds);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  esp_deep_sleep_start();
}

// ---------------------------------------------------------------- one cycle

uint8_t powerModeFor(const Reading &r) {
  if (!r.packOk || r.packV < 2.5f) return 0;  // no believable pack reading
  if (r.packV < limits::PACK_CRITICAL_V) return 2;
  if (r.packV < limits::PACK_SAVER_V) return 1;
  return 0;
}

void updateBatteryLow(const Reading &r) {
  if (!r.packOk || r.packV < 2.5f) batteryLow = false;  // a failed gauge must not silence the node
  else if (r.packV < limits::PACK_CUTOFF_V) batteryLow = true;
  else if (r.packV >= limits::PACK_RESUME_V) batteryLow = false;
}

uint32_t intervalSeconds(uint8_t powerMode) {
  uint32_t minutes = settings.intervalMin;
  if (powerMode == 1) minutes = min<uint32_t>(minutes * 3, 60);
  if (powerMode == 2) minutes = 60;
  return minutes * 60;
}

bool photoDue(const Reading &r) {
  if (!r.timeValid) return false;
  uint32_t today = localStamp(r.time, "%Y%m%d").toInt();
  if (state.photoDay == today) return false;
  int minuteNow = localStamp(r.time, "%H").toInt() * 60 + localStamp(r.time, "%M").toInt();
  int wanted = settings.photoHour * 60 + settings.photoMinute;
  return minuteNow >= wanted && minuteNow < wanted + 120;  // not at night if the node was down
}

void takeDailyPhoto(const Reading &r) {
  String name = localStamp(r.time, "%Y%m%d_%H%M") + ".jpg";
  size_t bytes;
  bool done = photo::capture(name, settings.photoQuality, true, bytes);
  Serial.printf("Photo %s: %s, %u bytes\n", name.c_str(), done ? "saved" : "FAILED", (unsigned)bytes);
  if (done) state.photoDay = localStamp(r.time, "%Y%m%d").toInt();
}

// Takes settings and the live mode request from an accepted record's reply.
void handleReply(const String &reply) {
  liveSeconds = replyLiveSeconds(reply);
  if (applyServerSettings(reply, settings)) {
    saveSettings(settings);
    Serial.printf("New settings, version %lu\n", (unsigned long)settings.version);
  }
}

// Sends the queue oldest first and stops at the first failure.
uint16_t uploadQueue() {
  if (!strlen(SERVER_URL)) {
    Serial.println("No server set: records stay queued.");
    return 0;
  }
  uint16_t sent = 0;
  for (const String &path : storage::oldestQueued(limits::UPLOADS_PER_WAKE)) {
    String reply;
    int status = net::postJson(String(SERVER_URL) + INGEST_PATH, storage::readFile(path), reply);
    Serial.printf("Upload %s: %d\n", path.c_str(), status);
    if (status < 200 || status >= 300) {
      state.netErrors++;
      if (status != 400 && status != 422) return sent;
      storage::remove(path);  // a record the server calls invalid must not block the rest
      continue;               // (it is still in the daily CSV)
    }
    storage::remove(path);
    sent++;
    handleReply(reply);
  }
  for (const String &path : storage::pendingPhotos(1)) {
    if (storage::notePhotoAttempt(path) > limits::PHOTO_TRIES) {
      Serial.printf("Photo %s keeps failing: moved to /failed.\n", path.c_str());
      storage::setAsidePhoto(path);
      continue;
    }
    File file = SD_MMC.open(path, FILE_READ);
    if (!file) break;
    int status = net::postFile(String(SERVER_URL) + PHOTO_PATH + path.substring(path.lastIndexOf('/') + 1), file);
    file.close();
    Serial.printf("Upload %s: %d\n", path.c_str(), status);
    if (status >= 200 && status < 300) storage::markPhotoSent(path);
    else state.netErrors++;
  }
  return sent;
}

// Sends a fresh record every few seconds over the open connection, until the server
// turns live mode off or something goes wrong.
//  4G:   the soil sensor needs the modem off, so after LIVE_SOIL_EVERY_MS this returns
//        true and the caller reads soil again and reconnects.
//  WiFi: the modem stays off, so the soil sensor stays powered and every record has
//        a fresh soil reading.
bool liveRounds(const Reading &first, net::Link link) {
  const bool wifi = link == net::WIFI;
  Serial.printf("Live mode over %s: one record every %u s. Any key on serial stops it.\n",
                net::linkName(link), liveSeconds);
  led(0, 20, 20);
  Soil soil = first.soil;
  uint32_t soilAt = soilReadAt;
  if (wifi) {
    sensors::soilOn();
    delay(settings.soilWarmupMs);
  }
  uint8_t failures = 0;
  while (wifi || millis() - soilReadAt < limits::LIVE_SOIL_EVERY_MS) {
    stopDeadline();
    startDeadline();  // a hang is still caught, but a long live session is not
    uint32_t tick = millis();
    Reading r;
    r.boot = state.boot;
    r.seq = ++state.seq;
    r.wakeCause = first.wakeCause;
    r.resetReason = first.resetReason;
    r.link = link;
    sensors::readAll(r);
    if (wifi) {
      Soil fresh;
      if (sensors::soilPoll(fresh)) {
        soil = fresh;
        soilAt = millis();
      }
      state.lastRssiDbm = net::wifiRssi();
    }
    r.soil = soil;
    r.soilAgeS = (millis() - soilAt) / 1000;
    r.time = time(nullptr);
    r.timeValid = timeIsSet();
    r.powerMode = powerModeFor(r);
    if (r.powerMode) return false;  // battery low: back to sleeping between readings
    r.sdOk = storage::ready();
    String json = toJson(r, state, settings);
    if (r.sdOk) storage::appendLog(r, state);

    String reply;
    int status = net::postJson(String(SERVER_URL) + INGEST_PATH, json, reply);
    Serial.printf("Live %lu: %d\n", (unsigned long)r.seq, status);
    if (status >= 200 && status < 300) {
      failures = 0;
      handleReply(reply);
    } else {
      state.netErrors++;
      if (r.sdOk) storage::enqueue(r.seq, json);
      if (wifi && !net::wifiUp()) {  // the router dropped us: join again
        int dbm;
        net::wifiConnect(limits::WIFI_TIMEOUT_MS, dbm);
      }
      if (++failures >= limits::LIVE_FAILURES) return false;
    }
    if (!liveSeconds) return false;
    if (Serial.available()) {  // someone at the bench wants out
      while (Serial.available()) Serial.read();
      liveSeconds = 0;
      return false;
    }
    while (millis() - tick < liveSeconds * 1000UL) delay(50);
  }
  return true;
}

bool liveSession(const Reading &first, net::Link link) {
  bool again = liveRounds(first, link);
  if (link == net::WIFI) sensors::soilPinsIdle();
  return again;
}

// Powers the modem, finds a position now and then, and brings up the 4G data link.
bool openCell(const Reading &r) {
  modem::Status status;
  Serial.println("Powering the modem.");
  Serial.flush();
  delay(300);  // USB on a laptop can drop here
  mark(ST_MODEM_ON);
  bool registered = modem::powerOn(status, limits::NETWORK_TIMEOUT_MS);
  Serial.printf("Modem %d, SIM %d, network %d, %d dBm\n", status.answers, status.simReady,
                status.registered, status.rssiDbm);
  state.lastRssiDbm = status.rssiDbm;

  if (state.gpsWait > 0) {
    state.gpsWait--;
  } else if (status.answers && r.powerMode < 2) {
    Serial.println("Looking for a GNSS fix...");
    mark(ST_GNSS);
    bool fixed = modem::gnssFix(state.lat, state.lon, state.altM, limits::GNSS_TIMEOUT_MS);
    if (fixed) {
      state.gpsValid = true;
      state.locSource = 1;
    }
    state.gpsWait = (fixed ? limits::GNSS_EVERY_MIN : limits::GNSS_RETRY_MIN) / settings.intervalMin;
    Serial.printf("GNSS: %s\n", fixed ? "fixed" : "no fix");
  }

  // no GNSS fix so far: ask the mobile network roughly where we are
  if (registered && state.locSource != 1 && r.powerMode < 2) {
    if (state.cellWait > 0) {
      state.cellWait--;
    } else {
      mark(ST_CELL_LOCATION);
      bool found = modem::cellLocation(state.lat, state.lon, state.locAccM);
      if (found) {
        state.gpsValid = true;
        state.locSource = 2;
        state.altM = 0;
      }
      state.cellWait = (found ? limits::CELL_EVERY_MIN : limits::CELL_RETRY_MIN) / settings.intervalMin;
      Serial.printf("Cell location: %s\n", found ? "found" : "not available");
    }
  }
  mark(ST_PPP);
  return registered && modem::connect();
}

// WiFi when it is set up (long tests), else 4G. The modem stays off, and no position
// is looked up, while WiFi is set up (unless CELL_AFTER_WIFI_FAILS is on).
net::Link openLink(const Reading &r) {
  if (net::wifiConfigured()) {
    Serial.printf("Joining WiFi %s...\n", WIFI_SSID);
    mark(ST_WIFI);
    int dbm = 0;
    if (net::wifiConnect(limits::WIFI_TIMEOUT_MS, dbm)) {
      state.lastRssiDbm = dbm;
      Serial.printf("WiFi joined, %d dBm.\n", dbm);
      return net::WIFI;
    }
    state.netErrors++;
    Serial.println("WiFi did not join.");
    if (!limits::CELL_AFTER_WIFI_FAILS || r.safeMode) return net::NONE;
    Serial.println("Trying 4G instead.");
  }
  return openCell(r) ? net::CELL : net::NONE;
}

void closeLink(net::Link link) {
  mark(ST_LINK_OFF);
  if (link == net::WIFI) net::wifiDisconnect();
  else modem::powerOff();  // also safe when the modem was never started
}

// If the record could not be queued (no SD card), it is sent directly.
// Returns true if live mode wants another round straight away.
bool networkSession(const Reading &r, const String &json, bool queued) {
  bool again = false;
  liveSeconds = 0;
  state.lastSent = 0;
  uint32_t start = millis();
  net::Link link = openLink(r);
  net::setLink(link);

  if (link != net::NONE) {
    state.lastOnlineMs = millis() - start;
    uint32_t today = r.timeValid ? localStamp(r.time, "%Y%m%d").toInt() : 0;
    // also when the clock chip is there but holds no valid time (new, or it lost power)
    bool clockChipEmpty = !r.rtcOk && sensors::clockFitted();
    if (!r.timeValid || today != state.timeSyncDay || clockChipEmpty) {
      mark(ST_TIME_SYNC);
      if (net::syncTime(20000)) {
        time_t now = time(nullptr);
        bool written = sensors::setClock(now);
        if (clockChipEmpty) Serial.printf("Clock chip set: %s\n", written ? "yes" : "FAILED");
        state.timeSyncDay = localStamp(now, "%Y%m%d").toInt();
        Serial.printf("Clock set: %s\n", isoTime(now).c_str());
      }
    }
    mark(ST_UPLOAD);
    state.lastSent = uploadQueue();
    if (!queued && strlen(SERVER_URL)) {
      String reply;
      int code = net::postJson(String(SERVER_URL) + INGEST_PATH, json, reply);
      if (code >= 200 && code < 300) {
        state.lastSent++;
        handleReply(reply);
      }
    }
    if (liveSeconds && !r.powerMode && !r.safeMode) {
      saveState(state);
      stopDeadline();
      startDeadline();  // a fresh time limit for the live round
      mark(ST_LIVE);
      again = liveSession(r, link);
    }
  } else {
    state.netErrors++;
    Serial.println("No data connection this time.");
  }
  closeLink(link);
  return again;
}

// Runs one complete wake and returns the seconds to sleep, or 0 to go again at once
// (live mode).
uint32_t runCycle() {
  uint32_t started = millis();
  startDeadline();
  led(0, 0, 20);

  Reading r;
  r.boot = ++state.boot;
  r.seq = ++state.seq;
  r.wakeCause = esp_sleep_get_wakeup_cause();
  r.resetReason = esp_reset_reason();
  r.link = net::lastLink();  // how the previous upload went
  r.crashStage = crashStage;  // only the first record after a crash carries it
  crashStage = ST_NONE;

  // crash guard: a cycle that never finished counts against the next ones
  state.openCycles++;
  if (state.openCycles > limits::CRASHES_BEFORE_SAFE) {
    state.safeCycles = limits::SAFE_CYCLES;
    state.openCycles = 1;
  }
  r.safeMode = state.safeCycles > 0;
  if (r.safeMode) state.safeCycles--;
  saveState(state);

  mark(ST_SENSORS);
  sensors::readAll(r);
  updateBatteryLow(r);
  r.powerMode = batteryLow ? 2 : powerModeFor(r);
  if (!batteryLow) {
    mark(ST_SOIL);
    if (!sensors::readSoil(r.soil, settings.soilWarmupMs)) state.soilErrors++;
  }
  soilReadAt = millis();
  r.time = time(nullptr);
  r.timeValid = timeIsSet();

  mark(ST_SD);
  r.sdOk = storage::begin();
  if (!r.sdOk) state.sdErrors++;
  String json = toJson(r, state, settings);
  bool queued = false;
  if (r.sdOk) {
    if (!storage::appendLog(r, state)) state.sdErrors++;
    queued = storage::enqueue(r.seq, json);
  }
  Serial.println(json);

  bool again = false;
  if (batteryLow) {
    Serial.printf("Battery low (%.2f V): no modem, camera or soil until %.2f V.\n", r.packV, limits::PACK_RESUME_V);
  } else if (r.safeMode) {
    Serial.println("Safe mode after repeated crashes: no camera, no modem.");
  } else if (r.sdOk && r.powerMode < 2 && photoDue(r)) {
    mark(ST_PHOTO);
    takeDailyPhoto(r);
  }
  saveState(state);  // keep progress if powering the modem restarts the board
  // Safe mode still uploads over WiFi. If such a cycle also dies (openCycles above 1),
  // the next one stays offline, so the node always reaches sleep again.
  if (!batteryLow && (!r.safeMode || (net::wifiConfigured() && state.openCycles == 1))) {
    again = networkSession(r, json, queued);
  }

  state.openCycles = 0;
  saveState(state);
  stopDeadline();
  if (again) return 0;

  uint32_t interval = intervalSeconds(r.powerMode);
  uint32_t used = (millis() - started) / 1000;
  return used + 60 < interval ? interval - used : 60;
}

// ---------------------------------------------------------------- bench mode

void line(const char *name, bool pass, const String &detail = "") {
  Serial.printf("%-4s  %-22s %s\n", pass ? "PASS" : "FAIL", name, detail.c_str());
}

void printSensors() {
  Reading r;
  sensors::readAll(r);
  line((String("RTC ") + sensors::clockName()).c_str(), r.rtcOk,
       r.rtcOk ? isoTime(time(nullptr)) : "not set or missing");
  line("BME280 (outside air)", r.bmeOk,
       r.bmeOk ? String(r.airC, 1) + " C, " + String(r.airRh, 0) + " %RH, " + String(r.pressureHpa, 0) + " hPa" : "");
  line("AHT20 (box)", r.ahtOk, r.ahtOk ? String(r.boxC, 1) + " C, " + String(r.boxRh, 0) + " %RH" : "");
  line("VEML7700 (light)", r.luxOk, r.luxOk ? String(r.lux, 0) + " lux" : "");
  line("INA219 solar 0x40", r.solarOk, r.solarOk ? String(r.solarV, 2) + " V, " + String(r.solarMa, 0) + " mA" : "");
  line("INA219 5 V 0x41", r.loadOk, r.loadOk ? String(r.loadV, 2) + " V, " + String(r.loadMa, 0) + " mA" : "");
  line("MAX17048 pack", r.packOk, r.packOk ? String(r.packV, 3) + " V, " + String(r.packPct, 0) + " %" : "");
  line("MAX17048 on board", r.boardOk, r.boardOk ? String(r.boardV, 3) + " V" : "is the CAM switch ON?");
}

void printSoil() {
  Soil soil;
  Serial.println("Powering the soil sensor...");
  bool ok = sensors::readSoil(soil, settings.soilWarmupMs);
  line("Soil sensor (RS485)", ok,
       ok ? "moisture " + String(soil.moisturePct, 1) + " %, " + String(soil.temperatureC, 1) + " C, EC "
              + soil.ec + ", pH " + String(soil.ph, 1) + ", N/P/K " + soil.n + "/" + soil.p + "/" + soil.k
          : "check 12 V, A/B wires, switch");
}

void testStorageAndCamera() {
  bool sd = storage::selfTest();
  line("SD card", sd, sd ? String((uint32_t)storage::freeMegabytes()) + " MB free, "
                             + storage::queueCount() + " queued"
                         : "card seated? FAT32?");
  size_t bytes;
  bool camera = photo::capture("selftest.jpg", settings.photoQuality, false, bytes);
  line("Camera", camera, camera ? String(bytes / 1024) + " KB frame" : "CAM switch ON? ribbon?");
}

void testModem() {
  modem::Status status;
  Serial.println("Powering the modem (USB may drop for a few seconds)...");
  Serial.flush();
  delay(300);
  bool registered = modem::powerOn(status, limits::NETWORK_TIMEOUT_MS);
  line("Modem answers", status.answers);
  line("SIM", status.simReady);
  line("LTE network", registered, status.rssiDbm ? String(status.rssiDbm) + " dBm" : "antenna on MAIN?");
  if (registered) {
    bool online = modem::connect();
    line("Data (PPP)", online);
    if (online) {
      bool synced = net::syncTime(20000);
      line("Internet time", synced, synced ? isoTime(time(nullptr)) : "");
      if (synced) line("Set RTC", sensors::setClock(time(nullptr)), "checked by reading it back");
    }
  }
  modem::powerOff();
}

void testWifi() {
  if (!net::wifiConfigured()) {
    line("WiFi", false, "WIFI_SSID is empty in secrets.h");
    return;
  }
  Serial.printf("Joining WiFi %s...\n", WIFI_SSID);
  int dbm = 0;
  bool joined = net::wifiConnect(limits::WIFI_TIMEOUT_MS, dbm);
  line("WiFi joined", joined, joined ? String(dbm) + " dBm, " + WiFi.localIP().toString()
                                     : "wrong name or password? Only 2.4 GHz networks work");
  if (joined) {
    bool synced = net::syncTime(20000);
    line("Internet time", synced, synced ? isoTime(time(nullptr)) : "no internet on this WiFi?");
    if (synced) line("Set RTC", sensors::setClock(time(nullptr)), "checked by reading it back");
    if (strlen(SERVER_URL)) {
      // An empty record is refused (401 or 422), which proves the server was reached.
      String reply;
      int code = net::postJson(String(SERVER_URL) + INGEST_PATH, "{}", reply);
      line("Server reached", code > 0, code > 0 ? "HTTP " + String(code) : "no HTTPS connection");
    }
  }
  net::wifiDisconnect();
}

// How strongly the board hears the networks, again and again, so wires and the phone can
// be moved while watching. This needs no password and no internet.
void wifiSignal() {
  Serial.println("WiFi signal: -40 is strong, -80 is very weak. Any key stops.");
  WiFi.mode(WIFI_STA);
  delay(100);
  while (Serial.available()) Serial.read();  // the line ending after the s
  while (!Serial.available()) {
    int count = WiFi.scanNetworks();
    int mine = -200, other = -200;
    for (int i = 0; i < count; i++) {
      if (WiFi.SSID(i) == WIFI_SSID) mine = max(mine, (int)WiFi.RSSI(i));
      else other = max(other, (int)WiFi.RSSI(i));
    }
    Serial.printf("yours: %s   strongest other: %s   networks heard: %d\n",
                  mine > -200 ? (String(mine) + " dBm").c_str() : "not heard",
                  other > -200 ? (String(other) + " dBm").c_str() : "none", max(count, 0));
    WiFi.scanDelete();
    delay(500);
  }
  while (Serial.available()) Serial.read();
  WiFi.mode(WIFI_OFF);
}

void testGnss() {
  modem::Status status;
  Serial.println("GNSS test: antenna on GNSS, outdoors or at a window. Up to 3 minutes.");
  modem::powerOn(status, 1000);
  double lat, lon;
  float alt;
  bool fixed = status.answers && modem::gnssFix(lat, lon, alt, 180000);
  line("GNSS fix", fixed, fixed ? String(lat, 6) + ", " + String(lon, 6) : "needs open sky");
  modem::powerOff();
}

void selfTest() {
  Serial.println("\n----------- SELF TEST -----------");
  sensors::scan(Serial);
  printSensors();
  printSoil();  // before the modem: they share pins
  testStorageAndCamera();
  testWifi();
  testModem();
  line("Server", strlen(SERVER_URL) > 0, strlen(SERVER_URL) ? SERVER_URL : "not set in secrets.h (expected for now)");
  Serial.println("---------------------------------\n");
}

void testCellLocation() {
  modem::Status status;
  Serial.println("Powering the modem...");
  bool registered = modem::powerOn(status, limits::NETWORK_TIMEOUT_MS);
  line("Network", registered);
  if (registered) {
    double lat, lon;
    float accuracy;
    String raw;
    bool found = modem::cellLocation(lat, lon, accuracy, &raw);
    line("Cell location", found, found ? String(lat, 5) + ", " + String(lon, 5) + " (about " + String(accuracy, 0) + " m)" : "");
    raw.trim();
    Serial.println("Modem replied: " + raw);
    if (!found) modem::cellDiagnostics(Serial);
  }
  modem::powerOff();
}

void printMenu() {
  Serial.println("t = full self test   a = live sensors (any key stops)   i = I2C scan");
  Serial.println("o = soil sensor      p = camera + SD                    m = modem + data");
  Serial.println("g = GNSS             c = run one full cycle             x = leave bench mode");
  Serial.println("w = WiFi dashboard (all readings in a browser)   l = cell tower location");
  Serial.println("n = WiFi upload test (join, time, server)         s = WiFi signal meter");
}

// `first` is a command typed at the power-on prompt, or 0.
void benchMode(char first) {
  Serial.println("\n=== BENCH MODE ===");
  // Nothing in here may keep a field node from its readings for good.
  esp_timer_handle_t limit = nullptr;
  esp_timer_create_args_t args = {};
  args.callback = [](void *) {
    mark(ST_NONE);  // not a crash
    esp_restart();
  };
  args.name = "bench";
  esp_timer_create(&args, &limit);
  esp_timer_start_once(limit, (uint64_t)limits::BENCH_MAX_MS * 1000ULL);
  printMenu();
  uint32_t lastKey = millis();
  while (millis() - lastKey < limits::BENCH_IDLE_MS) {
    char key = first;
    first = 0;
    if (!key) {
      if (!Serial.available()) {
        delay(20);
        continue;
      }
      key = Serial.read();
    }
    if (key == '\r' || key == '\n') continue;
    led(20, 0, 20);
    if (key == 'w') dashboard::run(state, settings);
    else if (key == 't') selfTest();
    else if (key == 'i') sensors::scan(Serial);
    else if (key == 'o') printSoil();
    else if (key == 'p') testStorageAndCamera();
    else if (key == 'm') testModem();
    else if (key == 'g') testGnss();
    else if (key == 'l') testCellLocation();
    else if (key == 'n') testWifi();
    else if (key == 's') wifiSignal();
    else if (key == 'c') {
      uint32_t seconds;
      do seconds = runCycle();
      while (seconds == 0 && !Serial.available());  // live mode: a key stops after a round
      if (seconds) Serial.printf("Cycle done. It would now sleep %lu s.\n", (unsigned long)seconds);
      else Serial.println("Live mode stopped by your key.");
    }
    else if (key == 'x') break;
    else if (key == 'a') {
      while (Serial.available()) Serial.read();
      while (!Serial.available()) {
        printSensors();
        Serial.println();
        delay(2000);
      }
      while (Serial.available()) Serial.read();
    }
    led(0, 0, 0);
    printMenu();
    lastKey = millis();
  }
  esp_timer_stop(limit);
  esp_timer_delete(limit);
  Serial.println("Leaving bench mode.");
}

// Waits up to `ms` for a b or a w typed on its own, and returns it, or 0. Anything else
// is ignored: with no USB-serial adapter connected, noise can arrive on the RX pin.
char menuKeyWithin(uint32_t ms) {
  String typed;
  uint32_t start = millis(), last = 0;
  auto wanted = [&typed]() { return typed == "b" || typed == "w"; };
  while (millis() - start < ms) {
    while (Serial.available() && millis() - start < ms) {
      char c = Serial.read();
      if (c == '\r' || c == '\n') {
        if (wanted()) return typed[0];
        typed = "";
      } else {
        if (typed.length() < 8) typed += c;
        last = millis();
      }
    }
    if (typed.length() && millis() - last > 400) {
      if (wanted()) return typed[0];
      typed = "";
    }
    delay(20);
  }
  return wanted() ? typed[0] : 0;
}

// ---------------------------------------------------------------- entry

void setup() {
  safePins();
  Serial.begin(115200);
  delay(200);
  loadState(state, settings);
  Serial.printf("\nAGRINODE %s, boot %lu, reset reason %d\n", FW_VERSION,
                (unsigned long)(state.boot + 1), esp_reset_reason());
  noteCrash();

  // Only a power-on or the RESET button offers these, never a scheduled wake.
  if (esp_reset_reason() == ESP_RST_POWERON) {
    if (limits::DASHBOARD_AT_POWER_ON) {
      led(0, 15, 15);  // visible sign that the dashboard is up
      dashboard::run(state, settings, limits::POWER_ON_DASHBOARD_MS);  // x, Close, or nobody comes
      led(0, 0, 0);
    }
    Serial.println("Within 10 s: type b for bench mode, or w for the WiFi dashboard.");
    char key = menuKeyWithin(limits::BENCH_KEY_WAIT_MS);
    if (key) benchMode(key == 'w' ? 'w' : 0);
  }

  uint32_t seconds;
  do seconds = runCycle();
  while (seconds == 0);  // live mode
  deepSleep(seconds);
}

void loop() {}
