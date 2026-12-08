// Clock module (DFRobot SD3031, DFR0998) check, on the second bus:
//   module VCC -> 3V3     module GND -> GND
//   module SDA -> IO19    module SCL -> IO20     (board USB switch ON)
// For the main bus, set PIN_A to 1 and PIN_B to 2.
// Open the Serial Monitor at 115200. It repeats every 3 s, so you can press on
// wires and solder joints and watch the result change.
// The module has its own 4.7k pull-up on SDA and SCL (DFRobot schematic V1.0).
// Upload the node firmware again when you have finished.
// Run 6 Dec: it found a clock whose two signal wires were swapped.
// Run 8 Dec 17:10 on IO1/IO2: it read the clock's time registers.
#include <Wire.h>

constexpr int PIN_A = 19;  // expected SDA
constexpr int PIN_B = 20;  // expected SCL
constexpr uint8_t CLOCK_ADDR = 0x32;

// A line with the module's pull-up stays high even against the ESP32's weak pull-down.
bool pulledUp(int pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(5);
  bool high = digitalRead(pin);
  pinMode(pin, INPUT);
  return high;
}

bool shorted() {
  pinMode(PIN_B, INPUT_PULLUP);
  pinMode(PIN_A, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_A, LOW);
  delay(2);
  bool both = !digitalRead(PIN_B);
  pinMode(PIN_A, INPUT);
  pinMode(PIN_B, INPUT);
  return both;
}

// Lists every device that answers; true if the clock is one of them.
bool scan(int sda, int scl, uint32_t hz) {
  bool clockFound = false;
  int found = 0;
  Serial.printf("  SDA=IO%d SCL=IO%d at %3lu kHz:", sda, scl, (unsigned long)(hz / 1000));
  Wire.begin(sda, scl, hz);
  Wire.setTimeOut(50);
  for (uint8_t address = 8; address < 120; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", address);
      found++;
      if (address == CLOCK_ADDR) clockFound = true;
    }
  }
  Serial.println(found ? "" : " none");

  if (clockFound) {
    Wire.beginTransmission(CLOCK_ADDR);
    Wire.write((uint8_t)0);
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom(CLOCK_ADDR, (uint8_t)7) == 7) {
      Serial.print("    time registers:");
      for (int i = 0; i < 7; i++) Serial.printf(" %02X", Wire.read());
      Serial.println("  (sec min hour weekday day month year)");
    } else {
      Serial.println("    time registers: READ FAILED");
    }
  }
  Wire.end();
  return clockFound;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nCLOCK MODULE CHECK");
}

void loop() {
  bool upA = pulledUp(PIN_A), upB = pulledUp(PIN_B);
  Serial.printf("\nPull-up seen on IO1: %s, on IO2: %s\n", upA ? "yes" : "NO", upB ? "yes" : "NO");
  bool joined = upA && upB ? shorted() : false;
  if (joined) Serial.println("SDA and SCL are touching each other.");

  bool normal = scan(PIN_A, PIN_B, 100000);
  bool slow = scan(PIN_A, PIN_B, 10000);
  bool swapped = scan(PIN_B, PIN_A, 100000);

  Serial.print("RESULT: ");
  if (normal) Serial.println("clock answers. Wiring is good.");
  else if (slow) Serial.println("clock answers only at low speed. Shorten the wires and remake the joints.");
  else if (swapped) Serial.println("clock answers with the wires swapped. Swap SDA and SCL.");
  else if (!upA || !upB) Serial.println("a line is not reaching the module's pull-up. Check that joint and the module's VCC.");
  else if (joined) Serial.println("remove the short between SDA and SCL.");
  else Serial.println("lines reach the module but the chip does not answer.");
  delay(3000);
}
