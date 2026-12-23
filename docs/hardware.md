# Hardware

## Board
Waveshare ESP32-S3-SIM7670G-4G V2.0: ESP32-S3R8, 16MB flash, 8MB OPI PSRAM,
OV5640 camera, SIM7670G (LTE Cat-1 + GNSS), TF slot, MAX17048 on board.

Sources: docs.waveshare.com/ESP32-S3-SIM7670G-4G (overview, Arduino, FAQ),
the Waveshare V2 schematic PDF, and the Waveshare demo package.

## Pins already used on the board
| GPIO | Use |
|---|---|
| 7-14, 39, 41, 42, 46 | Camera data and timing |
| 15, 16 | Camera control bus, shared with on-board MAX17048 |
| 4, 5, 6 | TF card (CMD 4, CLK 5, D0 6) |
| 21 | Modem supply switch, shared with the 4G DIP switch (see below). Not the TF card |
| 17, 18 | Modem UART (from Waveshare demo code) |
| 19, 20 | Modem USB while the USB DIP switch is OFF; free when it is ON (second I2C bus, below) |
| 33-37 | Used by OPI PSRAM |
| 38 | RGB LED |
| 0 | Boot button/strap |

The TF card-detect line is GPIO 46, which is also camera PCLK: do not use card detect.

**Modem power switch.** A high-side switch (FDC6333C) feeds the SIM7670G's whole
supply, and that supply also pulls PWRKEY so the modem starts by itself. Its
control point has **two** inputs through 100 ohm each (schematic): GPIO 21 and
the board's 4G DIP switch (BAT_SET, tied to 3V3 when ON).

- **4G switch OFF in this project.** GPIO 21 then decides: HIGH = on, LOW or
  floating = off. Seen 5 Dec: the modem stopped answering with GPIO 21 low (the
  test's PASS line was not captured).
- Powering the modem on drops the board's USB hub and serial port for a few
  seconds on a laptop (seen 5 Dec; the ESP32 kept running). Likely the inrush
  current; cause not measured.
- With 5 V on the USB-C port, the USB hub's 3V3 converter is enabled even while
  the ESP32 sleeps (schematic). Include this in the sleep current measurement.
- 4G switch ON: the modem is always powered. Seen on hardware (5 Dec): GPIO 21
  low did not turn it off. The two 100 ohm resistors then also waste about 15 mA
  (calculated).

GPIO 21 can be held in deep sleep. Test:
[firmware/tests](../firmware/tests/README.md).

**Camera supply and the board's fuel gauge** (schematic, not tested): the camera
rails are enabled by the CAM DIP switch only. The I2C pull-ups on GPIO 15/16,
which the on-board MAX17048 uses, hang on the camera's 3V3, so CAM must be ON to
read it.

**Board battery switch** (SW1, separate from the DIP switches; schematic, not
tested): the cell supplies the board only with this slide switch ON. The
on-board MAX17048 measures the board's supply rail, not the cell itself, so with
USB power connected it does not show the backup cell's voltage.

**Network time** (seen once on hardware): `AT+CCLK?` returned UTC time with a
`+22` (5 h 30 min) zone tag. Do not add or subtract the tag blindly.

## Proposed external pin map (NOT yet tested)

Header order checked against Waveshare's pinout drawing. Wiring, header pin numbers
and the switch circuit are in [diagrams/](diagrams/).

| GPIO | Use | Note |
|---|---|---|
| 1 | I2C SDA | Same as prototype |
| 2 | I2C SCL | Same as prototype |
| 40 | RS485 TX (to converter RXD) | Was GPIO 8 = camera Y3. Also modem RI |
| 3 | RS485 RX (from converter TXD) | Was GPIO 9 = camera Y4. Strapping pin |
| 45 | 12 V sensor supply enable | Strapping pin: MUST be low at boot (pull-down). Also modem DTR |

GPIO 40 and 45 reach the modem (RI, DTR) through a TXB0104 level shifter powered
from the modem's 1.8 V rail. With the modem powered, measure both before connecting. Firmware
must send `AT&D0`, hold 45 low when idle, and leave 40 and 3 floating while the
sensor is unpowered. If 40 misbehaves, GPIO 0 is the fallback (boot strap risk).

No spare header pin remains for an RTC wake interrupt. Plan: wake with the ESP32
internal sleep timer and take timestamps from the SD3031.

**Second I2C bus: SDA = IO19, SCL = IO20** (firmware 0.3.2). On 8 Dec the external
MAX17048 read correctly there (3.91 V, 65 %). The SD3031 module sends the first byte
of a read correctly (seconds, counting) and then 0xFF, so multi-byte reads fail. Cause
not found. Firmware 0.3.3 reads one register at a time (untested). On 18 Dec, 4G data
and time sync worked with the USB switch ON (bench key `m`;
upload that way untested). Without a working clock, the MAX17048 can go back to
IO1/IO2 and the switch to OFF. The clock did
not answer on the full main bus (8 Dec; it answered with only the AHT20 and both
INA219 beside it). The firmware finds the clock and the external MAX17048 on either
bus. **The board's USB DIP switch must be ON**: OFF, an FSUSB42 switch (U12) wires
IO19/20 to the modem's USB pins; ON, it sends the modem's USB to the on-board hub and
leaves the two pins free (V2 schematic). The modem is driven over its UART either way.
A laptop on the USB-C port would then also see the modem as a USB device. Keep USB CDC
On Boot disabled.

**IO0 cannot carry I2C** (V2 schematic): besides the BOOT button and the
auto-program transistor it has a 4.7k pull-up and two 100 nF capacitors (C31,
C51) to ground, far too much capacitance for an I2C line.

## I2C addresses (bus on GPIO 1/2)
| Device | Address |
|---|---|
| VEML7700 | 0x10 |
| SD3031 (removed 18 Dec; the DS3231 replaces it) | 0x32 |
| DS3231 clock (set and read back 18 Dec; keeping time without power untested); its module also shows an EEPROM at 0x57 | 0x68 |
| MAX17048 (external breakout, if used) | 0x36 |
| AHT20 | 0x38 |
| INA219, solar panel (as built, 18 Dec) | 0x40 |
| INA219, 5 V supply to the node (A0 bridged) | 0x41 |
| BME280 | 0x76 or 0x77 (prototype used 0x77) |

SD3031 module (DFR0998): its pins run VCC, GND, **SCL, SDA** (SCL first). With the
two signal wires swapped it did not answer at all (found 6 Dec with
`firmware/tests/rtc_check`).

## RS485 soil sensor (verified in the prototype)
SN-3002-TR-ECTHNPKPH-N01, Modbus RTU, slave 1, 4800 8N1, function 03.
Wires: brown +12 V, black GND, yellow A, blue B.

| Register | Value | Scale |
|---|---|---|
| 0x0000 | Moisture | /10 |
| 0x0001 | Temperature | /10 |
| 0x0002 | EC | 1 |
| 0x0003 | pH | /10 |
| 0x0004-6 | N, P, K | see caveat |
| 0x0007 | Salinity | 1 |
| 0x0008 | TDS | 1 |

Caveat noted in the prototype: per the SN-3002 documentation, the N/P/K registers
are temporary read/write registers and may not be real measurements.

## Power (proposal, needs confirmation and testing)
Plan A: 10 W panel -> Solar Power Manager (D) with 3 matched cells in parallel ->
5 V -> board USB-C. The 4th cell sits in the board's holder and is charged by the
board from that 5 V. 5 V -> XL6009 (12 V, ground side switched) -> soil sensor.

**Must test first:** the solar manager's SW6106 chip has a light-load shutdown
(search summary of its datasheet: below roughly 60 mA for about 32 s). A sleeping
node may lose the 5 V supply. The board cell would keep it alive, but if 5 V does
not return on wake, that cell drains while the pack stays full.
Datasheet: files.waveshare.com/wiki/Solar-Power-Manager-(D)/SW6106_Datasheet_EN.pdf

- Waveshare lists a **low-current mode, entered by double-pressing** the
  manager's button (search summary of its product page). Timeout and whether it
  survives a battery disconnect are unknown.
- Measured 5 December (owner), board on the manager's USB-C with the board cell
  fitted, 10 minute sleep: 4.97 V at 1 min, 4.96 V at 5 min, 4.94 V after the
  wake. The output stayed on. Not known: whether low-current mode was set,
  whether charging the board cell is what kept it on, and behaviour over hours.
- Tested 5 December (owner): after disconnecting and reconnecting the manager's
  battery, its output **came back by itself** with the board connected, no button
  press. Recovery after a fully drained pack is not tested.
- The board's blue power LED is wired to 3V3 and stays lit in deep sleep
  (schematic); firmware cannot switch it off.

Plan B if the test fails: run the board from the pack's battery voltage and bypass
the 5 V boost, with all cells as one pool. Check the XL6009 starts at 3.0-4.2 V.

- The M35A cells are unprotected: add a fuse on the pack and keep protection in
  the charging path.
- Never connect the 10 W panel to the board's solar input: it is set for 5-6 V.
- Cell holder for the pack: 1S3P (owner). XL6009 already set to 12 V (owner).
- Sensor switch (owner's choice, AO3401 is too small to hand-solder): one IRLZ44N
  in the XL6009's ground lead. IO45 -> 1 k -> gate, 100 k gate to GND, source to
  GND, drain to XL6009 IN-; 5 V goes straight to IN+. The second IRLZ44N is spare.
  Untested.
  - Relies on the RS485 converter being isolated: its PE sits on the XL6009 ground.
    Check with a meter first.
  - XL6009 IN- / OUT- and sensor black must never touch system ground.
  - 3.3 V gate drive is below the datasheet's on-resistance test points; check the
    drain-to-GND voltage stays under 0.1 V under load.
  - The converter stays on 3V3 all the time, as on the prototype. Measure its
    current in the sleep test.
- Match cells' voltage before connecting them in parallel.
- Sleep current of the whole node is unknown. Measure it with the multimeter.
- Waveshare FAQ: continuous photo/video draws about 1.8 A (about 9 W).
