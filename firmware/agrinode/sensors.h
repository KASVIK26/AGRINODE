// I2C sensors, both fuel gauges, the clock (DS3231 or SD3031) and the RS485 soil sensor.
#pragma once
#include "record.h"

namespace sensors {
void begin();                // start the I2C bus
void readAll(Reading &r);    // everything on I2C; sets the *Ok flags
void sleep();                // put sensors into low power
void scan(Print &out);       // list I2C addresses that answer
String devices();            // the same list as text, both buses
bool present(uint8_t address);  // main bus (IO1, IO2) only

// The clock and the pack gauge may be wired to either bus; they are found by themselves.
bool clockFitted();
const char *clockName();      // "DS3231", "SD3031" or "none"
bool readClock(time_t &utc);  // stored as UTC
bool setClock(time_t utc);

// Powers the soil sensor, reads it, powers it off. Call only with the modem OFF.
bool readSoil(Soil &soil, uint16_t warmupMs);
// The same in steps, for the live dashboard, which keeps the sensor powered.
void soilOn();
bool soilPoll(Soil &soil);
void soilPinsIdle();
}  // namespace sensors
