# AGRINODE

Solar-powered, remote field monitoring node, to be installed at ICAR, Indore on a
GI pipe with a custom solar mount. **Deadline: 10 December 2026.**

## Read first
- [docs/requirements.md](docs/requirements.md): what the device must do
- [docs/design.md](docs/design.md): server, schedule, roles, alerts, remote control
- [docs/hardware.md](docs/hardware.md): board, pin map, buses, power
- [docs/diagrams/](docs/diagrams/README.md): wiring, connections, box layout, 3D
- [docs/bom.md](docs/bom.md): parts and verification status
- [docs/prototype-notes.md](docs/prototype-notes.md): what already works
- [docs/plan.md](docs/plan.md): schedule and risks
- [docs/open-questions.md](docs/open-questions.md): unanswered decisions
- [docs/pending-work.md](docs/pending-work.md): what is built, tested and still to do

## Hard rules
- Board is Waveshare ESP32-S3-SIM7670G-4G **V2** (ESP32-S3R8, OV5640).
- GPIO 7-16, 39, 41, 42, 46 belong to the camera. Never put anything else on them.
- GPIO 21 is a board control line. Do not wire anything to it.
- Never commit WiFi, APN or server credentials. They go in `secrets.h` (git-ignored).
- Soil readings are shown as sensor-reported values (owner: no lab validation).
  N/P/K registers may not be real measurements; do not claim lab accuracy.
- Mark anything not tested on the real hardware as untested.
- One 7-in-1 soil sensor and a VEML7700. The older procurement PDF listing two
  DFRobot soil sensors and a BH1750 is out of date.
- The board has 16MB flash and **8MB** PSRAM.

## Status (6 December 2026)
| Part | State |
|---|---|
| Camera | Tested: still photo and live view over phone WiFi |
| GNSS | User reports tested |
| I2C sensors, RS485 soil sensor | Half-working prototype, on pins that clash with the camera |
| 4G data | Tested 5 Dec over Jio: HTTP and HTTPS with AT commands, and PPP with the ESP32's own HTTPS |
| Node firmware 0.3.5 (`firmware/agrinode`; DS3231 clock at 0x68 added in 0.3.5, set from 4G and read back 18 Dec, keeping time without power **untested**; second I2C bus on IO19/20: pack gauge read there 8 Dec; the clock sends only the first byte of a read, so 0.3.3 reads one register at a time (**untested**); 4G data and time sync with the USB switch ON worked 18 Dec, upload that way **untested**): sensors, SD queue, daily photo, upload over WiFi only (if `WIFI_SSID` is set) else 4G, sleep. The WiFi path is new and **untested**; everything below was seen on 0.2.0 | Bench WiFi dashboard seen working 5 Dec, including both INA219 (load 4.93 V, 290 mA). Full cycle with upload over 4G worked once 6 Dec from the bench (7 records, 0.2.0), and live mode sent a record every 10 s. Cell location tried once: no result. Clock chip (SD3031) answers since 6 Dec (SDA and SCL had been swapped); not yet read in a record. Unattended sleep cycles and daily photo **not tested** |
| Deep sleep, scheduled wake | Timer wake tested 5 Dec on laptop USB (60/120/600 s, modem power-cycled). Manager 5 V stayed on through one 10 min sleep. Over hours and sleep current **not tested** |
| Server (`backend/`) | Supabase tables, photo bucket and access rules applied; tested from the PC 6 Dec. Node uploads arrived 6 Dec |
| Web dashboard (`web/`) | Redesigned 8 Dec (3D node, live sky, Open-Meteo forecast), tested with made-up data. Deployed 9 Dec to https://agrinode.pages.dev (direct upload, not tied to Git). The redesign is not tried with the real sign-in or node data |

Complete by 10 December; installation 2-3 days later.

## Layout
`firmware/` device code, `backend/` Supabase, `web/` dashboard, `docs/` notes.

## Build settings (Arduino IDE)
ESP32S3 Dev Module, PSRAM **OPI**, Flash 16MB, partition 16M (3MB APP / 9.9MB FATFS),
USB CDC On Boot disabled, upload port was COM7 (CH343). Compiled with esp32 core 3.3.12.

Board switches: CAM on when using the camera. 4G switch always off: firmware
powers the modem with GPIO 21 (switch on forces the modem on). Seen 5 Dec: with
the switch off, PPP works after GPIO 21 high, and the modem goes silent when low.
USB switch ON when the clock is wired to IO19/IO20 (docs/hardware.md), else OFF.
