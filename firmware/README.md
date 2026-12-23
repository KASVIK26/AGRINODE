# Firmware

ESP32-S3 (Waveshare SIM7670G V2).

- [agrinode/](agrinode/agrinode.ino): the node firmware, version 0.3.6 (0.3.6 adds a low-battery
  cutoff, sets aside a photo that keeps failing to upload, and opens bench mode only on
  `b` or `w`; **untested on hardware**. 0.3.5 adds a
  DS3231 clock at 0x68, found on either bus and preferred when both clocks answer;
  set and read back on the board 18 Dec, keeping time without power untested. 0.3.4 added a second
  I2C bus on IO19/IO20 for the clock and the pack gauge; the clock answered there on
  8 December). It drives the SD3031 itself and reads one register at a time, because this
  module stops after the first byte of a read; **setting and reading the time is untested**.
  The bench dashboard and one full cycle over 4G have run on the board (0.2.0).
  **WiFi upload, unattended sleep cycles and the daily photo are not tested.**
- [../docs/pending-work.md](../docs/pending-work.md): what is left to do.
- [tests/](tests/README.md): bench sketches for 4G data and solar sleep.

## What it does at each wake
1. Reads the I2C sensors, both fuel gauges and the clock.
2. Powers and reads the soil sensor (always with the modem off).
3. Appends to `/log/YYYYMMDD.csv` and queues a JSON record on the SD card.
4. Takes the daily photo (11:00 IST by default).
5. Opens a data link (see "WiFi or 4G"), sets the clock, uploads the queue, closes it.
6. Deep sleeps (10 minutes by default, longer when the pack is low).

Safety: a wake that hangs is restarted after 12 minutes; after three wakes that
never finish, six wakes run without camera and modem. Those six still upload over
WiFi if it is set up (if such a wake dies too, the next one stays offline). A stuck
I2C bus is clocked free before the sensors are read (untested).

**Not built yet:** push and email alerts, remote commands, live view,
firmware update over 4G.

## WiFi or 4G (WiFi untested)
Final deployment is 4G only. For long bench tests the node can use your WiFi:

- Fill in `WIFI_SSID` and `WIFI_PASSWORD` in `secrets.h` (2.4 GHz network only).
  While `WIFI_SSID` is set, every wake uses that WiFi. The modem stays off, and no
  GNSS or cell-tower position is looked up.
- If the WiFi does not join (router off), the records wait on the SD card. Set
  `CELL_AFTER_WIFI_FAILS` in `node_config.h` to use 4G for such a wake instead.
- It remembers the access point, so later wakes join in about a second.
- Leave `WIFI_SSID` empty for the field: 4G only, no WiFi radio use.
- Each record says how the previous upload went (`link`: `wifi` or `4g`), and
  `last_rssi_dbm` is the WiFi or the 4G signal.
- The same WiFi is used by the bench dashboard (`http://agrinode.local` or the
  address printed on the Serial Monitor). The dashboard that starts at power-on now
  gives up after 3 minutes without a visitor (`POWER_ON_DASHBOARD_MS`).
- Bench key `n` tests it: join, internet time, server reached.

## Crash tracing (0.3.1, untested; it did not work in 0.3.0)
The node notes the step it is in (sensors, soil, SD, photo, wifi, modem_on, gnss,
cell_location, ppp, time_sync, upload, live, link_off, sleep) in RTC memory. After a
crash, watchdog, brown-out or the 12-minute hang restart, the first record carries
that step as `crash_stage`, and the Serial Monitor prints it. The dashboard shows
the latest one under System health.

## Live mode (4G tested on hardware; WiFi not)
Switched on from the web dashboard for a set time. The node picks it up from the
reply to its next upload, keeps the modem on and one HTTPS connection open, and
sends a record every 10 s. The soil sensor can only be read with the modem off, so
every 5 minutes the node powers the modem down, reads soil and reconnects (about a
minute without data); records in between repeat the soil values with their age in
`soil_age_s`. Over WiFi the modem is off, so the soil sensor stays powered and every
record has a fresh soil reading. It stops on request, when the time runs out, when the pack is low, or
after three failed uploads.

## Position (cell lookup not tested on hardware)
GNSS until the first fix (retried daily), then weekly. While there has never been a
fix, the node asks the mobile network once a day with `AT+CLBS` (answered by
SIMCom's location server): rough, often hundreds of metres or worse. A GNSS fix
always replaces it. Bench key `l` shows what the modem replies.

## Build
Libraries: Adafruit AHTX0, BME280, INA219, VEML7700 (with BusIO and Unified
Sensor). The clocks (DS3231, SD3031) need no library.

Arduino IDE: ESP32S3 Dev Module, PSRAM OPI, Flash 16MB, partition 16M (3MB APP /
9.9MB FATFS), USB CDC On Boot disabled. Serial Monitor 115200.

Board switches: CAM ON; 4G and HUB OFF. Battery slide switch ON. USB switch ON if the
clock or the pack gauge is wired to IO19 (SDA) and IO20 (SCL), otherwise OFF.

## Bench mode
Press RESET, then type `b` within 10 seconds (or `w` for the WiFi dashboard). Bench
mode restarts into normal work after 30 minutes.

| Key | Test |
|---|---|
| `w` | WiFi dashboard (below) |
| `t` | everything, PASS or FAIL per part |
| `a` | live sensor values |
| `i` | list I2C addresses |
| `o` | soil sensor |
| `p` | SD card and camera |
| `m` | modem, network, PPP, internet time |
| `g` | GNSS position |
| `l` | rough position from mobile towers |
| `n` | WiFi: join, internet time, server reached |
| `s` | WiFi signal meter, repeating until a key |
| `c` | one full wake cycle |
| `x` | leave bench mode |

## WiFi dashboard (bench only)
Sensor, gauge and power readings seen working on the board on 5 December (owner).
Photo and GPS buttons not yet confirmed.

While `DASHBOARD_AT_POWER_ON` in `node_config.h` is true (bench and demo), every
power-on or RESET starts it with no key press, and the RGB LED stays lit. Set it to
false before field installation. Join the WiFi `AGRINODE` with the password printed
on the Serial Monitor (made once per board, so note it down), then open
`http://192.168.4.1`. The phone has no internet while joined. To use your own WiFi
instead, set `WIFI_SSID` and `WIFI_PASSWORD` in `secrets.h`; the address is printed.

It shows every sensor, both fuel gauges, SD card, clock and the I2C devices found,
takes a photo on request, and shows GPS satellites and position on request. GPS
starts the modem, so soil readings pause meanwhile. Type `x`, press Close, or leave
it unvisited to end it (3 minutes when it started at power-on, 30 when started with
`w`). Apart from the optional WiFi upload above, the field node never starts WiFi.

## Configuration
`bash backend/add-node.sh` writes `agrinode/secrets.h` (Git ignores it) with the
server address and keys. With no server address, records stay queued on the SD card
(up to 1000; the CSV logs keep everything). What the node sends and what the replies
mean: [backend/README.md](../backend/README.md).

To test an upload on the bench: press RESET, type `b` within 10 seconds, then send `c`.
