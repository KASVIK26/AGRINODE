# Bench tests: 4G data and solar sleep

Run them on the bare board, without the external sensor wiring.

**Keep the board's 4G switch OFF.** The sketches power the modem with GPIO 21.
The switch and GPIO 21 drive the same transistor (schematic): with the switch ON
the modem cannot be turned off, and holding GPIO 21 low wastes about 15 mA.

Test 1 results, 5 December:

| Run | Result |
|---|---|
| 1 (4G switch ON) | SIM, LTE (-69 dBm), data address, time passed. HTTP/HTTPS never started. GPIO 21 low did not turn the modem off |
| 2 | HTTP download 200 (0.7 s), HTTPS upload 200 (2.3 s), -61 dBm. GPIO 21 low still did not turn it off; the modem stayed powered through the reset, so the 4G switch was probably still ON (to be checked) |

| 3 (4G switch OFF) | HTTPS upload 200 (2.2 s). Modem silent with GPIO 21 low; log stopped before the PASS line |

Test 2, 5 December: **passed**. PPP link and IP address, five HTTPS uploads
(first 4.7 s, last 1.8 s), about 256 KB heap free.

Test 3 on **laptop USB**, 5 December: **sleep and timer wake passed** for 60, 120
and 600 s, with the modem powered at each wake and no restarts. Earlier in the
same log the board restarted when powering the modem; that stopped after the
board's cell was brought into use (battery switch, assumed). The solar manager
run is **not done**.

**The board's cell is required:** keep a charged 18650 in the holder with the
board's battery slide switch ON. When the sketch powers the modem, the board can
still vanish from the laptop for a few seconds and come back.

Arduino IDE settings: ESP32S3 Dev Module, PSRAM OPI, Flash 16MB, partition
16M (3MB APP / 9.9MB FATFS), USB CDC On Boot disabled. Serial Monitor 115200,
line ending "Newline".

## Setup for the 4G tests (1 and 2)
- Jio SIM with an active data plan, SIM PIN lock off
- LTE antenna on the MAIN connector, **before** powering up
- 18650 in the board's holder, battery slide switch ON (the modem draws short
  current peaks)
- DIP switches: all four OFF (4G, CAM, HUB, USB)
- Near a window or outdoors

## Test 1: `modem_4g_test`
Upload, open the Serial Monitor, press RESET, wait for the SUMMARY (up to about
5 minutes). It uses no WiFi. It sends one dummy record (`agrinode-test`, no
personal data or location) to the public echo service `postman-echo.com`.

| Line that fails | Check |
|---|---|
| Modem answers | Cell charged |
| SIM ready | SIM seated, PIN lock off |
| Registered / Signal | Antenna on MAIN, move to a window |
| Data connection | Data plan active, APN `jionet` |
| HTTP / HTTPS | Send the full output |
| Modem off with GPIO 21 LOW | 4G switch is OFF? If it is and this still fails, send the output |

Copy the **whole** Serial Monitor output, not only the summary.

## Test 2: `modem_ppp_test`
Only after test 1 passes. This is the path the real firmware plans to use. Pass
means an IP address and five `PASS` uploads.

## Test 3: `sleep_power_test`
Question: does the Solar Power Manager (D) keep its 5 V on while the node sleeps?
The answer picks power Plan A or Plan B ([hardware.md](../../docs/hardware.md)).

Keep the board's cell fitted, battery switch ON. DIP: all four OFF (the log's
cell voltage then reads 0, because the board's gauge shares the camera's I2C
pull-ups).

Move the board's USB-C from the PC to the manager's 5 V output. The manager runs
from its battery. The board sleeps 60 s, then 120 s, then 10 minutes repeatedly.
At each start **2 blinks = woke by itself**, **5 = it had lost power** (or was
reset). **2 followed a few seconds later by 5** = it restarted when it powered
the modem.

**The meter gives the answer, not the blinks:** the board can wake from its own
cell even if the manager has switched off. Multimeter on DC volts across the
manager's 5 V output. During a 10 minute sleep read it after 1 and 5 minutes,
and again just after the wake.
- 5 V stays on: the manager can feed a sleeping node (Plan A).
- 5 V drops and returns at the wake: usable, but check the board cell recharges.
- 5 V drops and stays off: Plan B.

**Sleep current:** meter in series in the 5 V line on the mA range, with a jumper
wire across the meter. Keep the jumper on while the board boots and is awake,
lift it only during sleep, and refit it before the wake. A modem peak through
the mA range can blow the meter's fuse. The reading includes any cell charging,
so use a full cell. Then read it again with the CAM switch ON: the field unit
needs it on, and the camera's supply is set by that switch, not by software.

**Read the log:** connect to the PC, open the Serial Monitor, press a key during
an awake window, type `l`. `POWER ON` lines from unplugging or resetting can be
ignored.

## Clock checks (on the wired unit)
`rtc_check`: quick check of the SD3031, now on IO19/IO20 (read it on IO1/IO2 on 8 Dec).

`rtc_full` (new, **not yet run on the board**): full check on IO19/IO20 and IO1/IO2
with its own I2C driver, compared with the ESP32's. Upload, open the Serial Monitor,
send the whole output up to the VERDICT. USB switch ON for IO19/IO20. Upload the
node firmware again afterwards.

## Send back
1. Full output of test 1, and of test 2
2. Manager run: did 5 V stay on, and if not, did it come back
3. Sleep current in mA
4. The log from test 3
