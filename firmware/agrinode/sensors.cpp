#include "sensors.h"
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BME280.h>
#include <Adafruit_INA219.h>
#include <Adafruit_VEML7700.h>
#include <sys/time.h>
#include <time.h>
#include "driver/gpio.h"

namespace {
Adafruit_BME280 bme;
Adafruit_AHTX0 aht;
Adafruit_VEML7700 veml;
Adafruit_INA219 inaSolar(addr::INA_SOLAR);
Adafruit_INA219 inaLoad(addr::INA_LOAD);
bool busStarted = false;
HardwareSerial soilPort(2);
bool soilPortOpen = false;

// A sensor cut off in the middle of a byte (a glitch on a long cable) can hold SDA low
// and block every device. The sensors stay powered through sleep and restarts, so
// clock it until it lets go, then send a STOP.
void freeBus() {
  pinMode(pins::I2C_SDA, INPUT_PULLUP);
  pinMode(pins::I2C_SCL, INPUT_PULLUP);
  delayMicroseconds(10);
  if (digitalRead(pins::I2C_SDA)) return;  // the bus is free

  Serial.println("I2C bus stuck: clocking it free.");
  digitalWrite(pins::I2C_SCL, HIGH);
  pinMode(pins::I2C_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9 && !digitalRead(pins::I2C_SDA); i++) {
    digitalWrite(pins::I2C_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(pins::I2C_SCL, HIGH);
    delayMicroseconds(5);
  }
  digitalWrite(pins::I2C_SCL, LOW);  // STOP: SDA rises while SCL is high
  digitalWrite(pins::I2C_SDA, LOW);
  pinMode(pins::I2C_SDA, OUTPUT_OPEN_DRAIN);
  delayMicroseconds(5);
  digitalWrite(pins::I2C_SCL, HIGH);
  delayMicroseconds(5);
  digitalWrite(pins::I2C_SDA, HIGH);
  delayMicroseconds(5);
  pinMode(pins::I2C_SDA, INPUT_PULLUP);
  pinMode(pins::I2C_SCL, INPUT_PULLUP);
}

bool answers(TwoWire &bus, uint8_t address) {
  bus.beginTransmission(address);
  return bus.endTransmission() == 0;
}

// The ESP32-S3 has two I2C controllers. Wire stays on the main bus; Wire1 serves the
// second bus and the on-board gauge in turn, so it is closed after every use.
void openWire1(int sda, int scl) {
  Wire1.begin(sda, scl, 100000);
  Wire1.setTimeOut(50);
}

// Calls use() with whichever bus the device answers on. False if it is on neither.
template <typename Use>
bool onItsBus(uint8_t address, Use use) {
  sensors::begin();
  if (answers(Wire, address)) return use(Wire);
  openWire1(pins::I2C2_SDA, pins::I2C2_SCL);
  bool ok = answers(Wire1, address) && use(Wire1);
  Wire1.end();
  return ok;
}

// SD3031 clock, driven directly: the DFRobot library ignores I2C errors, so nobody can
// tell which step of setting the time went wrong. Registers and unlock order as in that
// library and the Linux driver for the same chip family (rtc-sd3078).
constexpr uint8_t CLOCK_TIME = 0x00;  // BCD: sec min hour weekday day month year
constexpr uint8_t CLOCK_CTR1 = 0x0F;  // bits 7 and 2 allow writing...
constexpr uint8_t CLOCK_CTR2 = 0x10;  // ...after bit 7 here

uint8_t toBcd(int value) { return (value / 10) << 4 | value % 10; }
int fromBcd(uint8_t value) { return (value >> 4) * 10 + (value & 0x0F); }

// One register per transfer. This module sends the first byte of a read and then lets
// go of SDA (seen 8 Dec: seconds right and counting, FF after them).
bool clockReadByte(TwoWire &bus, uint8_t reg, uint8_t &value) {
  bus.beginTransmission(addr::RTC);
  bus.write(reg);
  if (bus.endTransmission(false) != 0) return false;
  if (bus.requestFrom(addr::RTC, (uint8_t)1) != 1) return false;
  value = bus.read();
  return true;
}

// The seven time registers, read twice. Both passes must agree, which also catches a
// minute rolling over between two registers.
bool clockReadTime(TwoWire &bus, uint8_t *stamp) {
  for (int attempt = 0; attempt < 3; attempt++) {
    uint8_t pass[2][7];
    bool ok = true;
    for (int p = 0; p < 2; p++) {
      for (int i = 0; i < 7; i++) ok = ok && clockReadByte(bus, CLOCK_TIME + i, pass[p][i]);
    }
    if (!ok || memcmp(pass[0] + 1, pass[1] + 1, 6) != 0) continue;
    if ((fromBcd(pass[1][0] & 0x7F) - fromBcd(pass[0][0] & 0x7F) + 60) % 60 > 2) continue;
    memcpy(stamp, pass[1], 7);
    return true;
  }
  return false;
}

bool clockWrite(TwoWire &bus, uint8_t reg, const uint8_t *data, uint8_t count) {
  bus.beginTransmission(addr::RTC);
  bus.write(reg);
  bus.write(data, count);
  bool ok = bus.endTransmission() == 0;
  delay(10);  // as the maker's library does between writes
  return ok;
}

bool clockWrite(TwoWire &bus, uint8_t reg, uint8_t value) {
  return clockWrite(bus, reg, &value, 1);
}

// Unlocks, writes the seven time bytes and locks again. Returns the step that failed.
// The control registers are not read first: apart from the unlock bits they stay 0.
const char *clockStore(TwoWire &bus, const uint8_t *stamp) {
  if (!clockWrite(bus, CLOCK_CTR2, 0x80)) return "the first unlock";
  if (!clockWrite(bus, CLOCK_CTR1, 0x84)) return "the second unlock";
  bool written = clockWrite(bus, CLOCK_TIME, stamp, 7);
  clockWrite(bus, CLOCK_CTR1, 0x00);
  clockWrite(bus, CLOCK_CTR2, 0x00);
  return written ? nullptr : "writing the time";
}

// DS3231 clock (the usual cheap module). Standard register map: 0x00..0x06 time in BCD,
// 0x0E control, 0x0F status. Its times are handed over in the SD3031's layout (hour bit 7
// set = 24-hour), so one parser serves both chips. Untested on hardware.
constexpr uint8_t DS_CONTROL = 0x0E;
constexpr uint8_t DS_STATUS = 0x0F;  // bit 7: the oscillator stopped since the time was set

enum ReadResult { READ_OK, READ_FAILED, READ_UNSET };

bool dsRead(TwoWire &bus, uint8_t reg, uint8_t *data, uint8_t count) {
  bus.beginTransmission(addr::DS3231);
  bus.write(reg);
  if (bus.endTransmission(false) != 0) return false;
  if (bus.requestFrom(addr::DS3231, count) != count) return false;
  for (uint8_t i = 0; i < count; i++) data[i] = bus.read();
  return true;
}

bool dsWrite(TwoWire &bus, uint8_t reg, const uint8_t *data, uint8_t count) {
  bus.beginTransmission(addr::DS3231);
  bus.write(reg);
  bus.write(data, count);
  return bus.endTransmission() == 0;
}

ReadResult ds3231Read(TwoWire &bus, uint8_t *stamp) {
  uint8_t status;
  if (!dsRead(bus, DS_STATUS, &status, 1)) return READ_FAILED;
  if (status & 0x80) return READ_UNSET;  // new module, or its battery ran flat
  for (int attempt = 0; attempt < 3; attempt++) {  // two reads must agree, as for the SD3031
    uint8_t first[7], second[7];
    if (!dsRead(bus, 0x00, first, 7) || !dsRead(bus, 0x00, second, 7)) continue;
    if (memcmp(first + 1, second + 1, 6) != 0) continue;
    if ((fromBcd(second[0] & 0x7F) - fromBcd(first[0] & 0x7F) + 60) % 60 > 2) continue;
    memcpy(stamp, second, 7);
    stamp[2] = (second[2] & 0x3F) | ((second[2] & 0x40) ? 0 : 0x80);  // bit 6 set = 12-hour
    return READ_OK;
  }
  return READ_FAILED;
}

// Writes the time in 24-hour mode, makes sure the oscillator runs on battery, and clears
// the "oscillator stopped" flag. Returns the step that failed.
const char *ds3231Store(TwoWire &bus, const uint8_t *stamp) {
  uint8_t regs[7];
  memcpy(regs, stamp, 7);
  regs[2] &= 0x3F;  // 24-hour mode: bits 7 and 6 clear
  regs[3] += 1;     // this chip counts the weekday 1 to 7
  if (!dsWrite(bus, 0x00, regs, 7)) return "writing the time";
  const uint8_t control = 0x1C;  // power-up default: oscillator on, no alarms
  if (!dsWrite(bus, DS_CONTROL, &control, 1)) return "the control register";
  uint8_t status;
  if (!dsRead(bus, DS_STATUS, &status, 1)) return "reading the status";
  status &= 0x7F;
  if (!dsWrite(bus, DS_STATUS, &status, 1)) return "clearing the stopped flag";
  return nullptr;
}

// Which clock chip answers, on either bus: the DS3231 first, then the SD3031. 0 if none.
uint8_t clockAddress() {
  sensors::begin();
  for (uint8_t a : { addr::DS3231, addr::RTC }) {
    if (answers(Wire, a)) return a;
  }
  openWire1(pins::I2C2_SDA, pins::I2C2_SCL);
  uint8_t found = 0;
  for (uint8_t a : { addr::DS3231, addr::RTC }) {
    if (answers(Wire1, a)) {
      found = a;
      break;
    }
  }
  Wire1.end();
  return found;
}

// The library's begin() takes new memory on every call and never gives it back, so it
// runs once per boot. After that, enable() is enough to wake the sensor.
bool vemlReady() {
  static bool started = false;
  if (!sensors::present(addr::VEML7700)) return false;
  if (!started) started = veml.begin(&Wire);
  return started;
}

// MAX17048: cell voltage (0x02, 78.125 uV per bit) and charge (0x04, 1/256 %).
bool readGauge(TwoWire &bus, float &volts, float &percent) {
  uint16_t raw[2];
  const uint8_t reg[2] = { 0x02, 0x04 };
  for (int i = 0; i < 2; i++) {
    bus.beginTransmission(addr::GAUGE);
    bus.write(reg[i]);
    if (bus.endTransmission(false) != 0) return false;
    if (bus.requestFrom(addr::GAUGE, (uint8_t)2) != 2) return false;
    raw[i] = bus.read() << 8;
    raw[i] |= bus.read();
  }
  volts = raw[0] * 78.125e-6f;
  percent = raw[1] / 256.0f;
  return volts > 0.5f;
}

void readIna(Adafruit_INA219 &ina, uint8_t address, bool panel, float &volts, float &mA, bool &ok) {
  ok = sensors::present(address) && ina.begin(&Wire);
  if (!ok) return;
  if (panel) ina.setCalibration_32V_1A();
  else ina.setCalibration_32V_2A();
  ina.powerSave(false);
  delay(5);
  volts = ina.getBusVoltage_V();
  mA = ina.getCurrent_mA();
  ok = ina.success();
}

uint16_t modbusCrc(const uint8_t *data, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

// Function 03: read `count` holding registers from slave 1.
bool modbusRead(HardwareSerial &port, uint16_t first, uint16_t count, uint16_t *out) {
  uint8_t request[8] = { 0x01, 0x03, highByte(first), lowByte(first), highByte(count), lowByte(count) };
  uint16_t crc = modbusCrc(request, 6);
  request[6] = lowByte(crc);
  request[7] = highByte(crc);
  while (port.available()) port.read();
  port.write(request, sizeof(request));
  port.flush();

  uint8_t reply[5 + 2 * 16];
  size_t expected = 5 + 2 * count, got = 0;
  uint32_t start = millis();
  while (got < expected && millis() - start < 1200) {
    if (port.available()) {
      uint8_t byte = port.read();
      if (got == 0 && byte != 0x01) continue;  // skip noise before the reply
      reply[got++] = byte;
    } else {
      delay(2);
    }
  }
  if (got != expected || reply[1] != 0x03 || reply[2] != 2 * count) return false;
  crc = modbusCrc(reply, expected - 2);
  if (reply[expected - 2] != lowByte(crc) || reply[expected - 1] != highByte(crc)) return false;
  for (uint16_t i = 0; i < count; i++) out[i] = (reply[3 + 2 * i] << 8) | reply[4 + 2 * i];
  return true;
}
}  // namespace

namespace sensors {

void begin() {
  if (busStarted) {
    if (gpio_get_level((gpio_num_t)pins::I2C_SDA)) return;  // idle and healthy
    Wire.end();  // something is holding SDA low: restart the bus
  }
  freeBus();
  Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 100000);
  Wire.setTimeOut(50);
  busStarted = true;
}

bool present(uint8_t address) {
  return answers(Wire, address);
}

String devices() {
  begin();
  String list;
  char text[8];
  for (uint8_t a = 8; a < 120; a++) {
    if (!present(a)) continue;
    snprintf(text, sizeof(text), "0x%02X ", a);
    list += text;
  }
  if (!list.length()) list = "none (check SDA = IO1, SCL = IO2, 3V3, GND) ";

  list += "| second bus (IO19, IO20):";
  openWire1(pins::I2C2_SDA, pins::I2C2_SCL);
  bool any = false;
  for (uint8_t a : { addr::DS3231, addr::RTC, addr::GAUGE }) {
    if (!answers(Wire1, a)) continue;
    snprintf(text, sizeof(text), " 0x%02X", a);
    list += text;
    any = true;
  }
  Wire1.end();
  if (!any) list += " nothing";
  return list;
}

void scan(Print &out) {
  out.println("I2C devices: " + devices());
}

bool clockFitted() {
  return clockAddress() != 0;
}

const char *clockName() {
  switch (clockAddress()) {
    case addr::DS3231: return "DS3231";
    case addr::RTC: return "SD3031";
    default: return "none";
  }
}

bool readClock(time_t &utc) {
  uint8_t chip = clockAddress();
  if (!chip) return false;
  return onItsBus(chip, [&utc, chip](TwoWire &bus) {
    uint8_t reg[7];
    if (chip == addr::DS3231) {
      ReadResult got = ds3231Read(bus, reg);
      if (got == READ_UNSET) {
        Serial.println("DS3231 holds no valid time (new module, or its battery was flat).");
        return false;
      }
      if (got == READ_FAILED) {
        Serial.println("DS3231 answers, but its time could not be read.");
        return false;
      }
    } else if (!clockReadTime(bus, reg)) {
      Serial.println("Clock answers, but its time could not be read.");
      return false;
    }
    struct tm parts = {};
    parts.tm_sec = fromBcd(reg[0] & 0x7F);
    parts.tm_min = fromBcd(reg[1] & 0x7F);
    parts.tm_hour = (reg[2] & 0x80) ? fromBcd(reg[2] & 0x3F)  // 24-hour, else AM/PM
                                    : fromBcd(reg[2] & 0x1F) % 12 + ((reg[2] & 0x20) ? 12 : 0);
    parts.tm_mday = fromBcd(reg[4] & 0x3F);
    parts.tm_mon = fromBcd(reg[5] & 0x1F) - 1;
    int year = 2000 + fromBcd(reg[6]);
    parts.tm_year = year - 1900;
    if (year < 2026 || year > 2040 || parts.tm_mon < 0 || parts.tm_mon > 11 || parts.tm_mday < 1 ||
        parts.tm_hour > 23 || parts.tm_min > 59 || parts.tm_sec > 59) {
      Serial.printf("Clock holds no real time. Registers: %02X %02X %02X %02X %02X %02X %02X\n",
                    reg[0], reg[1], reg[2], reg[3], reg[4], reg[5], reg[6]);
      return false;
    }
    utc = mktime(&parts);  // the system time zone is left at UTC
    return true;
  });
}

bool setClock(time_t utc) {
  struct tm parts;
  gmtime_r(&utc, &parts);
  const uint8_t stamp[7] = { toBcd(parts.tm_sec), toBcd(parts.tm_min), uint8_t(toBcd(parts.tm_hour) | 0x80),
                             uint8_t(parts.tm_wday), toBcd(parts.tm_mday), toBcd(parts.tm_mon + 1),
                             toBcd(parts.tm_year - 100) };
  const char *where = nullptr;  // set once the clock has answered
  const char *failed = nullptr;
  uint8_t chip = clockAddress();
  if (chip) {
    onItsBus(chip, [&](TwoWire &bus) {
      where = &bus == &Wire ? "IO1/IO2" : "IO19/IO20";
      failed = chip == addr::DS3231 ? ds3231Store(bus, stamp) : clockStore(bus, stamp);
      return !failed;
    });
  }
  if (!where) {
    Serial.println("Clock: no answer on IO1/IO2 or IO19/IO20.");
    return false;
  }
  if (failed) {
    Serial.printf("Clock on %s: %s failed.\n", where, failed);
    return false;
  }
  time_t check;  // an accepted write proves nothing, so read the chip back
  if (readClock(check) && check >= utc - 2 && check <= utc + 2) return true;
  Serial.printf("Clock on %s did not keep the time written to it.\n", where);
  return false;
}

void readAll(Reading &r) {
  begin();

  time_t clock;
  r.rtcOk = readClock(clock);
  if (r.rtcOk) {
    struct timeval now = { clock, 0 };
    settimeofday(&now, nullptr);
  }

  uint8_t bmeAddress = present(addr::BME_A) ? addr::BME_A : addr::BME_B;
  r.bmeOk = present(bmeAddress) && bme.begin(bmeAddress, &Wire);
  if (r.bmeOk) {
    bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X2,
                    Adafruit_BME280::SAMPLING_X4, Adafruit_BME280::SAMPLING_X2,
                    Adafruit_BME280::FILTER_OFF);
    r.bmeOk = bme.takeForcedMeasurement();
    r.airC = bme.readTemperature();
    r.airRh = bme.readHumidity();
    r.pressureHpa = bme.readPressure() / 100.0f;
    r.bmeOk = r.bmeOk && !isnan(r.airC);
  }

  r.ahtOk = present(addr::AHT20) && aht.begin(&Wire);
  if (r.ahtOk) {
    sensors_event_t humidity, temperature;
    r.ahtOk = aht.getEvent(&humidity, &temperature);
    r.boxC = temperature.temperature;
    r.boxRh = humidity.relative_humidity;
  }

  r.luxOk = vemlReady();
  if (r.luxOk) {
    veml.enable(true);
    r.lux = veml.readLux(VEML_LUX_AUTO);
    r.luxOk = !isnan(r.lux);
  }

  readIna(inaSolar, addr::INA_SOLAR, true, r.solarV, r.solarMa, r.solarOk);
  readIna(inaLoad, addr::INA_LOAD, false, r.loadV, r.loadMa, r.loadOk);

  r.packOk = onItsBus(addr::GAUGE, [&r](TwoWire &bus) { return readGauge(bus, r.packV, r.packPct); });

  // On-board gauge. Its pull-ups hang on the camera supply: CAM switch must be ON.
  float percent;
  openWire1(pins::GAUGE_SDA, pins::GAUGE_SCL);
  r.boardOk = readGauge(Wire1, r.boardV, percent);
  Wire1.end();  // the camera driver needs these pins
}

void sleep() {
  if (!busStarted) return;
  if (vemlReady()) veml.enable(false);
  if (present(addr::INA_SOLAR) && inaSolar.begin(&Wire)) inaSolar.powerSave(true);
  if (present(addr::INA_LOAD) && inaLoad.begin(&Wire)) inaLoad.powerSave(true);
}

void soilPinsIdle() {
  if (soilPortOpen) {
    soilPort.end();
    soilPortOpen = false;
  }
  pinMode(pins::SENSOR_PWR, OUTPUT);
  digitalWrite(pins::SENSOR_PWR, LOW);
  pinMode(pins::RS485_TX, INPUT);
  pinMode(pins::RS485_RX, INPUT);
}

void soilOn() {
  digitalWrite(pins::SENSOR_PWR, HIGH);
  if (!soilPortOpen) {
    soilPort.begin(4800, SERIAL_8N1, pins::RS485_RX, pins::RS485_TX);
    soilPortOpen = true;
  }
}

bool soilPoll(Soil &soil) {
  soil = Soil();
  uint16_t reg[9];
  soil.ok = soilPortOpen && modbusRead(soilPort, 0x0000, 9, reg);
  if (soil.ok) {
    soil.moisturePct = reg[0] / 10.0f;
    soil.temperatureC = (int16_t)reg[1] / 10.0f;
    soil.ec = reg[2];
    soil.ph = reg[3] / 10.0f;
    soil.n = reg[4];
    soil.p = reg[5];
    soil.k = reg[6];
    soil.salinity = reg[7];
    soil.tds = reg[8];
  }
  return soil.ok;
}

bool readSoil(Soil &soil, uint16_t warmupMs) {
  soilOn();
  delay(warmupMs);
  for (int attempt = 0; attempt < 4; attempt++) {
    if (soilPoll(soil)) break;
    delay(500);
  }
  soilPinsIdle();
  return soil.ok;
}

}  // namespace sensors
