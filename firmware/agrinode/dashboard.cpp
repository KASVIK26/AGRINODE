#include "dashboard.h"
#include "dashboard_page.h"
#include "modem.h"
#include "photo.h"
#include "sensors.h"
#include "storage.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>

#ifndef WIFI_SSID  // an older secrets.h
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif

namespace {
constexpr uint32_t SENSOR_EVERY_MS = 4000;
constexpr uint32_t SOIL_WARMUP_MS = 5000;

Reading reading;
modem::Status modemStatus;
modem::Gnss gnss;
bool modemOn = false, closing = false, sdOk = false;
uint16_t queued = 0;
uint32_t lastSensors = 0, soilSince = 0, lastVisit = 0, gnssSince = 0;
String i2cFound;

// A password made once per board, so none is stored in the code.
String apPassword() {
  Preferences prefs;
  prefs.begin("dashboard", false);
  String password = prefs.getString("pass", "");
  if (password.length() < 8) {
    password = String(10000000UL + esp_random() % 90000000UL);
    prefs.putString("pass", password);
  }
  prefs.end();
  return password;
}

void startSoil() {
  sensors::soilOn();
  soilSince = millis();
}

void refresh() {
  Soil soil = reading.soil;
  reading = Reading();
  sensors::readAll(reading);
  reading.time = time(nullptr);
  reading.timeValid = reading.time > 1767225600;
  reading.soil = soil;
  // the soil sensor shares pins with the modem, so it rests while GNSS runs
  if (!modemOn && millis() - soilSince > SOIL_WARMUP_MS) sensors::soilPoll(reading.soil);

  i2cFound = sensors::devices();
  lastSensors = millis();
}

void sendData(WebServer &server, State &state, const Settings &settings) {
  lastVisit = millis();
  reading.seq = state.seq;
  reading.boot = state.boot;
  reading.sdOk = sdOk;
  String json = toJson(reading, state, settings);
  json.remove(json.length() - 1);  // reopen the object
  json += ",\"soil_ok\":" + String(reading.soil.ok ? "true" : "false");
  json += ",\"soil_paused\":" + String(modemOn ? "true" : "false");
  json += ",\"queued\":" + String(queued);
  json += ",\"sd_free_mb\":" + String((uint32_t)storage::freeMegabytes());
  json += ",\"uptime_s\":" + String(millis() / 1000);
  json += ",\"heap_kb\":" + String(ESP.getFreeHeap() / 1024);
  json += ",\"i2c\":\"" + i2cFound + "\"";
  json += ",\"modem\":{\"on\":" + String(modemOn ? "true" : "false");
  json += ",\"answers\":" + String(modemStatus.answers ? "true" : "false");
  json += ",\"sim\":" + String(modemStatus.simReady ? "true" : "false");
  json += ",\"dbm\":" + String(modemStatus.rssiDbm) + "}";
  json += ",\"gnss\":{\"fix\":" + String(gnss.fix ? "true" : "false");
  json += ",\"in_view\":" + String(gnss.inView) + ",\"used\":" + String(gnss.used);
  json += ",\"lat\":" + String(gnss.lat, 6) + ",\"lon\":" + String(gnss.lon, 6);
  json += ",\"alt\":" + String(gnss.altM, 1) + ",\"sentences\":" + String(gnss.sentences);
  json += ",\"seconds\":" + String(modemOn ? (millis() - gnssSince) / 1000 : 0) + "}}";
  server.send(200, "application/json", json);
}

void setGnss(bool on, State &state) {
  if (on == modemOn) return;
  if (on) {
    sensors::soilPinsIdle();
    gnss = modem::Gnss();
    modemOn = true;
    gnssSince = millis();
    modem::gnssStart(modemStatus);
  } else {
    if (gnss.fix) {  // keep the position for the field records
      state.lat = gnss.lat;
      state.lon = gnss.lon;
      state.altM = gnss.altM;
      state.gpsValid = true;
      state.locSource = 1;
      saveState(state);
    }
    modem::powerOff();
    modemOn = false;
    startSoil();
  }
}
}  // namespace

namespace dashboard {

void run(State &state, const Settings &settings, uint32_t idleExitMs) {
  setCpuFrequencyMhz(160);  // cooler, and enough for this
  WebServer server(80);
  closing = false;
  sdOk = storage::begin();
  queued = storage::queueCount();

  String address;
  if (strlen(WIFI_SSID)) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("Joining WiFi %s", WIFI_SSID);
    for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.print('.');
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      address = WiFi.localIP().toString();
      if (MDNS.begin("agrinode")) Serial.println("Also at http://agrinode.local");
    } else {
      Serial.println("Could not join. Making our own network instead.");
    }
  }
  String password = apPassword();
  if (!address.length()) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("AGRINODE", password.c_str());
    address = WiFi.softAPIP().toString();
    Serial.println("\n========= DASHBOARD =========");
    Serial.println("WiFi name : AGRINODE");
    Serial.printf("Password  : %s\n", password.c_str());
  }
  Serial.printf("Open      : http://%s\n", address.c_str());
  Serial.println("Type x here to close it.\n");

  server.on("/", [&]() {
    lastVisit = millis();
    server.send_P(200, "text/html", DASHBOARD_PAGE);
  });
  server.on("/data", [&]() { sendData(server, state, settings); });
  server.on("/gnss", HTTP_POST, [&]() {
    server.send(200, "text/plain", "ok");  // starting the modem takes a while
    setGnss(server.arg("on") == "1", state);
  });
  server.on("/photo", [&]() {
    lastVisit = millis();
    size_t size;
    uint8_t *jpeg = photo::grab(settings.photoQuality, size);
    if (!jpeg) {
      server.send(500, "text/plain", "Camera failed: CAM switch ON? Ribbon seated?");
      return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "image/jpeg", (const char *)jpeg, size);
    free(jpeg);
  });
  server.on("/close", HTTP_POST, [&]() {
    server.send(200, "text/plain", "closed");
    closing = true;
  });
  server.begin();

  startSoil();
  refresh();
  lastVisit = millis();
  while (!closing && millis() - lastVisit < idleExitMs) {
    server.handleClient();
    if (modemOn) modem::gnssPoll(gnss);
    if (millis() - lastSensors > SENSOR_EVERY_MS) refresh();
    if (Serial.available() && Serial.read() == 'x') closing = true;
    delay(2);
  }

  setGnss(false, state);
  sensors::soilPinsIdle();
  server.stop();
  MDNS.end();
  WiFi.disconnect(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  setCpuFrequencyMhz(240);
  Serial.println("Dashboard closed.");
}

}  // namespace dashboard
