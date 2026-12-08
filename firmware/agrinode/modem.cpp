#include "modem.h"
#include "node_config.h"
#include "net.h"
#include <PPP.h>

namespace {
HardwareSerial port(1);
bool serialOpen = false;
bool pppRunning = false;

void openSerial() {
  if (serialOpen) return;
  port.setRxBufferSize(1024);
  port.begin(115200, SERIAL_8N1, pins::MODEM_RX, pins::MODEM_TX);
  serialOpen = true;
}

void closeSerial() {
  if (!serialOpen) return;
  port.end();
  serialOpen = false;
}

// Sends one command and returns the reply, ending at OK, ERROR or `until`.
String at(const String &command, uint32_t timeoutMs = 3000, const char *until = "OK") {
  while (port.available()) port.read();
  port.print(command);
  port.print('\r');
  String reply;
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    while (port.available()) reply += (char)port.read();
    int done = reply.indexOf(until);
    if (done >= 0 && reply.indexOf('\n', done) >= 0) break;
    int error = reply.indexOf("ERROR");
    if (error >= 0 && reply.indexOf('\n', error) >= 0) break;
    delay(10);
  }
  return reply;
}

bool ok(const String &reply) {
  return reply.indexOf("OK") >= 0;
}

// ddmm.mmmm and a hemisphere letter to signed degrees
double toDegrees(const String &value, const String &hemisphere) {
  double raw = value.toDouble();
  int degrees = (int)(raw / 100);
  double result = degrees + (raw - degrees * 100) / 60.0;
  return (hemisphere == "S" || hemisphere == "W") ? -result : result;
}

// Power, first contact, SIM and signal: shared by powerOn() and gnssStart().
bool wake(modem::Status &status) {
  status = modem::Status();
  pinMode(pins::MODEM_PWR, OUTPUT);
  digitalWrite(pins::MODEM_PWR, HIGH);
  openSerial();

  uint32_t start = millis();
  while (!status.answers && millis() - start < 30000) {
    status.answers = ok(at("AT", 800));
    if (!status.answers) delay(300);
  }
  if (!status.answers) return false;
  at("ATE0");
  at("AT&D0");  // ignore DTR: that pin also switches the soil sensor

  for (int i = 0; i < 10 && !status.simReady; i++) {
    status.simReady = at("AT+CPIN?", 5000).indexOf("READY") >= 0;
    if (!status.simReady) delay(2000);
  }
  return true;
}

int readRssiDbm() {
  String csq = at("AT+CSQ");
  int index = csq.indexOf("+CSQ:");
  int level = index >= 0 ? csq.substring(index + 5).toInt() : 99;
  return level != 99 ? -113 + 2 * level : 0;
}

// Comma separated field n of an NMEA sentence (field 0 is the sentence name).
String nmeaField(const String &line, int n) {
  int from = 0;
  for (int i = 0; i < n; i++) {
    from = line.indexOf(',', from) + 1;
    if (from == 0) return "";
  }
  int to = line.indexOf(',', from);
  if (to < 0) to = line.indexOf('*', from);
  return line.substring(from, to < 0 ? line.length() : to);
}
}  // namespace

namespace modem {

bool powerOn(Status &status, uint32_t networkTimeoutMs) {
  if (!wake(status) || !status.simReady) return false;

  uint32_t start = millis();
  while (!status.registered && millis() - start < networkTimeoutMs) {
    String reply = at("AT+CEREG?");
    int comma = reply.indexOf(',', reply.indexOf("+CEREG:"));
    int state = comma > 0 ? reply.substring(comma + 1).toInt() : 0;
    status.registered = state == 1 || state == 5;
    if (!status.registered) delay(2000);
  }

  status.rssiDbm = readRssiDbm();
  return status.registered;
}

bool gnssStart(Status &status) {
  if (!wake(status)) return false;
  status.rssiDbm = readRssiDbm();
  at("AT+CGNSSPWR=1", 15000, "READY");
  at("AT+CGNSSTST=1");
  at("AT+CGNSSPORTSWITCH=0,1");  // NMEA sentences on this serial port
  return true;
}

void gnssPoll(Gnss &gnss) {
  static String line;
  static int perSystem[5] = {};
  while (serialOpen && port.available()) {
    char c = port.read();
    if (c != '\n') {
      if (line.length() < 120) line += c;
      continue;
    }
    line.trim();
    if (line.startsWith("$") && line.length() > 6) {
      gnss.sentences++;
      String talker = line.substring(1, 3), type = line.substring(3, 6);
      if (type == "GSV") {
        int slot = talker == "GP" ? 0 : talker == "GL" ? 1 : talker == "GA" ? 2 : (talker == "GB" || talker == "BD") ? 3 : 4;
        perSystem[slot] = nmeaField(line, 3).toInt();
        gnss.inView = perSystem[0] + perSystem[1] + perSystem[2] + perSystem[3] + perSystem[4];
      } else if (type == "GGA") {
        gnss.fix = nmeaField(line, 6).toInt() > 0;
        gnss.used = nmeaField(line, 7).toInt();
        if (gnss.fix) {
          gnss.lat = toDegrees(nmeaField(line, 2), nmeaField(line, 3));
          gnss.lon = toDegrees(nmeaField(line, 4), nmeaField(line, 5));
          gnss.altM = nmeaField(line, 9).toFloat();
        }
      }
    }
    line = "";
  }
}

bool gnssFix(double &lat, double &lon, float &altM, uint32_t timeoutMs) {
  if (!serialOpen) return false;
  at("AT+CGNSSPWR=1", 15000, "READY");
  bool fixed = false;
  uint32_t start = millis();
  while (!fixed && millis() - start < timeoutMs) {
    delay(3000);
    String reply = at("AT+CGPSINFO");
    int from = reply.indexOf("+CGPSINFO:");
    if (from < 0) continue;
    // lat,N/S,lon,E/W,date,time,alt,speed,course
    String line = reply.substring(from + 10, reply.indexOf('\r', from));
    line.trim();
    String field[7];
    int begin = 0;
    for (int i = 0; i < 7; i++) {
      int comma = line.indexOf(',', begin);
      field[i] = line.substring(begin, comma < 0 ? line.length() : comma);
      if (comma < 0) break;
      begin = comma + 1;
    }
    if (field[0].length() && field[2].length()) {
      lat = toDegrees(field[0], field[1]);
      lon = toDegrees(field[2], field[3]);
      altM = field[6].toFloat();
      fixed = true;
    }
  }
  at("AT+CGNSSPWR=0");
  return fixed;
}

bool cellLocation(double &lat, double &lon, float &accuracyM, String *raw) {
  if (!serialOpen) return false;
  at(String("AT+CGDCONT=1,\"IP\",\"") + MODEM_APN + "\"");
  at("AT+CGACT=1,1", 15000);  // usually already active on LTE
  String reply = at("AT+CLBS=1", 30000, "+CLBS:");
  if (raw) *raw = reply;
  // +CLBS: <error code, 0 = ok>,<latitude>,<longitude>,<accuracy in metres>
  int at0 = reply.indexOf("+CLBS:");
  if (at0 < 0 || reply.substring(at0 + 6).toInt() != 0) return false;
  int c1 = reply.indexOf(',', at0), c2 = reply.indexOf(',', c1 + 1), c3 = reply.indexOf(',', c2 + 1);
  if (c1 < 0 || c2 < 0 || c3 < 0) return false;
  double a = reply.substring(c1 + 1, c2).toDouble(), b = reply.substring(c2 + 1, c3).toDouble();
  // some SIMCom firmware sends longitude first; in India latitude < 40 and longitude > 60
  if (a > 60 && b < 40) {
    double swapped = a;
    a = b;
    b = swapped;
  }
  if (a == 0 || b == 0 || fabs(a) > 90 || fabs(b) > 180) return false;
  lat = a;
  lon = b;
  accuracyM = reply.substring(c3 + 1).toFloat();
  return true;
}

void cellDiagnostics(Print &out) {
  if (!serialOpen) return;
  auto ask = [&out](const char *command, uint32_t timeoutMs, const char *until) {
    String reply = at(command, timeoutMs, until);
    reply.trim();
    out.printf("> %s\n%s\n", command, reply.length() ? reply.c_str() : "(no reply)");
  };
  ask("AT+CGACT?", 5000, "OK");    // is context 1 active?
  ask("AT+CGDCONT?", 5000, "OK");  // APN and IP type
  ask("AT+CGPADDR", 5000, "OK");   // addresses given by the network
  ask("AT+CPSI?", 5000, "OK");     // serving cell
  ask("AT+CLBS=4", 30000, "+CLBS:");
  ask("AT+CLBS=1,1", 30000, "+CLBS:");
  ask("AT+NETOPEN", 20000, "+NETOPEN:");  // again with the modem's own IP stack open
  ask("AT+CLBS=1", 30000, "+CLBS:");
  ask("AT+NETCLOSE", 10000, "+NETCLOSE:");
}

bool connect() {
  closeSerial();  // PPP takes over UART 1
  PPP.setApn(MODEM_APN);
  PPP.setPins(pins::MODEM_TX, pins::MODEM_RX);
  if (!PPP.begin(PPP_MODEM_SIM7600)) return false;
  pppRunning = true;

  uint32_t start = millis();
  while (!PPP.attached() && millis() - start < 60000) delay(500);
  if (!PPP.attached() || !PPP.mode(ESP_MODEM_MODE_CMUX)) return false;
  while (!PPP.connected() && millis() - start < 90000) delay(250);
  return PPP.connected();
}

void powerOff() {
  net::closeConnections();
  // ask the modem to shut down cleanly, then remove its power
  if (pppRunning) {
    String reply;
    PPP.cmd("AT+CPOF", reply, 3000);
    delay(2000);
    PPP.end();
    pppRunning = false;
  } else if (serialOpen) {
    at("AT+CPOF");
    delay(2000);
  }
  closeSerial();
  pinMode(pins::MODEM_TX, INPUT);
  pinMode(pins::MODEM_PWR, OUTPUT);
  digitalWrite(pins::MODEM_PWR, LOW);
}

}  // namespace modem
