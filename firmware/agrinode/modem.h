// SIM7670G: power, status, GNSS, then PPP so the ESP32 does its own HTTPS (net.h).
// Order: powerOn() -> [gnssFix()] -> connect() -> net::post... -> powerOff().
#pragma once
#include <Arduino.h>
#include <FS.h>

namespace modem {
struct Status {
  bool answers = false;
  bool simReady = false;
  bool registered = false;
  int rssiDbm = 0;  // 0 = unknown
};

bool powerOn(Status &status, uint32_t networkTimeoutMs);

// Live satellite view for the dashboard, from the receiver's NMEA sentences.
struct Gnss {
  bool fix = false;
  int inView = 0;
  int used = 0;
  double lat = 0, lon = 0;
  float altM = 0;
  uint32_t sentences = 0;
};
bool gnssStart(Status &status);  // powers the modem; does not wait for the network
void gnssPoll(Gnss &gnss);       // call often; never blocks
// stop with powerOff()
bool gnssFix(double &lat, double &lon, float &altM, uint32_t timeoutMs);
bool connect();                   // PPP up and an IP address
// Rough position from the mobile network (AT+CLBS, answered by SIMCom's location
// server). Call after powerOn() and before connect(). `raw` gets the modem's reply.
bool cellLocation(double &lat, double &lon, float &accuracyM, String *raw = nullptr);
// Bench only: prints the data context, the serving cell and a few other ways of
// asking for the position, to find out why cellLocation() gets nothing.
void cellDiagnostics(Print &out);
void powerOff();
}  // namespace modem
