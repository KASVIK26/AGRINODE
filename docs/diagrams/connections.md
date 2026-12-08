# Point-to-point connections

Generated from `design_data.py`. The sensor power switch and the new pin map are **untested**.
Header pin numbers follow Waveshare's pinout; match the printed pin name on the board.

## Power in and battery

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| P1 | Panel +  (via gland G1) | INA219 #1  VIN+ | red | 20 AWG |  | [ ] |
| P2 | INA219 #1  VIN- | Solar Manager  solar input + | red | 20 AWG | 6-24 V input | [ ] |
| P3 | Panel -  (via gland G1) | Solar Manager  solar input - | black | 20 AWG |  | [ ] |
| P4 | Holder + | 5 A fuse, then Solar Manager  BAT + | red | 20 AWG | check polarity with meter first | [ ] |
| P5 | Holder - | Solar Manager  BAT - | black | 20 AWG |  | [ ] |
| P6 | Fused pack + | MAX17048  CELL + (BAT) | red | 26 AWG |  | [ ] |
| P7 | Pack - | MAX17048  GND | black | 26 AWG | also common ground | [ ] |

## 5 V distribution

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| P8 | Solar Manager  5 V out + | INA219 #2  VIN+ | red | 20 AWG | screw terminal | [ ] |
| P9 | INA219 #2  VIN- | 5 V bus (switch board) | red | 20 AWG |  | [ ] |
| P10 | Solar Manager  5 V out - | GND bus | black | 20 AWG |  | [ ] |
| P11 | 5 V bus | ESP32 board USB-C  VBUS | red | cut USB-C cable | right-angle plug | [ ] |
| P12 | GND bus | ESP32 board USB-C  GND | black | cut USB-C cable |  | [ ] |

## Sensor power switch: one IRLZ44N on the ground side (untested)

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| S1 | ESP32 IO45 (header pin 14) | R1 1k, then Q1 IRLZ44N  gate (leg 1) | grey | 26 AWG | also modem DTR, see notes | [ ] |
| S2 | Q1  gate (leg 1) | R2 100k to GND bus | resistor | - | keeps sensor off at boot | [ ] |
| S3 | Q1  source (leg 3) | GND bus | black | 22 AWG |  | [ ] |
| S4 | Q1  drain (leg 2) | XL6009  IN- | black | 22 AWG | switched ground | [ ] |
| S5 | 5 V bus | XL6009  IN+ | red | 22 AWG | direct, not switched | [ ] |

## RS485 and soil sensor (converter wiring proven on the prototype)

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| R1 | ESP32 IO40 (header pin 10) | Converter  RXD | green | 26 AWG | was GPIO8 on prototype | [ ] |
| R2 | Converter  TXD | ESP32 IO3 (header pin 24) | white | 26 AWG | was GPIO9 on prototype | [ ] |
| R3 | ESP32 GND | Converter  GND | black | 26 AWG |  | [ ] |
| R4 | Converter  A+ | Sensor  YELLOW (via G2) | yellow | sensor cable |  | [ ] |
| R5 | Converter  B- | Sensor  BLUE (via G2) | blue | sensor cable |  | [ ] |
| R6 | XL6009  OUT+ (12.0 V) | Sensor  BROWN (via G2) | brown | sensor cable | re-check 12.0 V first | [ ] |
| R7 | XL6009  OUT- | Sensor  BLACK (via G2) | black | sensor cable | NEVER to system GND | [ ] |
| R8 | Converter  PE | Sensor  BLACK | black | 26 AWG | NEVER to system GND | [ ] |
| R9 | ESP32 3V3 (header pin 1) | Converter  VCC | orange | 26 AWG | always on, as on the prototype | [ ] |

## I2C bus (3V3)

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| I1 | ESP32 3V3 (header pin 3) | Hub  3V3 | orange | 26 AWG |  | [ ] |
| I2 | ESP32 GND (header pin 2) | Hub  GND | black | 26 AWG |  | [ ] |
| I3 | ESP32 IO1 (header pin 20) | Hub  SDA | blue | 26 AWG | same as prototype | [ ] |
| I4 | ESP32 IO2 (header pin 16) | Hub  SCL | yellow | 26 AWG | same as prototype | [ ] |
| I5 | Hub  3V3/GND/SDA/SCL | AHT20 (0x38) | 4-wire | 26 AWG | inside box | [ ] |
| I6 | Hub  3V3/GND/SDA/SCL | SD3031 (0x32) | 4-wire | 26 AWG | inside box | [ ] |
| I7 | Hub  3V3/GND/SDA/SCL | INA219 #1 (0x40) VCC/GND/SDA/SCL | 4-wire | 26 AWG |  | [ ] |
| I8 | Hub  3V3/GND/SDA/SCL | INA219 #2 (0x41) VCC/GND/SDA/SCL | 4-wire | 26 AWG | A0 bridged | [ ] |
| I9 | Hub  SDA/SCL (+3V3 if a VIN pin exists) | MAX17048 (0x36) | 3-wire | 26 AWG |  | [ ] |
| I10 | Hub  3V3/GND/SDA/SCL (via G3) | BME280 (0x76/0x77) in Stevenson screen | Cat5e | pairs: SDA+GND, SCL+GND, 3V3+GND | under 1 m | [ ] |
| I11 | Hub  3V3/GND/SDA/SCL (via G4) | VEML7700 (0x10) in clear box | Cat5e | same pairing | under 1 m | [ ] |

## Plug-in items

| ID | From | To | Colour | Wire | Note | Done |
|---|---|---|---|---|---|---|
| M1 | Camera ribbon (24-pin) | Board camera connector | - | FFC | check contact side | [ ] |
| M2 | LTE antenna | Board MAIN IPEX | - | coax | fit before powering modem | [ ] |
| M3 | GNSS antenna | Board GNSS IPEX | - | coax |  | [ ] |
| M4 | Jio SIM, SanDisk 32 GB card | Board slots | - | - | FAT32 | [ ] |
| M5 | 4th M35A cell | Holder on the board | - | - | NEVER wired to the 3-cell pack | [ ] |

## Checks before first power-up

- [ ] All four cells within 0.05 V of each other before they go in any holder.
- [ ] Holder polarity confirmed with the meter at the connector, before it touches the solar manager.
- [ ] Battery and panel off the manager: its BAT minus and 5 V out minus beep on continuity. No beep: stop before wiring MAX17048 GND.
- [ ] Panel label read: Voc below 24 V. MPPT switch (if fitted) near the panel's Vmp, about 18 V.
- [ ] Power off: no short between 5 V and GND, 3V3 and GND, 12 V and GND.
- [ ] Power off: resistance from SDA to 3V3, and SCL to 3V3, is above 1.5 kilo-ohm.
- [ ] Converter on its own: no beep from its TTL GND to PE, A+ or B- (the switch relies on this isolation).
- [ ] Bench: IO45 high gives under 0.1 V from the IRLZ44N drain to GND with the XL6009 loaded; IO45 low switches it off.
- [ ] Red probe on sensor BLACK, black probe on system GND: no beep.
- [ ] 12.0 V between XL6009 OUT+ and OUT- with the switch on, before the soil sensor is connected.
- [ ] Modem powered: IO45 and IO40 measured before wiring them (shared with modem lines).
- [ ] Antennas fitted before the modem is powered.
- [ ] SD card fitted. Board switches: CAM on; 4G, HUB and USB off (firmware powers the modem).
