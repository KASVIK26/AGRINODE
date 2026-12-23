// AGRINODE: pins, addresses and fixed limits.
// Pin map and wiring: docs/hardware.md and docs/diagrams/.
#pragma once
#include <Arduino.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"  // no server configured: records stay queued on SD
#endif

#ifndef DEVICE_KEY  // a secrets.h written before the server existed
#define DEVICE_KEY ""
#endif

#ifndef WIFI_SSID  // an older secrets.h
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif

#define FW_VERSION "0.3.6"

#if ARDUINO_USB_CDC_ON_BOOT  // USB would take IO19 and IO20 from the second I2C bus
#error "Set Tools > USB CDC On Boot to Disabled."
#endif

// Server addresses under SERVER_URL (Supabase, see backend/)
#define INGEST_PATH "/rest/v1/rpc/ingest"
#define PHOTO_PATH "/storage/v1/object/photos/" NODE_ID "/"

namespace pins {
constexpr int I2C_SDA = 1;
constexpr int I2C_SCL = 2;
// Second I2C bus, for the clock and the pack gauge if the main one is too full.
// The board's USB switch must be ON, or these pins are wired to the modem's USB.
constexpr int I2C2_SDA = 19;
constexpr int I2C2_SCL = 20;
constexpr int GAUGE_SDA = 15;  // on-board MAX17048, shared with the camera bus
constexpr int GAUGE_SCL = 16;
constexpr int RS485_TX = 40;  // to converter RXD (also modem RI: use only with modem OFF)
constexpr int RS485_RX = 3;   // from converter TXD
constexpr int SENSOR_PWR = 45;  // soil sensor 12 V switch (also modem DTR)
constexpr int MODEM_PWR = 21;   // modem supply, LOW = off (4G DIP switch must be OFF)
constexpr int MODEM_RX = 17;    // ESP32 receives
constexpr int MODEM_TX = 18;    // ESP32 sends
constexpr int SD_CLK = 5;
constexpr int SD_CMD = 4;
constexpr int SD_D0 = 6;
constexpr int RGB = 38;
}  // namespace pins

namespace addr {
constexpr uint8_t VEML7700 = 0x10;
constexpr uint8_t RTC = 0x32;     // SD3031 clock
constexpr uint8_t DS3231 = 0x68;  // DS3231 clock (the module also has a 0x57 EEPROM)
constexpr uint8_t GAUGE = 0x36;  // both MAX17048s (separate buses)
constexpr uint8_t AHT20 = 0x38;
constexpr uint8_t INA_SOLAR = 0x40;  // as built (18 Dec): the plain module
constexpr uint8_t INA_LOAD = 0x41;   // has the A0 solder bridge
constexpr uint8_t BME_A = 0x76;
constexpr uint8_t BME_B = 0x77;
}  // namespace addr

namespace limits {
constexpr long IST_OFFSET_S = 19800;
constexpr float PACK_SAVER_V = 3.60f;     // proposed, tune from real data
constexpr float PACK_CRITICAL_V = 3.40f;  // proposed
// Below the cutoff there is no modem, camera or soil sensor until the pack has charged
// back to the resume level. Readings still go to SD and are uploaded after that.
constexpr float PACK_CUTOFF_V = 3.30f;
constexpr float PACK_RESUME_V = 3.45f;
constexpr uint8_t PHOTO_TRIES = 5;  // a photo that fails this often is moved to /failed
constexpr uint32_t CYCLE_DEADLINE_S = 12 * 60;  // a stuck wake restarts after this
constexpr uint32_t NETWORK_TIMEOUT_MS = 90000;
// WiFi is tried first whenever WIFI_SSID is set in secrets.h (long bench tests).
// Leave WIFI_SSID empty for the field: the node then uses 4G only.
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
// If WiFi does not join (router off, out of range): false keeps a WiFi test on WiFi
// only, and the records wait on SD. true uses 4G for that wake.
constexpr bool CELL_AFTER_WIFI_FAILS = false;
constexpr uint32_t GNSS_TIMEOUT_MS = 150000;
constexpr uint16_t GNSS_EVERY_MIN = 7 * 24 * 60;  // the node does not move: weekly once fixed
constexpr uint16_t GNSS_RETRY_MIN = 24 * 60;      // after a failed attempt
// cell-tower position, only while there has been no GNSS fix
constexpr uint16_t CELL_EVERY_MIN = 24 * 60;
constexpr uint16_t CELL_RETRY_MIN = 3 * 60;
// Live mode (switched on from the web dashboard): modem stays on, one record every
// few seconds. The soil sensor needs the modem off, so it is refreshed this often.
constexpr uint32_t LIVE_SOIL_EVERY_MS = 5UL * 60 * 1000;
constexpr uint8_t LIVE_FAILURES = 3;  // give up after this many failed uploads in a row
constexpr uint16_t UPLOADS_PER_WAKE = 20;
constexpr uint16_t QUEUE_MAX = 1000;  // oldest data is always kept in the daily CSV
constexpr uint8_t CRASHES_BEFORE_SAFE = 3;
constexpr uint8_t SAFE_CYCLES = 6;
constexpr uint32_t BENCH_KEY_WAIT_MS = 10000;
constexpr uint32_t BENCH_IDLE_MS = 15UL * 60 * 1000;
constexpr uint32_t BENCH_MAX_MS = 30UL * 60 * 1000;  // then a restart, whatever is running
// The dashboard that starts at power-on gives up after this long without a visitor,
// so an unattended power cut does not cost 30 minutes of readings.
constexpr uint32_t POWER_ON_DASHBOARD_MS = 3UL * 60 * 1000;
// Bench and demo: power-on or RESET starts the WiFi dashboard with no key press,
// so it works without a computer. Set false before the field installation.
constexpr bool DASHBOARD_AT_POWER_ON = false;
}  // namespace limits
