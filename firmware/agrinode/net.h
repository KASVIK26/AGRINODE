// How the node reaches the server, whichever link is up:
//   WiFi  your own network, for long bench tests (set WIFI_SSID in secrets.h)
//   4G    the modem's PPP link, for the field (see modem.h)
// Everything that talks HTTPS goes through here, so it does not care which one it is.
#pragma once
#include <Arduino.h>
#include <FS.h>

namespace net {
enum Link : uint8_t { NONE = 0, WIFI = 1, CELL = 2 };

bool wifiConfigured();  // WIFI_SSID is filled in
// Joins as a station. Remembers the access point, so later wakes join in about a
// second. False if it did not join in time.
bool wifiConnect(uint32_t timeoutMs, int &rssiDbm);
bool wifiUp();
int wifiRssi();  // dBm, 0 if not joined
void wifiDisconnect();  // WiFi radio off again

// Which link carried the last session. Kept in RTC memory, so it survives sleep.
void setLink(Link link);
Link lastLink();
const char *linkName(Link link);  // "wifi", "4g" or "none"

bool syncTime(uint32_t timeoutMs);  // internet time into the system clock
// Return the HTTP status, or a negative HTTPClient error. The HTTPS connection stays
// open between posts until closeConnections().
int postJson(const String &url, const String &json, String &reply);
int postFile(const String &url, File &file);  // a JPEG; 200 if it is already there
void closeConnections();
}  // namespace net
