# Parts: sensors and modules

Updated 4 December 2026. The owner's purchase spreadsheet and later statements are
authoritative. "On invoice list" means bought, not tested. Shop pages were not opened.

| Part | On invoice list | Electrical fit | Note |
|---|---|---|---|
| Waveshare ESP32-S3-SIM7670G board | Yes | Yes | Camera and GNSS tested |
| 7-in-1 RS485 soil sensor (R224074; SN-3002 type) | Yes | Yes, via RS485 + 12 V | The only soil sensor |
| TTL to RS485 (C) | No | Yes, 3.3 V | Used in prototype, so presumably in hand |
| BME280 | Yes | Yes, I2C 3.3 V | Needs vented shield outdoors |
| VEML7700 | Yes | Yes, I2C | The only light sensor. Own enclosure, clear window |
| AHT20 | Yes | Yes, I2C | Inside the main enclosure |
| SD3031 RTC | Yes | Yes, I2C | |
| 2 x INA219 | No | Yes, I2C, up to 26 V | Owner confirms 2; second address 0x41 |
| 1 x MAX17048 breakout | No | Yes, I2C | In addition to the one on the board |
| Solar Power Manager (D) | Yes | 6-24 V input, 5 V out | See light-load risk in hardware.md |
| WAAREE 10 W panel | Yes | Check label Voc < 24 V | |
| 4 x Molicel INR18650-M35A, 3500 mAh | Yes | | Match before paralleling |
| 18650 holder, 1S3P | Owner has it | | For the three-cell pack |
| 2 x 18650 holder (invoice) | Yes | | |
| XL6009 boost with display | Yes | Owner set it to 12 V | Switch off in sleep; display draws power |
| AO3401 P-MOSFET x5 | Yes | Not used | SOT-23 too small to hand-solder (owner) |
| IRLZ44N x2 | Owner bought two | N-channel | One switches the sensor supply, one spare |
| SanDisk 32GB Max Endurance | Yes | Yes | Format FAT32 |
| Samsung T7 2TB SSD | Yes | Not usable by the node | Purpose unknown |
| Jio SIM | Owner has it | | Data not yet tested on the board |

## Superseded: do not use
`Final Procurement Links.pdf` is partly out of date (owner, 4 December 2026).

| In that PDF | Replaced by |
|---|---|
| DFRobot SEN0605 and SEN0604 soil sensors | One cheaper, locally bought 7-in-1 sensor |
| Adafruit BH1750 | VEML7700 |

## Still to confirm
- LTE and GNSS antennas (check what came with the board)
- Stevenson screen for BME280: printing at the college, expected about 6 Dec
  (MakerWorld model 1922952; needs three M4 rods). Check the material
- Main enclosure inner size (drawings assume 230 x 110 x 68 mm)
- 5 A fuse and holder; resistors: one 1 k, one 100 k
- Camera window for the enclosure

## Other items listed (not verified)
Enclosures (IP65), cable glands, perfboards, headers, screw terminals, standoffs,
24-pin and 8-pin 0.5 mm FFC cables and a 24-pin FFC extension connector, wire,
heat shrink, solder, flux, tools, GI pipe, adjustable solar mount.

Check the FFC cable "same side" contact direction against the extension connector
before use.
