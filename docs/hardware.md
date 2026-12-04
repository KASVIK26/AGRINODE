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
| 21 | TF card D3/CS (read from schematic) |
| 17, 18 | Modem UART (from Waveshare demo code) |
| 19, 20 | USB |
| 33-37 | Used by OPI PSRAM |
| 38 | RGB LED |
| 0 | Boot button/strap |

The TF card-detect line is GPIO 46, which is also camera PCLK: do not use card detect.

## Proposed external pin map (NOT yet tested; verify with silkscreen and meter)
| GPIO | Use | Note |
|---|---|---|
| 1 | I2C SDA | Same as prototype |
| 2 | I2C SCL | Same as prototype |
| 40 | RS485 TX (to converter RXD) | Was GPIO 8 = camera Y3 |
| 3 | RS485 RX (from converter TXD) | Was GPIO 9 = camera Y4. Strapping pin |
| 45 | 12 V sensor supply enable | Strapping pin: MUST be low at boot (pull-down) |

No spare header pin remains for an RTC wake interrupt. Plan: wake with the ESP32
internal sleep timer and take timestamps from the SD3031.

## I2C addresses (bus on GPIO 1/2)
| Device | Address |
|---|---|
| VEML7700 | 0x10 |
| SD3031 | 0x32 |
| MAX17048 (external breakout, if used) | 0x36 |
| AHT20 | 0x38 |
| INA219 (second one at 0x41) | 0x40 |
| BME280 | 0x76 or 0x77 (prototype used 0x77) |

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
board from that 5 V. 5 V -> high-side switch -> XL6009 (12 V) -> soil sensor.

**Must test first:** the solar manager's SW6106 chip has a light-load shutdown
(search summary of its datasheet: below roughly 60 mA for about 32 s). A sleeping
node may lose the 5 V supply. The board cell would keep it alive, but if 5 V does
not return on wake, that cell drains while the pack stays full.
Datasheet: files.waveshare.com/wiki/Solar-Power-Manager-(D)/SW6106_Datasheet_EN.pdf

Plan B if the test fails: run the board from the pack's battery voltage and bypass
the 5 V boost, with all cells as one pool. Check the XL6009 starts at 3.0-4.2 V.

- The M35A cells are unprotected: add a fuse on the pack and keep protection in
  the charging path.
- Never connect the 10 W panel to the board's solar input: it is set for 5-6 V.
- High-side switch: AO3401 (P-channel) driven by a small N-channel stage.
  IRLZ44N is only marginal if driven directly by 3.3 V for large currents.
- Match cells' voltage before connecting them in parallel.
- Sleep current of the whole node is unknown. Measure it with the multimeter.
- Waveshare FAQ: continuous photo/video draws about 1.8 A (about 9 W).
