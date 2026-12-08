#include "net.h"
#include "node_config.h"
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include "esp_sntp.h"

namespace {
// one HTTPS connection for all records in a session
NetworkClientSecure apiClient;
HTTPClient api;

// kept through deep sleep (not through a power loss)
RTC_DATA_ATTR uint8_t linkNow = 0;
RTC_DATA_ATTR uint8_t apChannel = 0;
RTC_DATA_ATTR uint8_t apBssid[6] = {};

void addHeaders(HTTPClient &http) {
  http.addHeader("apikey", SERVER_KEY);        // which project
  http.addHeader("x-device-key", DEVICE_KEY);  // which node
}
}  // namespace

namespace net {

bool wifiConfigured() {
  return strlen(WIFI_SSID) > 0;
}

bool wifiConnect(uint32_t timeoutMs, int &rssiDbm) {
  if (!wifiConfigured()) return false;
  WiFi.persistent(false);  // do not wear the flash on every wake
  WiFi.setAutoReconnect(false);
  WiFi.setHostname("agrinode");  // the name the router lists
  WiFi.mode(WIFI_STA);
  for (int attempt = 0; attempt < 2; attempt++) {
    // first the access point that worked last time, then a full search
    bool fast = attempt == 0 && apChannel != 0;
    if (fast) WiFi.begin(WIFI_SSID, WIFI_PASSWORD, apChannel, apBssid);
    else WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    uint32_t limit = fast ? 8000 : timeoutMs;
    for (uint32_t start = millis(); WiFi.status() != WL_CONNECTED && millis() - start < limit;) delay(100);
    if (WiFi.status() == WL_CONNECTED) {
      apChannel = WiFi.channel();
      memcpy(apBssid, WiFi.BSSID(), sizeof(apBssid));
      rssiDbm = WiFi.RSSI();
      return true;
    }
    apChannel = 0;
    WiFi.disconnect();
    delay(200);
  }
  WiFi.mode(WIFI_OFF);
  return false;
}

bool wifiUp() {
  return WiFi.status() == WL_CONNECTED;
}

int wifiRssi() {
  return wifiUp() ? WiFi.RSSI() : 0;
}

void wifiDisconnect() {
  closeConnections();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

void setLink(Link link) {
  linkNow = link;
}

Link lastLink() {
  return linkNow <= CELL ? (Link)linkNow : NONE;
}

const char *linkName(Link link) {
  return link == WIFI ? "wifi" : link == CELL ? "4g" : "none";
}

bool syncTime(uint32_t timeoutMs) {
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) return true;
    delay(200);
  }
  return false;
}

int postJson(const String &url, const String &json, String &reply) {
  apiClient.useBuiltinCACertBundle();  // the server's certificate is checked
  api.setReuse(true);
  api.setTimeout(20000);
  int status = -100;
  // a second try on a fresh connection, in case the server closed the old one
  for (int attempt = 0; attempt < 2 && status < 0; attempt++) {
    if (!api.begin(apiClient, url)) return -100;
    addHeaders(api);
    api.addHeader("Content-Type", "application/json");
    status = api.POST(json);
    if (status > 0) reply = api.getString();
    api.end();
    if (status < 0) apiClient.stop();
  }
  return status;
}

int postFile(const String &url, File &file) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(30000);
  if (!http.begin(client, url)) return -100;
  addHeaders(http);
  http.addHeader("Content-Type", "image/jpeg");
  int status = http.sendRequest("POST", &file, file.size());
  // Already there (an earlier reply was lost): count it as sent.
  if (status == 400 || status == 409) {
    String reply = http.getString();
    if (reply.indexOf("Duplicate") >= 0 || reply.indexOf("already exists") >= 0) status = 200;
  }
  http.end();
  return status;
}

void closeConnections() {
  apiClient.stop();
}

}  // namespace net
