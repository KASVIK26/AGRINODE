/*
  AGRINODE test 1: SIM7670G data over Jio with WiFi off (AT commands)

  Board : Waveshare ESP32-S3-SIM7670G-4G V2
  Needs : Jio SIM inserted, LTE antenna on MAIN, board's 18650 fitted
          (the modem draws short peaks that USB alone may not supply)
  DIP   : 4G OFF (the sketch powers the modem with GPIO 21; with the switch ON
          the modem stays powered whatever GPIO 21 does), CAM OFF, HUB OFF,
          USB OFF
  Monitor: 115200 baud

  Each step prints PASS or FAIL. After the summary, whatever you type in the
  serial monitor is sent to the modem, so you can try commands by hand.

  Sends one small dummy record to the public echo service in URL_POST.
  Untested on hardware.
*/
#include <Arduino.h>

constexpr int PIN_MODEM_RX = 17;    // ESP32 receives here
constexpr int PIN_MODEM_TX = 18;    // ESP32 sends here
constexpr int PIN_MODEM_PWR = 21;   // board's switch for the modem supply (schematic: BAT_SET)
constexpr int PIN_SENSOR_PWR = 45;  // soil sensor switch: held off

const char *APN = "jionet";
const char *URL_GET = "http://example.com/";
const char *URL_POST = "https://postman-echo.com/post";
const char *POST_BODY = "{\"node\":\"agrinode-test\",\"seq\":1}";

HardwareSerial modem(1);

struct Result {
  const char *name;
  bool pass;
  String detail;
};
Result results[12];
int resultCount = 0;

void report(const char *name, bool pass, const String &detail = "") {
  results[resultCount++] = { name, pass, detail };
  Serial.printf("\n[%s] %s  %s\n\n", pass ? "PASS" : "FAIL", name, detail.c_str());
}

// Read until `token` arrives, ERROR arrives, or the time runs out.
String readUntil(const char *token, uint32_t timeoutMs) {
  String in;
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    while (modem.available()) {
      char c = modem.read();
      in += c;
      Serial.write(c);
    }
    int at = in.indexOf(token);
    if (at >= 0 && in.indexOf('\n', at) >= 0) break;  // whole line received
    int error = in.indexOf("ERROR");  // also "+CME ERROR: reason"
    if (error >= 0 && in.indexOf('\n', error) >= 0) break;
    delay(2);
  }
  return in;
}

String at(const String &cmd, uint32_t timeoutMs = 3000, const char *token = "OK") {
  while (modem.available()) Serial.write(modem.read());
  Serial.printf("> %s\n", cmd.c_str());
  modem.print(cmd);
  modem.print("\r");
  return readUntil(token, timeoutMs);
}

bool ok(const String &response) {
  return response.indexOf("OK") >= 0;
}

// First line of the response that starts with `prefix`.
String lineWith(const String &response, const char *prefix) {
  int from = response.indexOf(prefix);
  if (from < 0) return "";
  int to = response.indexOf('\r', from);
  return response.substring(from, to < 0 ? response.length() : to);
}

// Seconds until the modem answers "AT", or -1.
float waitForModem(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    if (ok(at("AT", 800))) return (millis() - start) / 1000.0f;
    delay(200);
  }
  return -1;
}

void startModemUart() {
  modem.setRxBufferSize(2048);
  modem.begin(115200, SERIAL_8N1, PIN_MODEM_RX, PIN_MODEM_TX);
}

bool registered(const String &response) {
  String line = lineWith(response, "+CEREG:");
  int comma = line.indexOf(',');
  if (comma < 0) return false;
  int state = line.substring(comma + 1).toInt();
  return state == 1 || state == 5;  // home network or roaming
}

// Returns the HTTP status code, or -1 if none arrived.
int httpStatus(const String &response) {
  String line = lineWith(response, "+HTTPACTION:");
  int first = line.indexOf(',');
  return first < 0 ? -1 : line.substring(first + 1).toInt();
}

String failure;  // first HTTP command that failed, with the modem's reply

bool step(const String &cmd, uint32_t timeoutMs = 3000, const char *token = "OK") {
  String r = at(cmd, timeoutMs, token);
  if (r.indexOf(token) >= 0) return true;
  r.replace("\r", " ");
  r.replace("\n", " ");
  r.trim();
  failure = cmd + " -> " + (r.length() ? r : String("no reply"));
  return false;
}

bool startHttp() {
  if (step("AT+HTTPINIT", 10000)) return true;
  at("AT+HTTPTERM", 3000);  // clear a half-open session and try once more
  delay(3000);
  return step("AT+HTTPINIT", 10000);
}

String httpDetail(int status, uint32_t start) {
  if (status == -1 && failure.length()) return failure;
  return "status " + String(status) + ", " + String((millis() - start) / 1000.0f, 1) + " s";
}

// Starts the request and waits for its result line, which can arrive together with OK.
int httpAction(int method) {
  String r = at("AT+HTTPACTION=" + String(method), 5000);
  if (r.indexOf("+HTTPACTION:") < 0) r += readUntil("+HTTPACTION:", 60000);
  return httpStatus(r);
}

void httpGet() {
  failure = "";
  at("AT+HTTPTERM", 2000);  // an ERROR here is normal: nothing to close yet
  int status = -1;
  uint32_t start = millis();
  if (startHttp() && step(String("AT+HTTPPARA=\"URL\",\"") + URL_GET + "\"")) status = httpAction(0);
  report("HTTP download", status == 200, httpDetail(status, start));
  if (status == 200) at("AT+HTTPREAD=0,120", 5000, "+HTTPREAD: 0");
  at("AT+HTTPTERM", 3000);
}

void httpsPost() {
  at("AT+CSSLCFG=\"sslversion\",0,4");
  at("AT+CSSLCFG=\"authmode\",0,0");  // certificate NOT checked: test only
  at("AT+CSSLCFG=\"enableSNI\",0,1");
  failure = "";
  int status = -1;
  uint32_t start = millis();
  bool ready = startHttp()
               && step(String("AT+HTTPPARA=\"URL\",\"") + URL_POST + "\"")
               && step("AT+HTTPPARA=\"CONTENT\",\"application/json\"");
  if (ready) {
    at("AT+HTTPPARA=\"SSLCFG\",0");
    if (step("AT+HTTPDATA=" + String(strlen(POST_BODY)) + ",10000", 5000, "DOWNLOAD")) {
      modem.print(POST_BODY);
      readUntil("OK", 12000);
      status = httpAction(1);
    }
  }
  report("HTTPS upload", status == 200, httpDetail(status, start));
  at("AT+HTTPTERM", 3000);
}

// Does GPIO 21 really cut and restore the modem's power?
void powerSwitchTest() {
  Serial.println("\n--- GPIO 21 modem power switch ---");
  modem.end();
  pinMode(PIN_MODEM_TX, INPUT);  // do not feed an unpowered modem
  digitalWrite(PIN_MODEM_PWR, LOW);
  Serial.println("GPIO 21 LOW. Waiting 8 s...");
  delay(8000);
  startModemUart();
  bool silent = waitForModem(4000) < 0;
  report("Modem off with GPIO 21 LOW", silent,
         silent ? "no reply" : "still replying: is the 4G switch OFF?");

  modem.end();
  pinMode(PIN_MODEM_TX, INPUT);
  // Powering the modem can drop the USB link for a few seconds. Send what is
  // printed so far first.
  Serial.println("Powering the modem on. The USB port may drop briefly.");
  Serial.flush();
  delay(500);
  digitalWrite(PIN_MODEM_PWR, HIGH);
  delay(100);
  startModemUart();
  float seconds = waitForModem(40000);
  report("Modem back with GPIO 21 HIGH", seconds >= 0,
         seconds >= 0 ? "answered after " + String(seconds, 1) + " s" : "no reply: press RESET");
}

void runTests() {
  float boot = waitForModem(30000);
  report("Modem answers", boot >= 0, boot >= 0 ? String(boot, 1) + " s" : "check the cell is charged");
  if (boot < 0) return;

  at("ATE0");
  at("AT+CMEE=2");
  at("AT+CGMM");
  at("AT+CGMR");

  String sim;
  for (int i = 0; i < 10; i++) {  // a freshly powered modem needs a few seconds
    sim = at("AT+CPIN?", 5000);
    if (sim.indexOf("READY") >= 0) break;
    delay(2000);
  }
  report("SIM ready", sim.indexOf("READY") >= 0, lineWith(sim, "+CPIN:"));
  if (sim.indexOf("READY") < 0) return;

  Serial.println("Waiting for the network (up to 2 minutes)...");
  uint32_t start = millis();
  bool onNetwork = false;
  while (!onNetwork && millis() - start < 120000) {
    at("AT+CSQ");
    onNetwork = registered(at("AT+CEREG?"));
    if (!onNetwork) delay(3000);
  }
  report("Registered on LTE", onNetwork, String((millis() - start) / 1000.0f, 1) + " s");

  String csq = at("AT+CSQ");
  int rssi = lineWith(csq, "+CSQ:").substring(5).toInt();
  report("Signal", rssi > 9 && rssi != 99,
         rssi == 99 ? String("unknown") : String(-113 + 2 * rssi) + " dBm (CSQ " + String(rssi) + ")");
  at("AT+COPS?");
  at("AT+CPSI?");
  if (!onNetwork) return;

  at(String("AT+CGDCONT=1,\"IPV4V6\",\"") + APN + "\"");
  at("AT+CGACT=1,1", 20000);  // may report an error if already active
  String address = at("AT+CGPADDR=1", 5000);
  String line = lineWith(address, "+CGPADDR:");
  report("Data connection", line.indexOf(',') >= 0, line);

  String clock = at("AT+CCLK?");
  report("Network time", clock.indexOf("+CCLK:") >= 0, lineWith(clock, "+CCLK:"));

  httpGet();
  httpsPost();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== AGRINODE 4G test ===");

  pinMode(PIN_SENSOR_PWR, OUTPUT);
  digitalWrite(PIN_SENSOR_PWR, LOW);
  pinMode(PIN_MODEM_PWR, OUTPUT);
  digitalWrite(PIN_MODEM_PWR, HIGH);
  startModemUart();

  runTests();
  powerSwitchTest();

  Serial.println("\n=============== SUMMARY ===============");
  for (int i = 0; i < resultCount; i++) {
    Serial.printf("%-4s  %-30s %s\n", results[i].pass ? "PASS" : "FAIL", results[i].name,
                  results[i].detail.c_str());
  }
  Serial.println("=======================================");
  Serial.println("Type AT commands (line ending: Newline). Reset the board to run again.");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') modem.print('\r');
    else if (c != '\r') modem.print(c);
  }
  while (modem.available()) Serial.write(modem.read());
}
