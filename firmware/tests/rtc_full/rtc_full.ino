// Full check of the SD3031 clock module (DFRobot DFR0998), with its own I2C driver.
//
// It drives the two pins itself (no I2C hardware, no library), so it can say at which
// byte a transfer stops, and it compares that with the ESP32's own I2C (Wire).
// It looks for the clock on IO19/IO20 (board USB switch ON) and on IO1/IO2, both ways
// round. Nothing else needs to be unplugged.
//
// Serial Monitor at 115200. After the full check it reads the clock every 2 s, so you
// can press on joints and watch. Send r to run the full check again.
// It writes to the clock: a spare alarm byte (put back afterwards), the time only if
// the clock holds none, and, only when nothing can be read, its control registers.
// Upload the node firmware again when you have finished.
// UNTESTED on the board until you run it.
#include <Wire.h>
#include <time.h>

constexpr uint8_t CLOCK = 0x32;
constexpr uint8_t GAUGE = 0x36;  // MAX17048: a second chip to compare with
constexpr long IST_OFFSET_S = 19800;

// declared up here: the Arduino builder puts function prototypes above the first function
struct Pair { int sda, scl; };
enum Method { REPEATED_START, STOP_THEN_START, NO_REGISTER };
const Pair PAIRS[] = { { 19, 20 }, { 20, 19 }, { 1, 2 }, { 2, 1 } };

// ---------------- software I2C ----------------
int sdaPin = 19, sclPin = 20;
uint32_t halfUs = 10;  // half a clock period: 10 us is about 40 kHz
bool sclStuck = false;

void release(int pin) { digitalWrite(pin, HIGH); }
void pull(int pin) { digitalWrite(pin, LOW); }

// Lets SCL rise and waits while a device holds it low (clock stretching).
void sclUp() {
  release(sclPin);
  uint32_t start = micros();
  while (!digitalRead(sclPin)) {
    if (micros() - start > 20000) {
      sclStuck = true;
      break;
    }
  }
  delayMicroseconds(halfUs);
}

void sclDown() {
  pull(sclPin);
  delayMicroseconds(halfUs);
}

void startBus() {
  release(sdaPin);
  sclUp();
  pull(sdaPin);
  delayMicroseconds(halfUs);
  sclDown();
}

void stopBus() {
  pull(sdaPin);
  delayMicroseconds(halfUs);
  sclUp();
  release(sdaPin);
  delayMicroseconds(halfUs);
}

bool sendByte(uint8_t value) {  // true if the device acknowledged it
  for (int bit = 7; bit >= 0; bit--) {
    if (value & (1 << bit)) release(sdaPin);
    else pull(sdaPin);
    delayMicroseconds(halfUs);
    sclUp();
    sclDown();
  }
  release(sdaPin);
  delayMicroseconds(halfUs);
  sclUp();
  bool ack = !digitalRead(sdaPin);
  sclDown();
  return ack;
}

uint8_t receiveByte(bool more) {
  uint8_t value = 0;
  release(sdaPin);
  for (int bit = 0; bit < 8; bit++) {
    delayMicroseconds(halfUs);
    sclUp();
    value = (value << 1) | digitalRead(sdaPin);
    sclDown();
  }
  if (more) pull(sdaPin);
  else release(sdaPin);
  delayMicroseconds(halfUs);
  sclUp();
  sclDown();
  release(sdaPin);
  return value;
}

void softBegin(const Pair &pair) {
  sdaPin = pair.sda;
  sclPin = pair.scl;
  digitalWrite(sdaPin, HIGH);
  digitalWrite(sclPin, HIGH);
  pinMode(sdaPin, OUTPUT_OPEN_DRAIN);
  pinMode(sclPin, OUTPUT_OPEN_DRAIN);
  // free a device that was left in the middle of a byte
  for (int i = 0; i < 9 && !digitalRead(sdaPin); i++) {
    sclDown();
    sclUp();
  }
  stopBus();
}

bool softAnswers(uint8_t address, bool reading) {
  startBus();
  bool ack = sendByte((address << 1) | reading);
  if (ack && reading) receiveByte(false);
  stopBus();
  return ack;
}

// Returns nullptr when the bytes arrived, else the step that was refused.
const char *softRead(uint8_t address, uint8_t reg, uint8_t *data, int count, Method method) {
  sclStuck = false;
  if (method != NO_REGISTER) {
    startBus();
    if (!sendByte(address << 1)) { stopBus(); return "address (write) not acknowledged"; }
    if (!sendByte(reg)) { stopBus(); return "register number not acknowledged"; }
    if (method == STOP_THEN_START) stopBus();
  }
  startBus();
  if (!sendByte((address << 1) | 1)) { stopBus(); return "address (read) not acknowledged"; }
  for (int i = 0; i < count; i++) data[i] = receiveByte(i < count - 1);
  stopBus();
  return sclStuck ? "SCL held low" : nullptr;
}

const char *softWrite(uint8_t reg, const uint8_t *data, int count) {
  sclStuck = false;
  startBus();
  if (!sendByte(CLOCK << 1)) { stopBus(); return "address not acknowledged"; }
  if (!sendByte(reg)) { stopBus(); return "register number not acknowledged"; }
  for (int i = 0; i < count; i++) {
    if (!sendByte(data[i])) { stopBus(); return "data byte not acknowledged"; }
  }
  stopBus();
  delay(10);
  return sclStuck ? "SCL held low" : nullptr;
}

const char *softWrite(uint8_t reg, uint8_t value) { return softWrite(reg, &value, 1); }

// The clock takes writes only between unlock() and lock() (CTR2 = 0x10, CTR1 = 0x0F).
void unlock() {
  softWrite(0x10, 0x80);
  softWrite(0x0F, 0x84);
}

void lock() {
  softWrite(0x0F, (uint8_t)0x00);
  softWrite(0x10, (uint8_t)0x00);
}

// ---------------- the ESP32's own I2C, for comparison ----------------
bool wireRead(const Pair &pair, uint8_t address, uint8_t reg, uint8_t *data, int count, bool stopBetween, int &error) {
  Wire.begin(pair.sda, pair.scl, 100000);
  Wire.setTimeOut(50);
  Wire.beginTransmission(address);
  Wire.write(reg);
  error = Wire.endTransmission(stopBetween);
  int got = 0;
  if (error == 0) {
    got = Wire.requestFrom(address, (uint8_t)count);
    for (int i = 0; i < got && i < count; i++) data[i] = Wire.read();
  }
  Wire.end();
  return got == count;
}

// ---------------- helpers ----------------
bool pulledUp(int pin) {  // an outside pull-up wins against the ESP32's weak pull-down
  pinMode(pin, INPUT_PULLDOWN);
  delay(5);
  bool high = digitalRead(pin);
  pinMode(pin, INPUT);
  return high;
}

void printBytes(const uint8_t *data, int count) {
  for (int i = 0; i < count; i++) Serial.printf(" %02X", data[i]);
}

int fromBcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
uint8_t toBcd(int v) { return (v / 10) << 4 | v % 10; }

// Prints the time held in the seven registers. False if it is not a real time.
bool printTime(const uint8_t *r) {
  int second = fromBcd(r[0] & 0x7F), minute = fromBcd(r[1] & 0x7F);
  int hour = (r[2] & 0x80) ? fromBcd(r[2] & 0x3F) : fromBcd(r[2] & 0x1F) % 12 + ((r[2] & 0x20) ? 12 : 0);
  int day = fromBcd(r[4] & 0x3F), month = fromBcd(r[5] & 0x1F), year = 2000 + fromBcd(r[6]);
  bool real = year >= 2026 && year <= 2040 && month >= 1 && month <= 12 && day >= 1 && day <= 31 &&
              hour < 24 && minute < 60 && second < 60;
  Serial.printf("%04d-%02d-%02d %02d:%02d:%02d UTC%s", year, month, day, hour, minute, second,
                real ? "" : " (not a real time)");
  return real;
}

time_t buildTimeUtc() {  // when this sketch was compiled, taken as Indian time
  const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char name[4] = {};
  struct tm t = {};
  int year;
  sscanf(__DATE__, "%3s %d %d", name, &t.tm_mday, &year);
  sscanf(__TIME__, "%d:%d:%d", &t.tm_hour, &t.tm_min, &t.tm_sec);
  t.tm_mon = (strstr(months, name) - months) / 3;
  t.tm_year = year - 1900;
  return mktime(&t) - IST_OFFSET_S;
}

// ---------------- the checks ----------------
bool found = false;     // clock acknowledged its address
bool readable = false;  // our driver could read it
bool wireOk = false;    // the ESP32's own I2C could read it
Pair clockPair = PAIRS[0];
Method bestMethod = REPEATED_START;
uint32_t bestHalfUs = 10;

bool tryReads(const Pair &pair) {
  const char *names[] = { "repeated start", "stop, then start", "no register number" };
  const uint32_t speeds[] = { 5, 50, 250 };  // about 80, 10 and 2 kHz
  uint8_t data[7];
  for (uint32_t speed : speeds) {
    for (int m = REPEATED_START; m <= NO_REGISTER; m++) {
      halfUs = speed;
      softBegin(pair);
      const char *failed = softRead(CLOCK, 0x00, data, 7, (Method)m);
      Serial.printf("  our driver, half-period %3lu us, %-18s: ", (unsigned long)speed, names[m]);
      if (failed) {
        Serial.println(failed);
        continue;
      }
      printBytes(data, 7);
      bool allHigh = true, allLow = true;  // the chip put nothing, or SDA is stuck
      for (uint8_t b : data) {
        allHigh = allHigh && b == 0xFF;
        allLow = allLow && b == 0x00;
      }
      Serial.println(allHigh || allLow ? "  (no real data)" : "");
      // without a register number the bytes may start anywhere: shown, not relied on
      if (allHigh || allLow || readable || m == NO_REGISTER) continue;
      readable = true;
      bestMethod = (Method)m;
      bestHalfUs = speed;
    }
  }
  return readable;
}

void checkWorkingClock() {
  halfUs = bestHalfUs;
  softBegin(clockPair);

  uint8_t all[0x20];
  Serial.println("\nRegisters:");
  for (int row = 0; row < 0x20; row += 8) {
    softRead(CLOCK, row, all + row, 8, bestMethod);
    Serial.printf("  %02X:", row);
    printBytes(all + row, 8);
    Serial.println();
  }
  Serial.print("Time held: ");
  bool real = printTime(all);
  Serial.println();
  Serial.printf("Coin cell as the clock measures it: %.2f V\n", (((all[0x1A] >> 7) << 8) | all[0x1B]) / 100.0);

  // Does it count?
  uint8_t before[7], after[7];
  softRead(CLOCK, 0x00, before, 7, bestMethod);
  delay(2500);
  softRead(CLOCK, 0x00, after, 7, bestMethod);
  Serial.printf("Seconds after 2.5 s: %02X -> %02X : %s\n", before[0], after[0],
                before[0] == after[0] ? "NOT COUNTING" : "counting");

  // Does it take a write? Alarm seconds (0x07) are unused here.
  uint8_t old = all[0x07], test = old == 0x25 ? 0x34 : 0x25, back = 0;
  unlock();
  const char *failed = softWrite(0x07, test);
  softRead(CLOCK, 0x07, &back, 1, bestMethod);
  softWrite(0x07, old);
  lock();
  Serial.printf("Write test: %s\n", failed ? failed : back == test ? "PASS" : "FAIL (value not kept)");

  if (!real) {
    time_t now = buildTimeUtc();
    struct tm t;
    gmtime_r(&now, &t);
    uint8_t stamp[7] = { toBcd(t.tm_sec), toBcd(t.tm_min), uint8_t(toBcd(t.tm_hour) | 0x80),
                         uint8_t(t.tm_wday), toBcd(t.tm_mday), toBcd(t.tm_mon + 1), toBcd(t.tm_year - 100) };
    unlock();
    softWrite(0x00, stamp, 7);
    lock();
    softRead(CLOCK, 0x00, after, 7, bestMethod);
    Serial.print("Set to the time this sketch was built. Now holds: ");
    printTime(after);
    Serial.println();
  }
}

void fullCheck() {
  found = readable = wireOk = false;
  Serial.println("\n=========== CLOCK FULL CHECK ===========");

  for (const Pair &pair : PAIRS) {
    bool upSda = pulledUp(pair.sda), upScl = pulledUp(pair.scl);
    Serial.printf("\nSDA=IO%d SCL=IO%d  pull-ups: SDA %s, SCL %s\n", pair.sda, pair.scl,
                  upSda ? "yes" : "NO", upScl ? "yes" : "NO");
    if (!upSda || !upScl) continue;

    halfUs = 10;
    softBegin(pair);
    Serial.print("  answering:");
    bool clockHere = false;
    for (uint8_t a = 8; a < 120; a++) {
      if (!softAnswers(a, false)) continue;
      Serial.printf(" 0x%02X", a);
      if (a == CLOCK) clockHere = true;
    }
    Serial.println();
    if (!clockHere || found) continue;

    found = true;
    clockPair = pair;
    Serial.printf("  clock address, write: %s   read: %s\n",
                  softAnswers(CLOCK, false) ? "yes" : "NO", softAnswers(CLOCK, true) ? "yes" : "NO");
    tryReads(pair);

    uint8_t data[7];
    int error;
    for (int stop = 0; stop < 2; stop++) {
      bool ok = wireRead(pair, CLOCK, 0x00, data, 7, stop, error);
      wireOk = wireOk || ok;
      Serial.printf("  ESP32 Wire, %-18s: ", stop ? "stop, then start" : "repeated start");
      if (ok) printBytes(data, 7);
      else Serial.printf("failed (error %d)", error);
      Serial.println();
    }

    halfUs = 10;
    softBegin(pair);
    if (softAnswers(GAUGE, false)) {
      const char *failed = softRead(GAUGE, 0x02, data, 2, REPEATED_START);
      Serial.printf("  compare: MAX17048 on these pins: %s", failed ? failed : "reads, ");
      if (!failed) Serial.printf("%.2f V", ((data[0] << 8) | data[1]) * 78.125e-6);
      Serial.println();
    }
  }

  if (found && !readable) {
    // The chip may be refusing reads: set the register that allows I2C (0x17) blind.
    Serial.println("\nNo reads. Trying to enable the chip's I2C register, then reading again:");
    halfUs = 50;
    softBegin(clockPair);
    unlock();
    const char *failed = softWrite(0x17, 0x80);
    lock();
    Serial.printf("  write: %s\n", failed ? failed : "acknowledged");
    tryReads(clockPair);
  }

  Serial.println("\n----------- VERDICT -----------");
  if (!found) {
    Serial.println("The clock does not answer on any pins. Check VCC at the chip (3.3 V), GND,");
    Serial.println("SDA, SCL, and the USB switch (ON for IO19/IO20).");
  } else if (readable) {
    checkWorkingClock();
    Serial.printf("\nThe clock can be read (SDA=IO%d SCL=IO%d).\n", clockPair.sda, clockPair.scl);
    if (!wireOk) Serial.println("Only our driver reads it: the node firmware should use this driver.");
    else Serial.println("Wire reads it too: the driver was not the problem. Suspect a loose joint.");
  } else if (wireOk) {
    Serial.println("Only the ESP32's Wire reads it. Send this whole output back.");
  } else {
    Serial.println("The clock acknowledges but gives no data, with any driver or speed.");
    Serial.println("Software cannot fix this. Now do this one test:");
    Serial.println("  power off, take the COIN CELL out, power on, run this again.");
    Serial.println("  No answer at all then = 3.3 V is not reaching the chip (it was running");
    Serial.println("  from the coin cell): repair the VCC joint. Same result = replace the module.");
  }
  if (found) Serial.println("\nReading every 2 s now. Press on joints and watch. r = full check again.");
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  fullCheck();
}

void loop() {
  if (Serial.available() && Serial.read() == 'r') fullCheck();
  static uint32_t last = 0;
  if (millis() - last < 2000) return;
  last = millis();
  if (!found) {
    fullCheck();
    delay(3000);
    return;
  }
  halfUs = readable ? bestHalfUs : 50;
  softBegin(clockPair);
  uint8_t data[7];
  const char *failed = softRead(CLOCK, 0x00, data, 7, readable ? bestMethod : REPEATED_START);
  if (failed) Serial.printf("read: %s\n", failed);
  else {
    Serial.print("read: ");
    printTime(data);
    Serial.println();
  }
}
