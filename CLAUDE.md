# AGRINODE

Solar-powered, remote field monitoring node, to be installed at ICAR, Indore on a
GI pipe with a custom solar mount. **Deadline: 10 December 2026.**

## Read first
- [docs/requirements.md](docs/requirements.md): what the device must do
- [docs/design.md](docs/design.md): server, schedule, roles, alerts, remote control
- [docs/hardware.md](docs/hardware.md): board, pin map, buses, power
- [docs/bom.md](docs/bom.md): parts and verification status
- [docs/prototype-notes.md](docs/prototype-notes.md): what already works
- [docs/plan.md](docs/plan.md): schedule and risks
- [docs/open-questions.md](docs/open-questions.md): unanswered decisions

## Hard rules
- Board is Waveshare ESP32-S3-SIM7670G-4G **V2** (ESP32-S3R8, OV5640).
- GPIO 7-16, 39, 41, 42, 46 belong to the camera. Never put anything else on them.
- Never commit WiFi, APN or server credentials. They go in `secrets.h` (git-ignored).
- Soil readings are shown as sensor-reported values (owner: no lab validation).
  N/P/K registers may not be real measurements; do not claim lab accuracy.
- Mark anything not tested on the real hardware as untested.
- One 7-in-1 soil sensor and a VEML7700. The older procurement PDF listing two
  DFRobot soil sensors and a BH1750 is out of date.
- The board has 16MB flash and **8MB** PSRAM.

## Status (4 December 2026)
| Part | State |
|---|---|
| Camera | Tested: still photo and live view over phone WiFi |
| GNSS | User reports tested |
| I2C sensors, RS485 soil sensor | Half-working prototype, on pins that clash with the camera |
| 4G data | **Not tested** |
| SD logging, store-and-forward | Not started |
| Deep sleep, scheduled wake | Not started |
| Server / dashboard | Decided: Supabase + Cloudflare Pages. Not started |

Complete by 10 December; installation 2-3 days later.

## Layout
`firmware/` device code, `backend/` Supabase, `web/` dashboard, `docs/` notes.

## Build settings (Arduino IDE)
ESP32S3 Dev Module, PSRAM **OPI**, Flash 16MB, partition 16M (3MB APP / 9.9MB FATFS),
USB CDC On Boot disabled, upload port was COM7 (CH343). Compiled with esp32 core 3.3.12.

Board switches: CAM on when using the camera, 4G off unless using the modem.
