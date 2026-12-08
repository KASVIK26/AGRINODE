"""Single source of truth for the build drawings.

Edit values here, then run:  python generate.py
Nothing in this file has been verified on the assembled unit.
"""

# --- Enclosure, inner size in mm. ASSUMED: measure the real box and edit. ---
BOX = {"w": 110, "h": 230, "d": 68, "wall": 3, "confirmed": False}

# --- Site, mm ---
SITE = {
    "pole_total": 1524,      # 5 ft GI pipe (owner)
    "pole_buried": 457,      # 1.5 ft (owner)
    "box_below_top": 305,    # 1 ft (owner)
    "sensor_depth": 200,     # recommended, not the 500 mm first proposed
    "sensor_offset": 1000,   # distance from the pole's concrete
    "panel_w": 397,          # ASSUMED: typical 10 W panel, measure
    "panel_h": 280,          # ASSUMED
    "panel_tilt": 30,        # degrees, facing south
    "crop_height": 950,      # typical mature wheat, for scale only
}

# --- Parts inside the main box, front view, lid off, origin top-left, mm ---
# x, y = position; w, h = size on the back plate; z0, z1 = depth range
# src: "maker" = published size, "assumed" = typical module size, measure it
PARTS = [
    dict(id="gnss", name="GNSS antenna", short="GNSS", x=78, y=1, w=26, h=9, z0=22, z1=48,
         color="#c9a86a", src="assumed",
         note="On the inside of the top wall, ceramic face to the sky."),
    dict(id="lte", name="LTE antenna (flex)", short="LTE", x=0, y=8, w=2, h=78, z0=14, z1=40,
         color="#2b2b2b", src="assumed",
         note="Stick to a side wall, away from the pole and battery."),
    dict(id="aht", name="AHT20 (box climate)", short="AHT20", x=6, y=14, w=22, h=16, z0=6, z1=12,
         color="#7b3fb5", src="assumed", note="Measures the air inside the box. I2C 0x38."),
    dict(id="rtc", name="SD3031 RTC", short="SD3031", x=36, y=12, w=32, h=22, z0=6, z1=13,
         color="#1d7a46", src="assumed", note="Timestamps. I2C 0x32."),
    dict(id="hub", name="I2C / power hub (perfboard)", short="I2C HUB", x=39, y=40, w=30, h=22, z0=6, z1=16,
         color="#2f8f5b", src="assumed", note="One star point for 3V3, GND, SDA, SCL."),
    dict(id="ina2", name="INA219 #2 (5 V out)", short="INA219 0x41", x=6, y=40, w=26, h=22, z0=6, z1=14,
         color="#5b2a86", src="assumed", note="Bridge A0 for address 0x41."),
    dict(id="ina1", name="INA219 #1 (solar in)", short="INA219 0x40", x=6, y=66, w=26, h=22, z0=6, z1=14,
         color="#5b2a86", src="assumed", note="Default address 0x40."),
    dict(id="max", name="MAX17048 (3-cell pack)", short="MAX17048", x=36, y=68, w=18, h=18, z0=6, z1=11,
         color="#1f4fa3", src="assumed", note="Reads the pack voltage. I2C 0x36."),
    dict(id="mgr", name="Waveshare Solar Power Manager (D)", short="SOLAR MGR D", x=3, y=94, w=45, h=40, z0=6, z1=16,
         color="#15366e", src="maker",
         note="45 x 40 x 10 mm. Set the MPPT switch (if fitted) before mounting."),
    dict(id="cam", name="OV5640 camera on 15 deg wedge", short="CAMERA", x=52, y=100, w=18, h=18, z0=54, z1=66,
         color="#111111", src="assumed",
         note="Hold it on a bracket from the back plate, not on the lid."),
    dict(id="rs485", name="Waveshare TTL to RS485 (C)", short="RS485", x=55, y=88, w=15, h=43, z0=6, z1=11,
         color="#1b5e9a", src="maker", note="42.8 x 15.2 x 4.8 mm. Sits behind the camera."),
    dict(id="esp", name="ESP32-S3-SIM7670G board", short="ESP32-S3 + 4G", x=75, y=38, w=31, h=110, z0=24, z1=30,
         color="#14478a", src="maker",
         note="110 x 30.4 mm. Modem end up, USB-C faces the centre. Cell underneath."),
    dict(id="cells", name="3 x 18650 holder (1S3P)", short="3 x M35A 1S3P", x=4, y=138, w=64, h=78, z0=0, z1=21,
         color="#151515", src="assumed", note="Heavy part, keep low. Strap the cells."),
    dict(id="fuse", name="5 A fuse on pack +", short="FUSE 5A", x=18, y=219, w=34, h=9, z0=4, z1=14,
         color="#b03a2e", src="assumed", note="Right at the holder's positive lead."),
    dict(id="sw", name="Sensor power switch (perfboard)", short="SWITCH IRLZ44N", x=72, y=152, w=34, h=24, z0=6, z1=18,
         color="#2f8f5b", src="assumed", note="1 x IRLZ44N, 1k and 100k. Keep its metal tab from touching anything."),
    dict(id="xl", name="XL6009 boost with display (12 V)", short="XL6009 12V", x=72, y=179, w=34, h=48, z0=6, z1=21,
         color="#1c3f94", src="assumed", note="Powered only while reading the soil sensor."),
]

# Cable glands on the bottom face: x = centre across the width, mm
GLANDS = [
    dict(id="G1", x=16, label="Solar panel", cores="2-core, 0.75 mm2"),
    dict(id="G2", x=40, label="Soil sensor", cores="sensor's own 4-core"),
    dict(id="G3", x=64, label="BME280", cores="Cat5e, under 1 m"),
    dict(id="G4", x=88, label="VEML7700", cores="Cat5e, under 1 m"),
]

# --- Point-to-point connections ---
# (id, from, to, colour name, hex, wire, note)
CONNECTIONS = {
    "Power in and battery": [
        ("P1", "Panel +  (via gland G1)", "INA219 #1  VIN+", "red", "#d62828", "20 AWG", ""),
        ("P2", "INA219 #1  VIN-", "Solar Manager  solar input +", "red", "#d62828", "20 AWG", "6-24 V input"),
        ("P3", "Panel -  (via gland G1)", "Solar Manager  solar input -", "black", "#222222", "20 AWG", ""),
        ("P4", "Holder +", "5 A fuse, then Solar Manager  BAT +", "red", "#d62828", "20 AWG", "check polarity with meter first"),
        ("P5", "Holder -", "Solar Manager  BAT -", "black", "#222222", "20 AWG", ""),
        ("P6", "Fused pack +", "MAX17048  CELL + (BAT)", "red", "#d62828", "26 AWG", ""),
        ("P7", "Pack -", "MAX17048  GND", "black", "#222222", "26 AWG", "also common ground"),
    ],
    "5 V distribution": [
        ("P8", "Solar Manager  5 V out +", "INA219 #2  VIN+", "red", "#d62828", "20 AWG", "screw terminal"),
        ("P9", "INA219 #2  VIN-", "5 V bus (switch board)", "red", "#d62828", "20 AWG", ""),
        ("P10", "Solar Manager  5 V out -", "GND bus", "black", "#222222", "20 AWG", ""),
        ("P11", "5 V bus", "ESP32 board USB-C  VBUS", "red", "#d62828", "cut USB-C cable", "right-angle plug"),
        ("P12", "GND bus", "ESP32 board USB-C  GND", "black", "#222222", "cut USB-C cable", ""),
    ],
    "Sensor power switch: one IRLZ44N on the ground side (untested)": [
        ("S1", "ESP32 IO45 (header pin 14)", "R1 1k, then Q1 IRLZ44N  gate (leg 1)", "grey", "#8d99ae", "26 AWG", "also modem DTR, see notes"),
        ("S2", "Q1  gate (leg 1)", "R2 100k to GND bus", "resistor", "#999999", "-", "keeps sensor off at boot"),
        ("S3", "Q1  source (leg 3)", "GND bus", "black", "#222222", "22 AWG", ""),
        ("S4", "Q1  drain (leg 2)", "XL6009  IN-", "black", "#222222", "22 AWG", "switched ground"),
        ("S5", "5 V bus", "XL6009  IN+", "red", "#d62828", "22 AWG", "direct, not switched"),
    ],
    "RS485 and soil sensor (converter wiring proven on the prototype)": [
        ("R1", "ESP32 IO40 (header pin 10)", "Converter  RXD", "green", "#2a9d4a", "26 AWG", "was GPIO8 on prototype"),
        ("R2", "Converter  TXD", "ESP32 IO3 (header pin 24)", "white", "#cfd2d6", "26 AWG", "was GPIO9 on prototype"),
        ("R3", "ESP32 GND", "Converter  GND", "black", "#222222", "26 AWG", ""),
        ("R4", "Converter  A+", "Sensor  YELLOW (via G2)", "yellow", "#f2c200", "sensor cable", ""),
        ("R5", "Converter  B-", "Sensor  BLUE (via G2)", "blue", "#1d6fd1", "sensor cable", ""),
        ("R6", "XL6009  OUT+ (12.0 V)", "Sensor  BROWN (via G2)", "brown", "#8b4a20", "sensor cable", "re-check 12.0 V first"),
        ("R7", "XL6009  OUT-", "Sensor  BLACK (via G2)", "black", "#222222", "sensor cable", "NEVER to system GND"),
        ("R8", "Converter  PE", "Sensor  BLACK", "black", "#222222", "26 AWG", "NEVER to system GND"),
        ("R9", "ESP32 3V3 (header pin 1)", "Converter  VCC", "orange", "#f77f00", "26 AWG", "always on, as on the prototype"),
    ],
    "I2C bus (3V3)": [
        ("I1", "ESP32 3V3 (header pin 3)", "Hub  3V3", "orange", "#f77f00", "26 AWG", ""),
        ("I2", "ESP32 GND (header pin 2)", "Hub  GND", "black", "#222222", "26 AWG", ""),
        ("I3", "ESP32 IO1 (header pin 20)", "Hub  SDA", "blue", "#1d6fd1", "26 AWG", "same as prototype"),
        ("I4", "ESP32 IO2 (header pin 16)", "Hub  SCL", "yellow", "#f2c200", "26 AWG", "same as prototype"),
        ("I5", "Hub  3V3/GND/SDA/SCL", "AHT20 (0x38)", "4-wire", "#8d99ae", "26 AWG", "inside box"),
        ("I6", "Hub  3V3/GND/SDA/SCL", "SD3031 (0x32)", "4-wire", "#8d99ae", "26 AWG", "inside box"),
        ("I7", "Hub  3V3/GND/SDA/SCL", "INA219 #1 (0x40) VCC/GND/SDA/SCL", "4-wire", "#8d99ae", "26 AWG", ""),
        ("I8", "Hub  3V3/GND/SDA/SCL", "INA219 #2 (0x41) VCC/GND/SDA/SCL", "4-wire", "#8d99ae", "26 AWG", "A0 bridged"),
        ("I9", "Hub  SDA/SCL (+3V3 if a VIN pin exists)", "MAX17048 (0x36)", "3-wire", "#8d99ae", "26 AWG", ""),
        ("I10", "Hub  3V3/GND/SDA/SCL (via G3)", "BME280 (0x76/0x77) in Stevenson screen", "Cat5e", "#8d99ae", "pairs: SDA+GND, SCL+GND, 3V3+GND", "under 1 m"),
        ("I11", "Hub  3V3/GND/SDA/SCL (via G4)", "VEML7700 (0x10) in clear box", "Cat5e", "#8d99ae", "same pairing", "under 1 m"),
    ],
    "Plug-in items": [
        ("M1", "Camera ribbon (24-pin)", "Board camera connector", "-", "#999999", "FFC", "check contact side"),
        ("M2", "LTE antenna", "Board MAIN IPEX", "-", "#999999", "coax", "fit before powering modem"),
        ("M3", "GNSS antenna", "Board GNSS IPEX", "-", "#999999", "coax", ""),
        ("M4", "Jio SIM, SanDisk 32 GB card", "Board slots", "-", "#999999", "-", "FAT32"),
        ("M5", "4th M35A cell", "Holder on the board", "-", "#999999", "-", "NEVER wired to the 3-cell pack"),
    ],
}
