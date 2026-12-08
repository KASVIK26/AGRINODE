// One wake's data, the settings, and the counters that survive sleep and power loss.
#pragma once
#include "node_config.h"

// Where a wake was when it last did anything. After a crash or a hang the next record
// says which step it was (crash_stage), so a restart can be traced from the dashboard.
enum Stage : uint8_t {
  ST_NONE = 0, ST_SENSORS, ST_SOIL, ST_SD, ST_PHOTO, ST_WIFI, ST_MODEM_ON, ST_GNSS,
  ST_CELL_LOCATION, ST_PPP, ST_TIME_SYNC, ST_UPLOAD, ST_LIVE, ST_LINK_OFF, ST_SLEEP
};
const char *stageName(uint8_t stage);

struct Soil {
  bool ok = false;
  float moisturePct, temperatureC, ph;
  uint16_t ec, n, p, k, salinity, tds;  // as reported by the sensor, not lab values
};

struct Reading {
  uint32_t seq = 0;
  uint32_t boot = 0;
  time_t time = 0;  // UTC
  bool timeValid = false;
  uint8_t wakeCause = 0, resetReason = 0;
  uint8_t powerMode = 0;  // 0 normal, 1 saver, 2 critical
  bool safeMode = false;

  bool bmeOk = false, ahtOk = false, luxOk = false, solarOk = false, loadOk = false;
  bool packOk = false, boardOk = false, rtcOk = false, sdOk = false;
  float airC = 0, airRh = 0, pressureHpa = 0;
  float boxC = 0, boxRh = 0;
  float lux = 0;
  float solarV = 0, solarMa = 0;
  float loadV = 0, loadMa = 0;
  float packV = 0, packPct = 0;
  float boardV = 0;  // board supply rail; equals the cell only when USB power is absent
  Soil soil;
  uint32_t soilAgeS = 0;  // above 0 when live mode repeats an earlier soil reading
  uint8_t link = 0;       // how the last upload went out: 0 none, 1 WiFi, 2 4G
  uint8_t crashStage = 0; // set on the first record after a crash, hang or brown-out
};

struct Settings {
  uint32_t version = 0;
  uint16_t intervalMin = 10;  // 5..60
  uint8_t photoHour = 11;     // IST
  uint8_t photoMinute = 0;
  uint8_t photoQuality = 10;  // JPEG 6..30, lower is better
  uint16_t soilWarmupMs = 5000;
};

struct State {
  uint32_t magic = 0;
  uint32_t seq = 0;
  uint32_t boot = 0;
  uint32_t soilErrors = 0;
  uint32_t netErrors = 0;
  uint32_t sdErrors = 0;
  uint32_t photoDay = 0;  // yyyymmdd of the last timelapse photo (IST)
  uint32_t timeSyncDay = 0;
  // result of the previous network session, sent with the next record
  int16_t lastRssiDbm = 0;
  uint32_t lastOnlineMs = 0;
  uint16_t lastSent = 0;
  // last known position
  bool gpsValid = false;  // a position is known (from GNSS or from the cell network)
  uint8_t locSource = 0;  // 0 none, 1 GNSS, 2 cell towers
  float locAccM = 0;      // cell positions only
  double lat = 0, lon = 0;
  float altM = 0;
  uint16_t gpsWait = 0;   // wakes to skip before the next GNSS attempt
  uint16_t cellWait = 0;  // the same for the cell-tower lookup
  // brown-out / hang guard
  uint8_t openCycles = 0;
  uint8_t safeCycles = 0;
};

void loadState(State &state, Settings &settings);
void saveState(const State &state);
void saveSettings(const Settings &settings);
bool applyServerSettings(const String &json, Settings &settings);
// Seconds between live records if the server asks for live mode, otherwise 0.
uint16_t replyLiveSeconds(const String &json);

String toJson(const Reading &r, const State &s, const Settings &c);
String csvHeader();
String toCsv(const Reading &r, const State &s);
String isoTime(time_t t);          // 2026-12-05T08:30:00Z
String localStamp(time_t t, const char *format);  // IST, strftime format
