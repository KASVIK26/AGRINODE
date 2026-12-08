/*
  AGRINODE test 2: the planned data path (PPP + the ESP32's own HTTPS)

  Run this only after modem_4g_test passes. Same board setup (4G switch OFF).
  Monitor: 115200 baud

  Sends one small dummy record to the public echo service in URL_POST.
  Untested on hardware.
*/
#include <Arduino.h>
#include <PPP.h>
#include <NetworkClientSecure.h>
#include <HTTPClient.h>

constexpr int PIN_MODEM_RX = 17;
constexpr int PIN_MODEM_TX = 18;
constexpr int PIN_MODEM_PWR = 21;
constexpr int PIN_SENSOR_PWR = 45;

const char *APN = "jionet";
const char *URL_POST = "https://postman-echo.com/post";

uint32_t started;

void onEvent(arduino_event_id_t event) {
  if (event == ARDUINO_EVENT_PPP_CONNECTED) Serial.println("PPP link up");
  if (event == ARDUINO_EVENT_PPP_GOT_IP) Serial.println("PPP got an IP address");
  if (event == ARDUINO_EVENT_PPP_LOST_IP) Serial.println("PPP lost the IP address");
  if (event == ARDUINO_EVENT_PPP_DISCONNECTED) Serial.println("PPP disconnected");
}

bool waitUntil(bool (*done)(), uint32_t timeoutMs) {
  uint32_t start = millis();
  while (!done() && millis() - start < timeoutMs) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  return done();
}

void upload(int sequence) {
  NetworkClientSecure client;
  client.setInsecure();  // test only: the real firmware must check certificates
  HTTPClient http;
  http.setTimeout(20000);
  uint32_t start = millis();
  if (!http.begin(client, URL_POST)) {
    Serial.println("FAIL: could not start the request");
    return;
  }
  http.addHeader("Content-Type", "application/json");
  String body = "{\"node\":\"agrinode-test\",\"seq\":" + String(sequence) + "}";
  int status = http.POST(body);
  Serial.printf("%s: upload %d, status %d, %.1f s, free heap %u\n", status == 200 ? "PASS" : "FAIL",
                sequence, status, (millis() - start) / 1000.0f, ESP.getFreeHeap());
  http.end();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== AGRINODE PPP test ===");

  pinMode(PIN_SENSOR_PWR, OUTPUT);
  digitalWrite(PIN_SENSOR_PWR, LOW);
  pinMode(PIN_MODEM_PWR, OUTPUT);
  digitalWrite(PIN_MODEM_PWR, HIGH);
  Serial.println("Giving the modem 15 s to start...");
  delay(15000);
  started = millis();

  Network.onEvent(onEvent);
  PPP.setApn(APN);
  PPP.setPins(PIN_MODEM_TX, PIN_MODEM_RX);
  if (!PPP.begin(PPP_MODEM_SIM7600)) {  // SIM7670G accepts the SIM7600 profile (to be confirmed here)
    Serial.println("FAIL: modem did not start. Reset and try again.");
    return;
  }
  Serial.print("Waiting for the network");
  if (!waitUntil([]() { return PPP.attached(); }, 120000)) {
    Serial.println("FAIL: not attached");
    return;
  }
  Serial.printf("Operator %s, CSQ %d\n", PPP.operatorName().c_str(), PPP.RSSI());

  PPP.mode(ESP_MODEM_MODE_CMUX);  // data and commands together
  Serial.print("Waiting for an IP address");
  if (!waitUntil([]() { return PPP.connected(); }, 60000)) {
    Serial.println("FAIL: no IP address");
    return;
  }
  Serial.printf("PASS: online %.1f s after PPP start, IP %s\n", (millis() - started) / 1000.0f,
                PPP.localIP().toString().c_str());

  for (int i = 1; i <= 5; i++) {
    upload(i);
    delay(5000);
  }
  Serial.println("Done. Reset the board to run again.");
}

void loop() {
  delay(1000);
}
