/*
  AGRINODE test 3: does the Solar Power Manager keep 5 V on while we sleep?

  The board sleeps for 60 s, 120 s, then 10 minutes again and again. Every
  start is recorded in flash, so you can unplug it, connect to the PC and read
  what happened.

  LED at each start:  green, 2 blinks = woke from its own sleep timer (good)
                      red,   5 blinks = power was off, or reset, or first start
                      blue,  5 blinks = another kind of reset

  The start is logged and the LED blinks BEFORE the modem is powered, so a
  restart caused by the modem shows as 2 blinks followed by 5 blinks.

  Serial (115200), during the 20 s awake window:
    any key = stay awake    l = show log    c = clear log    s = sleep now

  DIP: 4G switch OFF, so GPIO 21 alone powers the modem. With the switch ON the
  modem stays powered in sleep and GPIO 21 held LOW wastes about 15 mA.

  See ../README.md for how to run it. Untested on hardware.
*/
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_system.h"

constexpr gpio_num_t PIN_MODEM_PWR = GPIO_NUM_21;   // modem supply switch, LOW = off
constexpr gpio_num_t PIN_SENSOR_PWR = GPIO_NUM_45;  // soil sensor switch, held off
constexpr int PIN_RGB = 38;
constexpr uint8_t GAUGE = 0x36;  // MAX17048 on the board (SDA 15, SCL 16)

constexpr bool MODEM_ON_WHILE_AWAKE = true;
constexpr bool MODEM_OFF_IN_SLEEP = true;  // set false to compare
constexpr uint32_t AWAKE_SECONDS = 20;
const uint32_t SLEEP_PLAN[] = { 60, 120, 600 };  // last value repeats

enum Kind : uint8_t { TIMER_WAKE, POWER_ON, OTHER_RESET };

struct Entry {
  uint16_t number;
  uint8_t kind;
  uint8_t resetReason;
  uint16_t sleptSeconds;  // sleep that was planned before this start
  uint16_t cellMillivolts;
};

constexpr int LOG_SIZE = 40;
Entry logData[LOG_SIZE];
Preferences prefs;
uint16_t total = 0;        // starts recorded
uint16_t timerStreak = 0;  // timer wakes in a row

bool gaugeRead(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(GAUGE);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(GAUGE, (uint8_t)2) != 2) return false;
  value = (Wire.read() << 8) | Wire.read();
  return true;
}

uint16_t cellMillivolts() {
  uint16_t raw;
  return gaugeRead(0x02, raw) ? (uint16_t)(raw * 0.078125f) : 0;
}

void blink(uint8_t r, uint8_t g, uint8_t b, int times) {
  for (int i = 0; i < times; i++) {
    rgbLedWrite(PIN_RGB, g, r, b);  // this board's LED has red and green swapped
    delay(150);
    rgbLedWrite(PIN_RGB, 0, 0, 0);
    delay(150);
  }
}

void printLog() {
  Serial.println("\n  #   start              planned sleep   cell");
  int count = total < LOG_SIZE ? total : LOG_SIZE;
  for (int i = total - count; i < total; i++) {
    const Entry &e = logData[i % LOG_SIZE];
    const char *what = e.kind == TIMER_WAKE ? "timer wake" : e.kind == POWER_ON ? "POWER ON" : "other reset";
    Serial.printf("%3u   %-12s (%2u)   %5u s        %4u mV\n", e.number, what, e.resetReason,
                  e.sleptSeconds, e.cellMillivolts);
  }
  Serial.println("POWER ON with planned sleep above 0 = lost power or reset while asleep.");
  Serial.println("POWER ON with planned sleep 0 = restarted while awake (modem power-on?).\n");
}

void clearLog() {
  total = 0;
  timerStreak = 0;
  memset(logData, 0, sizeof(logData));
  prefs.clear();
  Serial.println("Log cleared.");
}

void releasePins() {
  // set the level first, then release the hold left over from sleep.
  // The modem is powered later, after this start has been logged.
  pinMode(PIN_SENSOR_PWR, OUTPUT);
  digitalWrite(PIN_SENSOR_PWR, LOW);
  pinMode(PIN_MODEM_PWR, OUTPUT);
  digitalWrite(PIN_MODEM_PWR, MODEM_OFF_IN_SLEEP ? LOW : HIGH);
  gpio_hold_dis(PIN_SENSOR_PWR);
  gpio_hold_dis(PIN_MODEM_PWR);
  gpio_deep_sleep_hold_dis();
}

void goToSleep() {
  int step = timerStreak < 3 ? timerStreak : 2;
  uint32_t seconds = SLEEP_PLAN[step];
  prefs.putUShort("planned", seconds);

  if (MODEM_ON_WHILE_AWAKE && MODEM_OFF_IN_SLEEP) {
    // ask the modem to shut down cleanly before its power is cut
    Serial1.begin(115200, SERIAL_8N1, 17, 18);
    Serial1.print("AT+CPOF\r");
    delay(3000);
    Serial1.end();
    pinMode(18, INPUT);
  }
  digitalWrite(PIN_MODEM_PWR, MODEM_OFF_IN_SLEEP ? LOW : HIGH);
  digitalWrite(PIN_SENSOR_PWR, LOW);
  gpio_hold_en(PIN_MODEM_PWR);
  gpio_hold_en(PIN_SENSOR_PWR);
  gpio_deep_sleep_hold_en();
  rgbLedWrite(PIN_RGB, 0, 0, 0);

  Serial.printf("Sleeping %lu s. Modem %s. Watch the 5 V now.\n", (unsigned long)seconds,
                MODEM_OFF_IN_SLEEP ? "off" : "on");
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  releasePins();
  Serial.begin(115200);
  delay(500);
  Wire.begin(15, 16);

  prefs.begin("sleeptest", false);
  total = prefs.getUShort("total", 0);
  timerStreak = prefs.getUShort("streak", 0);
  prefs.getBytes("log", logData, sizeof(logData));

  esp_reset_reason_t reason = esp_reset_reason();
  Kind kind = OTHER_RESET;
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) kind = TIMER_WAKE;
  else if (reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT) kind = POWER_ON;
  timerStreak = kind == TIMER_WAKE ? timerStreak + 1 : 0;

  logData[total % LOG_SIZE] = { (uint16_t)(total + 1), kind, (uint8_t)reason,
                                prefs.getUShort("planned", 0), cellMillivolts() };
  total++;
  prefs.putUShort("total", total);
  prefs.putUShort("streak", timerStreak);
  prefs.putUShort("planned", 0);
  prefs.putBytes("log", logData, sizeof(logData));

  Serial.println("\n=== AGRINODE sleep power test ===");
  printLog();

  if (kind == TIMER_WAKE) blink(0, 40, 0, 2);
  else if (kind == POWER_ON) blink(40, 0, 0, 5);
  else blink(0, 0, 40, 5);

  if (MODEM_ON_WHILE_AWAKE) {
    Serial.println("Powering the modem.");
    Serial.flush();
    delay(500);
    digitalWrite(PIN_MODEM_PWR, HIGH);
    delay(3000);
    Serial.println("Still running after the modem power-on.");
  }

  Serial.printf("Awake %lu s. Press a key to stay awake.\n", (unsigned long)AWAKE_SECONDS);
  uint32_t start = millis();
  bool hold = false;
  while (hold || millis() - start < AWAKE_SECONDS * 1000UL) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\r' || c == '\n') continue;
      if (c == 's') break;
      if (c == 'c') clearLog();
      if (c == 'l') printLog();
      if (!hold) Serial.println("Staying awake. s = sleep now.");
      hold = true;
    }
    delay(20);
  }
  goToSleep();
}

void loop() {}
