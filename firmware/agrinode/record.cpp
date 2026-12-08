#include "record.h"
#include <Preferences.h>
#include <math.h>
#include <time.h>

namespace {
constexpr uint32_t STATE_MAGIC = 0x41470002;  // change when State changes shape

// Value of "key": <integer> in a small JSON reply.
bool findNumber(const String &json, const char *key, long &value) {
  int at = json.indexOf(String("\"") + key + "\"");
  if (at < 0) return false;
  at = json.indexOf(':', at);
  if (at < 0) return false;
  at++;
  while (at < (int)json.length() && json[at] == ' ') at++;
  if (at >= (int)json.length() || !(isDigit(json[at]) || json[at] == '-')) return false;
  value = json.substring(at).toInt();
  return true;
}

template<typename T>
void take(const String &json, const char *key, long low, long high, T &target) {
  long v;
  if (findNumber(json, key, v) && v >= low && v <= high) target = (T)v;
}

struct Json {
  String out = "{";
  void key(const char *k) {
    if (out.length() > 1) out += ',';
    out += '"';
    out += k;
    out += "\":";
  }
  void number(const char *k, double v, int decimals, bool valid = true) {
    key(k);
    if (valid && isfinite(v)) out += String(v, decimals);
    else out += "null";
  }
  void whole(const char *k, long long v, bool valid = true) {
    key(k);
    out += valid ? String(v) : String("null");
  }
  void flag(const char *k, bool v) {
    key(k);
    out += v ? "true" : "false";
  }
  void text(const char *k, const String &v) {
    key(k);
    out += '"' + v + '"';
  }
};

String cell(double v, int decimals, bool valid) {
  return valid && isfinite(v) ? "," + String(v, decimals) : String(",");
}
}  // namespace

const char *stageName(uint8_t stage) {
  static const char *const names[] = {"none", "sensors", "soil", "sd", "photo", "wifi", "modem_on", "gnss",
                                      "cell_location", "ppp", "time_sync", "upload", "live", "link_off", "sleep"};
  return stage < sizeof(names) / sizeof(names[0]) ? names[stage] : "unknown";
}

void loadState(State &state, Settings &settings) {
  Preferences prefs;
  prefs.begin("agrinode", true);
  State storedState;
  if (prefs.getBytes("state", &storedState, sizeof(storedState)) == sizeof(storedState)
      && storedState.magic == STATE_MAGIC) {
    state = storedState;
  }
  Settings storedSettings;
  if (prefs.getBytes("settings", &storedSettings, sizeof(storedSettings)) == sizeof(storedSettings)
      && storedSettings.intervalMin >= 5 && storedSettings.intervalMin <= 60) {
    settings = storedSettings;
  }
  prefs.end();
  state.magic = STATE_MAGIC;
}

void saveState(const State &state) {
  Preferences prefs;
  prefs.begin("agrinode", false);
  prefs.putBytes("state", &state, sizeof(state));
  prefs.end();
}

void saveSettings(const Settings &settings) {
  Preferences prefs;
  prefs.begin("agrinode", false);
  prefs.putBytes("settings", &settings, sizeof(settings));
  prefs.end();
}

// Server reply, e.g. {"config_version":3,"interval_min":15}. Out of range values are ignored.
bool applyServerSettings(const String &json, Settings &settings) {
  long version;
  if (!findNumber(json, "config_version", version) || version <= (long)settings.version) return false;
  take(json, "interval_min", 5, 60, settings.intervalMin);
  take(json, "photo_hour", 0, 23, settings.photoHour);
  take(json, "photo_minute", 0, 59, settings.photoMinute);
  take(json, "photo_quality", 6, 30, settings.photoQuality);
  take(json, "soil_warmup_ms", 1000, 30000, settings.soilWarmupMs);
  settings.version = version;
  return true;
}

uint16_t replyLiveSeconds(const String &json) {
  long seconds;
  return findNumber(json, "live_s", seconds) && seconds >= 10 && seconds <= 60 ? seconds : 0;
}

String isoTime(time_t t) {
  char text[24];
  struct tm parts;
  gmtime_r(&t, &parts);
  strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &parts);
  return text;
}

String localStamp(time_t t, const char *format) {
  char text[32];
  struct tm parts;
  time_t shifted = t + limits::IST_OFFSET_S;
  gmtime_r(&shifted, &parts);
  strftime(text, sizeof(text), format, &parts);
  return text;
}

String toJson(const Reading &r, const State &s, const Settings &c) {
  Json j;
  j.text("node", NODE_ID);
  j.text("fw", FW_VERSION);
  j.whole("seq", r.seq);
  j.whole("boot", r.boot);
  if (r.timeValid) j.text("time", isoTime(r.time));
  else j.whole("time", 0, false);
  j.whole("config_version", c.version);
  j.whole("wake_cause", r.wakeCause);
  j.whole("reset_reason", r.resetReason);
  j.whole("power_mode", r.powerMode);
  j.flag("safe_mode", r.safeMode);

  j.number("air_c", r.airC, 2, r.bmeOk);
  j.number("air_rh", r.airRh, 1, r.bmeOk);
  j.number("pressure_hpa", r.pressureHpa, 1, r.bmeOk);
  j.number("box_c", r.boxC, 2, r.ahtOk);
  j.number("box_rh", r.boxRh, 1, r.ahtOk);
  j.number("lux", r.lux, 0, r.luxOk);
  j.number("solar_v", r.solarV, 2, r.solarOk);
  j.number("solar_ma", r.solarMa, 1, r.solarOk);
  j.number("load_v", r.loadV, 2, r.loadOk);
  j.number("load_ma", r.loadMa, 1, r.loadOk);
  j.number("pack_v", r.packV, 3, r.packOk);
  j.number("pack_pct", r.packPct, 1, r.packOk);
  j.number("board_v", r.boardV, 3, r.boardOk);

  j.number("soil_moisture_pct", r.soil.moisturePct, 1, r.soil.ok);
  j.number("soil_c", r.soil.temperatureC, 1, r.soil.ok);
  j.number("soil_ph", r.soil.ph, 1, r.soil.ok);
  j.whole("soil_ec", r.soil.ec, r.soil.ok);
  j.whole("soil_n", r.soil.n, r.soil.ok);
  j.whole("soil_p", r.soil.p, r.soil.ok);
  j.whole("soil_k", r.soil.k, r.soil.ok);
  j.whole("soil_salinity", r.soil.salinity, r.soil.ok);
  j.whole("soil_tds", r.soil.tds, r.soil.ok);
  j.whole("soil_age_s", r.soilAgeS, r.soil.ok);

  j.number("lat", s.lat, 6, s.gpsValid);
  j.number("lon", s.lon, 6, s.gpsValid);
  j.number("alt_m", s.altM, 1, s.gpsValid && s.locSource == 1);
  if (s.gpsValid) j.text("loc_source", s.locSource == 2 ? "cell" : "gps");
  else j.whole("loc_source", 0, false);
  j.number("loc_acc_m", s.locAccM, 0, s.gpsValid && s.locSource == 2);

  j.flag("sd_ok", r.sdOk);
  j.flag("rtc_ok", r.rtcOk);
  j.whole("soil_errors", s.soilErrors);
  j.whole("net_errors", s.netErrors);
  j.whole("sd_errors", s.sdErrors);
  j.whole("last_rssi_dbm", s.lastRssiDbm, s.lastRssiDbm != 0);
  if (r.link) j.text("link", r.link == 1 ? "wifi" : "4g");
  else j.whole("link", 0, false);
  if (r.crashStage) j.text("crash_stage", stageName(r.crashStage));
  else j.whole("crash_stage", 0, false);
  j.whole("last_online_ms", s.lastOnlineMs);
  j.whole("last_sent", s.lastSent);
  return j.out + "}";
}

String csvHeader() {
  return "seq,time_utc,air_c,air_rh,pressure_hpa,box_c,box_rh,lux,solar_v,solar_ma,load_v,load_ma,"
         "pack_v,pack_pct,board_v,soil_moisture_pct,soil_c,soil_ec,soil_ph,soil_n,soil_p,soil_k,"
         "soil_salinity,soil_tds,lat,lon,reset_reason,power_mode";
}

String toCsv(const Reading &r, const State &s) {
  String line = String(r.seq) + "," + (r.timeValid ? isoTime(r.time) : String(""));
  line += cell(r.airC, 2, r.bmeOk) + cell(r.airRh, 1, r.bmeOk) + cell(r.pressureHpa, 1, r.bmeOk);
  line += cell(r.boxC, 2, r.ahtOk) + cell(r.boxRh, 1, r.ahtOk) + cell(r.lux, 0, r.luxOk);
  line += cell(r.solarV, 2, r.solarOk) + cell(r.solarMa, 1, r.solarOk);
  line += cell(r.loadV, 2, r.loadOk) + cell(r.loadMa, 1, r.loadOk);
  line += cell(r.packV, 3, r.packOk) + cell(r.packPct, 1, r.packOk) + cell(r.boardV, 3, r.boardOk);
  const Soil &so = r.soil;
  line += cell(so.moisturePct, 1, so.ok) + cell(so.temperatureC, 1, so.ok) + cell(so.ec, 0, so.ok);
  line += cell(so.ph, 1, so.ok) + cell(so.n, 0, so.ok) + cell(so.p, 0, so.ok) + cell(so.k, 0, so.ok);
  line += cell(so.salinity, 0, so.ok) + cell(so.tds, 0, so.ok);
  line += cell(s.lat, 6, s.gpsValid) + cell(s.lon, 6, s.gpsValid);
  line += "," + String(r.resetReason) + "," + String(r.powerMode);
  return line;
}
