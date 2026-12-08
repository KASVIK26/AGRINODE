"""Build every drawing from design_data.py.

    python generate.py

Outputs: wiring.svg, pinouts.svg, layout.svg, field.svg, connections.md,
build-guide.html, agrinode-3d.html
"""
import json
from html import escape
from pathlib import Path

from design_data import BOX, SITE, PARTS, GLANDS, CONNECTIONS

OUT = Path(__file__).parent
FONT = "Segoe UI, Roboto, Arial, sans-serif"
RED, BLK, GRY, ORG = "#d62828", "#222222", "#7a8494", "#f77f00"
GRN, YEL, BLU, BRN, WHT = "#2a9d4a", "#d9a400", "#1d6fd1", "#8b4a20", "#8a8f98"


# ------------------------------------------------------------------ SVG helpers
class Svg:
    def __init__(self, w, h, title, subtitle):
        self.w, self.h = w, h
        self.e = [f'<rect width="{w}" height="{h}" fill="#ffffff"/>']
        self.top = []
        self.text(30, 38, title, 24, "#10233f", weight=700)
        self.text(30, 60, subtitle, 13, "#5b6678")

    def rect(self, x, y, w, h, fill="#f4f7fb", stroke="#33517a", sw=1.5, rx=8, extra=""):
        self.e.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" '
                      f'stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def line(self, x1, y1, x2, y2, color="#333", sw=1.5, extra=""):
        self.e.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{color}" '
                      f'stroke-width="{sw}" {extra}/>')

    def text(self, x, y, s, size=12, color="#1c2736", anchor="start", weight=400, extra="", top=False):
        t = (f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" fill="{color}" '
             f'text-anchor="{anchor}" font-weight="{weight}" {extra}>{escape(str(s))}</text>')
        (self.top if top else self.e).append(t)

    def wire(self, pts, color, tag=None, at=None, sw=2.6):
        d = " ".join(f"{x},{y}" for x, y in pts)
        self.e.append(f'<polyline points="{d}" fill="none" stroke="{color}" stroke-width="{sw}" '
                      f'stroke-linejoin="round" stroke-linecap="round"/>')
        if tag:
            if at is None:  # middle of the longest segment
                segs = list(zip(pts, pts[1:]))
                a, b = max(segs, key=lambda s: abs(s[0][0] - s[1][0]) + abs(s[0][1] - s[1][1]))
                at = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            self.tag(at[0], at[1], tag, color)

    def tag(self, x, y, s, color):
        w = 8 + 6.6 * len(s)
        self.top.append(f'<rect x="{x - w / 2}" y="{y - 8}" width="{w}" height="16" rx="8" '
                        f'fill="#fff" stroke="{color}" stroke-width="1.4"/>')
        self.text(x, y + 4, s, 10.5, "#111", "middle", 700, top=True)

    def dot(self, x, y, color="#222"):
        self.top.append(f'<circle cx="{x}" cy="{y}" r="4" fill="{color}"/>')

    def gnd(self, x, y, label="GND"):
        self.line(x, y, x, y + 10, BLK, 2)
        for i, half in enumerate((11, 7, 3)):
            self.line(x - half, y + 10 + i * 4, x + half, y + 10 + i * 4, BLK, 2)
        self.text(x + 15, y + 17, label, 10, "#444")

    def block(self, x, y, w, h, title, lines=(), fill="#f4f7fb", stroke="#33517a", center=False):
        self.rect(x, y, w, h, fill, stroke)
        self.text(x + w / 2, y + 20, title, 13, "#10233f", "middle", 700)
        for i, s in enumerate(lines):
            if center:
                self.text(x + w / 2, y + 38 + i * 15, s, 10.5, "#4a5568", "middle")
            else:
                self.text(x + 10, y + 38 + i * 15, s, 10.5, "#4a5568")

    def pin(self, x, y, label, side):
        self.dot(x, y, "#33517a")
        if side == "L":
            self.text(x + 8, y + 4, label, 10.5, "#111", weight=600, top=True)
        elif side == "R":
            self.text(x - 8, y + 4, label, 10.5, "#111", "end", 600, top=True)
        elif side == "T":
            self.text(x, y + 15, label, 10.5, "#111", "middle", 600, top=True)
        else:
            self.text(x, y - 8, label, 10.5, "#111", "middle", 600, top=True)

    def resistor(self, x1, y1, x2, y2, label):
        if y1 == y2:
            mid = (x1 + x2) / 2
            self.line(x1, y1, mid - 20, y1, BLK, 2)
            self.line(mid + 20, y1, x2, y1, BLK, 2)
            self.rect(mid - 20, y1 - 7, 40, 14, "#fff7d6", BLK, 1.5, 2)
            self.text(mid, y1 - 11, label, 10.5, "#111", "middle", 600, top=True)
        else:
            mid = (y1 + y2) / 2
            self.line(x1, y1, x1, mid - 20, BLK, 2)
            self.line(x1, mid + 20, x1, y2, BLK, 2)
            self.rect(x1 - 7, mid - 20, 14, 40, "#fff7d6", BLK, 1.5, 2)
            self.text(x1 - 11, mid + 4, label, 10.5, "#111", "end", 600, top=True)

    def svg(self):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" '
                f'width="{self.w}" height="{self.h}">' + "".join(self.e) + "".join(self.top) + "</svg>")


# --------------------------------------------------------------- 1. Schematic
def wiring():
    s = Svg(1820, 1240, "AGRINODE wiring diagram",
            "Labels P / S / R / I match the point-to-point table. Draft before assembly: the switch circuit "
            "and the new pin map are not yet tested on hardware.")
    PWR, MOD = "#fff3f0", "#eef6ff"

    s.block(40, 140, 150, 100, "SOLAR PANEL", ["10 W, faces south", "check Voc < 24 V"], PWR, RED, True)
    s.block(270, 140, 160, 110, "INA219 #1", ["solar input", "address 0x40", "I2C: see bus below"], center=True)
    s.block(520, 120, 200, 260, "SOLAR POWER MGR (D)", [], PWR, RED)
    s.text(620, 258, "6-24 V in, 5 V / 3 A out", 11, "#4a5568", "middle")
    s.text(620, 274, "MPPT switch: about 18 V", 11, "#4a5568", "middle")
    s.block(800, 140, 160, 110, "INA219 #2", ["5 V output", "address 0x41", "(bridge A0)"], center=True)
    s.block(40, 290, 150, 90, "3 x M35A (1S3P)", [], PWR, RED)
    s.block(270, 430, 160, 90, "MAX17048", ["pack voltage / %", "I2C 0x36"], center=True)

    s.pin(190, 175, "+", "R"); s.pin(190, 215, "-", "R")
    s.pin(270, 175, "VIN+", "L"); s.pin(430, 175, "VIN-", "R")
    s.pin(520, 175, "SOLAR +", "L"); s.pin(520, 215, "SOLAR -", "L")
    s.pin(520, 320, "BAT +", "L"); s.pin(520, 350, "BAT -", "L")
    s.pin(720, 175, "5V +", "R"); s.pin(720, 215, "5V -", "R")
    s.pin(800, 175, "VIN+", "L"); s.pin(960, 175, "VIN-", "R")
    s.pin(190, 320, "+", "R"); s.pin(190, 350, "-", "R")

    s.wire([(190, 175), (270, 175)], RED, "P1")
    s.wire([(430, 175), (520, 175)], RED, "P2")
    s.wire([(190, 215), (230, 215), (230, 272), (480, 272), (480, 215), (520, 215)], BLK, "P3", (355, 272))
    s.wire([(190, 320), (270, 320)], RED, "P4", (230, 320))
    s.rect(270, 308, 80, 24, "#ffe3e0", RED, 1.5, 4)
    s.text(310, 325, "FUSE 5 A", 11, "#8a1c12", "middle", 700, top=True)
    s.wire([(350, 320), (520, 320)], RED)
    s.wire([(190, 350), (520, 350)], BLK, "P5", (230, 350))
    s.wire([(380, 320), (380, 430)], RED, "P6", (380, 395)); s.dot(380, 320, RED)
    s.wire([(405, 350), (405, 430)], BLK, "P7", (405, 372)); s.dot(405, 350)
    s.pin(380, 430, "+", "T"); s.pin(405, 430, "-", "T")
    s.wire([(720, 175), (800, 175)], RED, "P8")
    s.wire([(720, 215), (765, 215), (765, 262)], BLK, "P10", (765, 240)); s.gnd(765, 262)

    # 5 V bus
    s.wire([(960, 175), (1010, 175), (1010, 470)], RED, "P9", (990, 175), 3.4)
    s.text(1018, 200, "5 V BUS", 12, RED, weight=700)

    # ESP32 board
    s.block(640, 500, 300, 380, "", [], MOD)
    s.text(790, 590, "ESP32-S3-SIM7670G-4G V2", 14, "#10233f", "middle", 700)
    for i, t in enumerate(["OV5640 camera (ribbon)", "SIM7670G: 4G + GNSS", "LTE and GNSS antennas",
                           "Jio SIM, 32 GB TF card", "4th M35A cell in its own holder"]):
        s.text(790, 615 + i * 17, t, 11, "#4a5568", "middle")
    s.pin(760, 500, "USB VBUS", "T"); s.pin(850, 500, "USB GND", "T")
    s.wire([(1010, 300), (760, 300), (760, 500)], RED, "P11", (760, 400)); s.dot(1010, 300, RED)
    s.wire([(850, 500), (850, 478), (890, 478)], BLK, "P12", (850, 462)); s.gnd(890, 478)

    left = [(580, "3V3", ORG), (620, "GND", BLK), (665, "IO1 SDA", BLU), (705, "IO2 SCL", YEL)]
    for y, name, _ in left:
        s.pin(640, y, name, "L")
    right = [(540, "IO45"), (730, "IO40 TX"), (760, "IO3 RX"), (805, "3V3"), (845, "GND")]
    for y, name in right:
        s.pin(940, y, name, "R")
    s.wire([(940, 845), (975, 845), (975, 852)], BLK, "R3", (962, 845)); s.gnd(975, 852)

    # Switch circuit: one N-channel MOSFET in the XL6009's ground lead
    s.rect(1030, 430, 330, 190, "none", "#9aa6b8", 1.2, 10, 'stroke-dasharray="7 5"')
    s.text(1040, 640, "SENSOR POWER SWITCH  -  untested", 12, "#374151", weight=700)
    s.block(1180, 460, 110, 80, "Q1 IRLZ44N", ["", "switch"], "#fff", "#333", True)
    s.dot(1235, 460, "#33517a"); s.text(1244, 455, "D", 10.5, "#111", weight=700, top=True); s.pin(1180, 505, "G", "L"); s.pin(1235, 540, "S", "B")
    s.wire([(940, 540), (1050, 540), (1050, 505), (1066, 505)], GRY, "S1", (995, 540))
    s.resistor(1066, 505, 1146, 505, "R1 1k")
    s.wire([(1146, 505), (1180, 505)], GRY)
    s.dot(1156, 505, GRY)
    s.resistor(1156, 505, 1156, 570, "R2 100k"); s.gnd(1156, 570)
    s.tag(1130, 556, "S2", GRY)
    s.wire([(1235, 540), (1235, 565)], BLK, "S3", (1262, 556)); s.gnd(1235, 565)

    # XL6009, converter, sensor
    s.block(1420, 320, 170, 112, "XL6009", ["", "", "", "set to 12.0 V"], PWR, RED, True)
    s.pin(1420, 365, "IN+", "L"); s.pin(1420, 400, "IN-", "L")
    s.pin(1590, 365, "OUT+", "R"); s.pin(1590, 400, "OUT-", "R")
    s.wire([(1010, 365), (1420, 365)], RED, "S5", (1200, 365)); s.dot(1010, 365, RED)
    s.wire([(1420, 400), (1235, 400), (1235, 460)], BLK, "S4", (1330, 400))

    s.block(1420, 640, 170, 200, "", [], MOD)
    s.text(1505, 784, "TTL-RS485 (C)", 13, "#10233f", "middle", 700)
    s.text(1505, 800, "isolated", 10.5, "#4a5568", "middle")
    for y, n in [(680, "VCC"), (730, "RXD"), (760, "TXD"), (815, "GND")]:
        s.pin(1420, y, n, "L")
    for y, n in [(700, "A+"), (730, "B-"), (815, "PE")]:
        s.pin(1590, y, n, "R")
    s.wire([(940, 805), (1060, 805), (1060, 680), (1420, 680)], ORG, "R9", (1240, 680))
    s.wire([(940, 730), (1420, 730)], GRN, "R1", (1260, 730))
    s.wire([(1420, 760), (940, 760)], WHT, "R2", (1260, 760))
    s.wire([(1420, 815), (1390, 815), (1390, 840)], BLK, "R3", (1390, 827)); s.gnd(1390, 840)

    s.block(1670, 460, 120, 310, "", [], "#f3fbf4", "#2f7d46")
    s.text(1730, 610, "7-in-1", 14, "#10233f", "middle", 700)
    s.text(1730, 628, "SOIL SENSOR", 12, "#10233f", "middle", 700)
    s.text(1730, 646, "Modbus 4800 8N1", 10, "#4a5568", "middle")
    for y, n in [(520, "BROWN"), (560, "BLACK"), (700, "YELLOW"), (730, "BLUE")]:
        s.pin(1670, y, n, "L")
    s.wire([(1590, 365), (1648, 365), (1648, 520), (1670, 520)], BRN, "R6", (1648, 440))
    s.wire([(1590, 400), (1625, 400), (1625, 560), (1670, 560)], BLK, "R7", (1625, 470))
    s.wire([(1590, 700), (1670, 700)], YEL, "R4")
    s.wire([(1590, 730), (1670, 730)], BLU, "R5")
    s.wire([(1590, 815), (1625, 815), (1625, 560)], BLK, "R8", (1625, 790)); s.dot(1625, 560)

    # I2C bus
    buses = [(960, "SDA", BLU, 600, 665, "I3"), (985, "SCL", YEL, 580, 705, "I4"),
             (1010, "3V3", ORG, 560, 580, "I1"), (1035, "GND", BLK, 540, 620, "I2")]
    for by, name, color, vx, py, tag in buses:
        s.wire([(640, py), (vx, py), (vx, by)], color, tag, (vx, 920 - (buses.index((by, name, color, vx, py, tag))) * 20))
        s.wire([(40, by), (1560, by)], color)
        s.dot(vx, by, color)
        s.text(1570, by + 4, f"{name} bus (hub)", 11, "#222", weight=700)
    devices = [("AHT20", "0x38, in box", "I5"), ("SD3031 RTC", "0x32, in box", "I6"),
               ("INA219 #1", "0x40 (above)", "I7"), ("INA219 #2", "0x41 (above)", "I8"),
               ("MAX17048", "0x36 (above)", "I9"), ("BME280", "via G3, in screen", "I10"),
               ("VEML7700", "0x10, via G4", "I11")]
    for i, (name, sub, tag) in enumerate(devices):
        x = 40 + i * 218
        s.block(x, 1095, 190, 62, name, [sub], "#f6f0fb", "#6b3fa0", True)
        for j, (by, bname, color, *_rest) in enumerate(buses):
            if name == "MAX17048" and bname in ("3V3",):
                pass
            px = x + 38 + j * 38
            s.wire([(px, by), (px, 1095)], color, sw=1.8)
            s.dot(px, by, color)
            s.pin(px, 1095, bname, "T") if False else None
        s.tag(x + 95, 1072, tag, "#6b3fa0")

    notes = [
        "Join every GND together (one common ground).",
        "IO40 / IO45 are also the modem RI / DTR lines (through a level shifter):",
        "  with 4G on, measure both before connecting; firmware sends AT&D0.",
        "Do not use IO21 (board control line) or IO7-16, 39, 41, 42, 46 (camera).",
        "The cell in the board holder is never wired to the 3-cell pack.",
        "XL6009 IN- and OUT- never touch system GND, or the switch is bypassed.",
    ]
    s.rect(1040, 80, 750, 150, "#fff9e8", "#c99700", 1.4)
    s.text(1056, 103, "BEFORE YOU SOLDER", 13, "#7a5b00", weight=700)
    for i, n in enumerate(notes):
        s.text(1056, 124 + i * 18, n, 12, "#3d3523")
    s.text(40, 1195, "Wire: 20 AWG for panel, battery and 5 V; 26 AWG for signals; Cat5e (under 1 m) to BME280 "
                     "and VEML7700.", 12, "#4a5568")
    return s.svg()


# --------------------------------------------------- 2. Header and MOSFET pinouts
H2 = ["GND", "TXD0", "RXD0", "IO41", "IO40", "IO39", "IO45", "IO2", "IO42", "IO1", "IO21", "IO3",
      "IO19", "IO20", "IO0", "RX1", "TX1", "VBAT", "GND"]
H1 = ["3V3", "3V3", "GND", "IO4", "IO5", "IO6", "IO46", "IO15", "IO16", "IO7", "IO8", "IO9", "IO10",
      "IO11", "IO12", "IO13", "IO14", "5V", "GND"]
USE2 = {"IO40": ("RS485 TX (R1)", GRN), "IO45": ("12 V switch (S1)", GRY), "IO2": ("SCL (I4)", YEL),
        "IO1": ("SDA (I3)", BLU), "IO3": ("RS485 RX (R2)", WHT)}
CAMERA = {"IO7", "IO8", "IO9", "IO10", "IO11", "IO12", "IO13", "IO14", "IO15", "IO16", "IO39", "IO41",
          "IO42", "IO46"}


def pinouts():
    s = Svg(1180, 760, "Which pin is which",
            "Board drawn as it sits in the box: modem end up. Pin order from Waveshare's pinout. "
            "Always match the silkscreen name before soldering.")
    s.rect(330, 90, 200, 640, "#14478a", "#0b2c59", 2, 10)
    s.rect(365, 105, 130, 150, "#c9ced6", "#8a93a1", 1.5, 6)
    s.text(430, 185, "SIM7670G", 14, "#222", "middle", 700, top=True)
    s.rect(330, 265, 34, 44, "#c9ced6", "#666", 1.2, 5)
    s.text(322, 292, "USB-C", 11, "#111", "end", 700, top=True)
    s.rect(390, 600, 80, 80, "#20242b", "#000", 1, 6)
    s.text(430, 646, "ESP32-S3", 12, "#fff", "middle", 700, top=True)
    s.text(430, 300, "TOP = modem", 11, "#cfe0ff", "middle", top=True)
    # row 1 is at the ESP end, which is at the bottom here
    for i in range(19):
        y = 700 - i * 20 - (0 if i < 19 else 0)
        y = 706 - i * 21
        for hdr, x, side in ((H2, 346, "L"), (H1, 514, "R")):
            name = hdr[i]
            used = USE2.get(name) if side == "L" else None
            if side == "R" and name == "3V3":
                used = ("3V3: hub, RS485 (I1, R9)", ORG)
            if side == "L" and name == "GND" and i == 0:
                used = ("ground (I2, R3)", BLK)
            fill = used[1] if used else ("#c0392b" if name in CAMERA else "#e8c766")
            s.e.append(f'<circle cx="{x}" cy="{y}" r="7" fill="{fill}" stroke="#222" stroke-width="1"/>')
            tx = x - 24 if side == "L" else x + 24
            anchor = "end" if side == "L" else "start"
            s.text(tx, y + 4, f"{name}  (pin {2 * i + (2 if side == 'L' else 1)})", 11.5,
                   "#9b1c10" if name in CAMERA else "#111", anchor, 700 if used else 400)
            if used:
                lx = 190 if side == "L" else 648
                s.text(lx, y + 4, used[0], 12, "#0b5d2a", "end" if side == "L" else "start", 700)
    s.text(40, 90, "Red names = camera pins.", 12, "#9b1c10", weight=700)
    s.text(40, 108, "Never connect anything.", 12, "#9b1c10")

    # the switch, in words
    s.rect(860, 100, 290, 260, "#f7f9fc")
    s.text(1005, 125, "Sensor switch: one IRLZ44N", 13, "#10233f", "middle", 700)
    for i, t in enumerate(["Leg 1 (G): IO45 through 1k,", "      and 100k to GND", "Leg 2 (D): XL6009 IN-",
                           "Leg 3 (S): system GND", "", "5 V goes straight to XL6009 IN+.",
                           "IO45 high = sensor powered.", "No other wire from XL6009", "ground to system ground."]):
        s.text(880, 155 + i * 21, t, 12.5)

    s.rect(860, 380, 290, 340, "#f7f9fc")
    s.text(1005, 405, "IRLZ44N (TO-220), printed face to you", 13, "#10233f", "middle", 700)
    s.rect(955, 425, 100, 60, "#c9ced6", "#666", 1, 4)
    s.e.append('<circle cx="1005" cy="450" r="12" fill="#fff" stroke="#666"/>')
    s.rect(955, 485, 100, 110, "#20242b", "#000", 1, 4)
    s.text(1005, 545, "IRLZ44N", 13, "#fff", "middle", 700, top=True)
    for x, n in ((972, "1 G"), (1005, "2 D"), (1038, "3 S")):
        s.rect(x - 4, 595, 8, 70, "#c9ced6", "#666", 1, 1)
        s.text(x, 685, n, 12, "#111", "middle", 700)
    s.text(1005, 708, "N-channel. Metal tab is also Drain.", 11.5, "#4a5568", "middle")
    return s.svg()


# --------------------------------------------------------- 3. Enclosure layout
def layout():
    K = 4
    W, H, D = BOX["w"], BOX["h"], BOX["d"]
    s = Svg(1560, 1330, "Main enclosure layout",
            f"Inner size ASSUMED {H} x {W} x {D} mm. Measure your box before drilling. "
            "* = typical module size, check against the real part.")
    ox, oy = 60, 130
    s.text(ox, 90, "A. Front view, lid off", 15, "#10233f", weight=700)
    s.rect(ox - 12, oy - 12, W * K + 24, H * K + 24, "#d9dee5", "#555f6e", 2, 18)
    s.rect(ox, oy, W * K, H * K, "#fbfcfd", "#555f6e", 1.5, 8)
    for i, p in enumerate(PARTS, 1):
        x, y, w, h = ox + p["x"] * K, oy + p["y"] * K, p["w"] * K, p["h"] * K
        dash = 'stroke-dasharray="6 4"' if p["id"] == "cam" else ""
        op = "0.55" if p["id"] == "cam" else "0.22"
        s.rect(x, y, w, h, p["color"], p["color"], 1.8, 5, f'fill-opacity="{op}" {dash}')
        star = "*" if p["src"] == "assumed" else ""
        cx, cy = x + w / 2, y + h / 2
        if p["id"] == "cam":
            cy -= 14
        if w < 60:
            s.text(cx + 4, cy, p["short"] + star, 11, "#111", "middle", 700,
                   f'transform="rotate(-90 {cx + 4} {cy})"', True)
        else:
            s.text(cx, cy + 4, p["short"] + star, 11.5, "#111", "middle", 700, top=True)
        s.e.append(f'<circle cx="{x + 9}" cy="{y + 9}" r="8" fill="#10233f"/>')
        s.text(x + 9, y + 12.5, i, 9.5, "#fff", "middle", 700)
    # header pins on the ESP board (modem end up, header 2 on the left edge)
    esp = next(p for p in PARTS if p["id"] == "esp")
    for name, row, color in (("IO1", 10, BLU), ("IO2", 8, YEL), ("IO3", 12, WHT), ("IO40", 5, GRN),
                             ("IO45", 7, GRY)):
        py = oy + (esp["y"] + 104.5 - (row - 1) * 2.54) * K
        px = ox + (esp["x"] + 1.2) * K
        s.e.append(f'<circle cx="{px}" cy="{py}" r="4" fill="{color}" stroke="#000"/>')
        s.text(px + 8, py + 3.5, name, 9.5, "#111", weight=700, top=True)
    for g in GLANDS:
        gx = ox + g["x"] * K
        s.rect(gx - 22, oy + H * K + 12, 44, 30, "#3a4250", "#111", 1, 4)
        s.text(gx, oy + H * K + 32, g["id"], 12, "#fff", "middle", 700)
        s.text(gx, oy + H * K + 62, g["label"], 10.5, "#111", "middle")
    s.text(ox, oy - 20, f"width {W} mm", 11, "#555")
    s.text(ox - 24, oy + H * K / 2, f"length {H} mm", 11, "#555", "middle",
           extra=f'transform="rotate(-90 {ox - 24} {oy + H * K / 2})"')

    # side view
    sx = ox + W * K + 90
    s.text(sx, 90, "B. Side view (depth)", 15, "#10233f", weight=700)
    s.rect(sx - 8, oy - 12, D * K + 16, H * K + 24, "#d9dee5", "#555f6e", 2, 12)
    s.rect(sx, oy, D * K, H * K, "#fbfcfd", "#555f6e", 1.5, 6)
    s.rect(sx, oy, 6, H * K, "#8c96a5", "#555f6e", 1, 0)
    for p in PARTS:
        if p["id"] in ("aht", "ina2", "ina1", "max", "hub", "rtc"):
            continue
        s.rect(sx + p["z0"] * K, oy + p["y"] * K, (p["z1"] - p["z0"]) * K, p["h"] * K, p["color"],
               p["color"], 1.4, 3, 'fill-opacity="0.2"')
    for key, label in (("esp", "ESP32 board"), ("cells", "cells"), ("cam", "camera"), ("mgr", "solar mgr"),
                       ("xl", "XL6009"), ("gnss", "GNSS")):
        p = next(q for q in PARTS if q["id"] == key)
        s.text(sx + (p["z0"] + p["z1"]) / 2 * K, oy + (p["y"] + p["h"] / 2) * K + 4, label, 10.5, "#111",
               "middle", 700, top=True)
    cam = next(p for p in PARTS if p["id"] == "cam")
    wy = oy + (cam["y"] + cam["h"] / 2) * K
    s.rect(sx + D * K - 2, wy - 36, 12, 72, "#7fd3ff", "#1d6fd1", 1.5, 2)
    s.text(sx + D * K + 16, wy + 4, "window", 11, "#1d6fd1", weight=700)
    s.text(sx, oy + H * K + 32, "back plate", 11, "#555")
    s.text(sx + D * K, oy + H * K + 32, "lid", 11, "#555", "end")
    s.text(sx + D * K / 2, oy - 20, f"depth {D} mm", 11, "#555", "middle")

    # legend
    lx = sx + D * K + 90
    s.text(lx, 90, "C. Parts (position of top-left corner, mm)", 15, "#10233f", weight=700)
    s.text(lx, 132, "No.", 11, "#555", weight=700); s.text(lx + 34, 132, "Part", 11, "#555", weight=700)
    s.text(lx + 330, 132, "across, down", 11, "#555", weight=700)
    s.text(lx + 440, 132, "size", 11, "#555", weight=700)
    for i, p in enumerate(PARTS, 1):
        y = 132 + i * 24
        s.line(lx, y + 7, lx + 530, y + 7, "#e3e8ef", 1)
        s.rect(lx - 2, y - 11, 22, 16, p["color"], p["color"], 1, 3, 'fill-opacity="0.35"')
        s.text(lx + 9, y + 1, i, 11, "#111", "middle", 700)
        s.text(lx + 34, y, p["name"], 12)
        s.text(lx + 330, y, f'{p["x"]}, {p["y"]}', 12)
        s.text(lx + 440, y, f'{p["w"]} x {p["h"]}' + (" *" if p["src"] == "assumed" else ""), 12)
    ty = 132 + (len(PARTS) + 2) * 24
    s.text(lx, ty, "D. Assembly order", 15, "#10233f", weight=700)
    steps = [
        "1. Cut a thin mounting plate (acrylic / FR4 / sunboard) to the inner size.",
        "2. Dry-fit every part on paper at 1:1 before drilling anything.",
        "3. Drill glands in the BOTTOM face only, toward the lid side so nuts clear the cells.",
        "4. Fix XL6009, switch board and fuse; test 12.0 V and switching on the bench.",
        "5. Fix solar manager and INA219s (set the MPPT switch first).",
        "6. Fix hub, RTC, AHT20, MAX17048; run I2C wires; scan the bus.",
        "7. Fix RS485 converter, then the camera bracket over it.",
        "8. Fit the ESP32 board on 25 mm standoffs (its cell is underneath).",
        "9. Antennas, ribbon, USB-C lead; SIM and card.",
        "10. Cells last. Drip loop under every gland, silica gel inside.",
    ]
    for i, t in enumerate(steps):
        s.text(lx, ty + 28 + i * 22, t, 12.5)
    s.text(lx, ty + 270, "Minimum inner size for this layout: about 230 x 110 x 65 mm.", 13, "#9b1c10", weight=700)
    s.text(lx, ty + 290, "A 115 x 90 x 55 mm box cannot hold the 110 mm board with the cells.", 12.5, "#9b1c10")
    return s.svg()


# ----------------------------------------------------------- 4. Field elevation
def field():
    K = 0.55
    s = Svg(1500, 1120, "Site elevation (seen from the east)",
            "South on the left, north on the right. Heights from your figures; panel size and crop height are "
            "assumptions.")
    gy, px = 785, 420
    X = lambda mm: px + mm * K
    Y = lambda mm: gy - mm * K
    top = SITE["pole_total"] - SITE["pole_buried"]
    boxc = top - SITE["box_below_top"]
    s.rect(30, gy, 1440, 315, "#d8c2a0", "none", 0, 0)
    s.rect(30, gy, 1440, 18, "#8a6d47", "none", 0, 0)
    s.rect(X(-125), gy, 250 * K, 500 * K, "#b9bdc4", "#6b7078", 1.5, 6)
    s.text(X(-140), gy + 150, "concrete collar", 12, "#222", "end", 700)
    s.text(X(-140), gy + 167, "about 250 dia x 500 deep", 11.5, "#222", "end")
    s.rect(X(-24), Y(top), 48 * K, SITE["pole_total"] * K, "#aeb6c2", "#5d6673", 1.5, 3)
    s.line(X(-90), gy + 215, X(90), gy + 215, "#5d6673", 5)
    s.text(X(140), gy + 219, "cross bolt through the pipe stops it turning", 11.5, "#222")
    # panel
    import math
    a = math.radians(SITE["panel_tilt"])
    half = SITE["panel_h"] / 2
    cx, cz = 0, top + 110
    x1, y1 = X(cx - half * math.cos(a)), Y(cz - half * math.sin(a))
    x2, y2 = X(cx + half * math.cos(a)), Y(cz + half * math.sin(a))
    s.line(x1, y1, x2, y2, "#16325c", 14)
    s.line(px, Y(top), px, Y(cz), "#5d6673", 6)
    s.text(x1 - 12, y1 - 4, f"10 W panel, {SITE['panel_tilt']} deg, faces south", 12.5, "#111", "end", 700)
    # VEML
    s.line(px, Y(top - 20), X(260), Y(top - 20), "#5d6673", 4)
    s.line(X(260), Y(top - 20), X(260), Y(top + 170), "#5d6673", 4)
    s.rect(X(222), Y(top + 220), 75 * K, 50 * K, "#cdefff", "#1d6fd1", 1.5, 6)
    s.text(X(310), Y(top + 195), "VEML7700: above the panel, no shade", 12.5, "#111", weight=700)
    # main box
    bh = (BOX["h"] + 10) * K
    s.rect(X(24), Y(boxc) - bh / 2, (BOX["d"] + 7) * K, bh, "#eef0f3", "#333b48", 1.8, 6)
    s.text(X(120), Y(boxc) - 45, "Main enclosure, north side,", 12.5, "#111", weight=700)
    s.text(X(120), Y(boxc) - 28, "glands underneath", 12, "#111")
    camx, camy = X(24 + BOX["d"] + 7), Y(boxc)
    reach = 420
    for ang in (-15 + 25, -15 - 25):
        r = math.radians(ang)
        s.line(camx, camy, camx + reach * math.cos(r), camy - reach * math.sin(r), "#1d6fd1", 1.4,
               'stroke-dasharray="6 5"')
    s.text(camx + 190, camy + 22, "camera view (approx.), tilted 15 deg down", 11.5, "#1d6fd1", weight=700)
    # Stevenson
    s.line(px, Y(760), X(-250), Y(760), "#5d6673", 4)
    for i in range(7):
        yy = Y(900) + i * 15
        s.e.append(f'<path d="M {X(-330)} {yy + 11} L {X(-305)} {yy} L {X(-195)} {yy} L {X(-170)} {yy + 11} Z" '
                   f'fill="#fff" stroke="#596273"/>')
    s.text(X(-345), Y(850), "Stevenson screen (BME280)", 12.5, "#111", "end", 700)
    s.text(X(-345), Y(850) + 17, "on a side arm, clear of the box", 11.5, "#111", "end")
    # crop
    ch = SITE["crop_height"]
    for i in range(36):
        x = 700 + i * 21
        s.line(x, gy, x + (i % 3 - 1) * 5, Y(ch) + (i % 4) * 14, "#7a9a3a", 2.2)
        s.e.append(f'<ellipse cx="{x + (i % 3 - 1) * 5}" cy="{Y(ch) + (i % 4) * 14}" rx="4" ry="13" fill="#c9a227"/>')
    s.line(60, Y(ch), 1460, Y(ch), "#b7791f", 1.6, 'stroke-dasharray="10 6"')
    s.text(1460, Y(ch) - 8, f"mature crop about {ch} mm: ABOVE the camera ({boxc} mm)", 13.5, "#9b4d00", "end", 700)
    # dimensions
    def vdim(x, a_mm, b_mm, label, color="#10233f"):
        s.line(x, Y(a_mm), x, Y(b_mm), color, 1.5)
        for v in (a_mm, b_mm):
            s.line(x - 8, Y(v), x + 8, Y(v), color, 1.5)
        mid = (Y(a_mm) + Y(b_mm)) / 2
        s.text(x - 10, mid, label, 12.5, color, "middle", 700, f'transform="rotate(-90 {x - 10} {mid})"', True)

    vdim(90, 0, top, f"{top} mm above ground")
    vdim(90, -SITE["pole_buried"], 0, f"{SITE['pole_buried']} buried")
    vdim(130, 0, boxc, f"box centre {boxc}")
    vdim(165, boxc, top, f"{SITE['box_below_top']}")
    # soil sensor
    sx, sd = X(SITE["sensor_offset"]), SITE["sensor_depth"]
    s.rect(sx - 15, gy, 170, 530 * K, "#c2a57c", "#7d6140", 1.4, 4, 'stroke-dasharray="6 4"')
    sy = gy + sd * K
    s.rect(sx - 75, sy - 17, 62, 34, "#222a35", "#000", 1, 5)
    for dy in (-10, 0, 10):
        s.line(sx - 75, sy + dy, sx - 112, sy + dy, "#c9ced6", 3.5)
    s.wire([(sx - 13, sy), (sx + 20, sy), (sx + 20, gy + 8), (px + 14, gy + 8), (px + 14, Y(boxc) + bh / 2)],
           "#111", sw=3)
    s.text(sx - 150, sy + 40, f"sensor at {sd} mm depth,", 13, "#111", "middle", 700)
    s.text(sx - 150, sy + 57, "prongs pushed into the undisturbed pit wall", 12, "#111", "middle")
    s.text(sx + 165, gy + 200, "access pit,", 12, "#111")
    s.text(sx + 165, gy + 216, "refill in layers,", 12, "#111")
    s.text(sx + 165, gy + 232, "water it in", 12, "#111")
    s.line(px, gy + 300, sx - 75, gy + 300, "#10233f", 1.5)
    s.text((px + sx - 75) / 2, gy + 320, "keep at least 1 m from the concrete (lime raises soil pH readings)", 13,
           "#10233f", "middle", 700)
    s.text(sx - 190, gy + 32, "cable in conduit", 11.5, "#111")

    s.rect(900, 30, 570, 128, "#fff4e5", "#d97706", 1.5)
    s.text(916, 54, "CHANGE SUGGESTED: lengthen the pole", 14, "#92400e", weight=700)
    for i, t in enumerate([
            "With 5 ft, the camera sits near 0.76 m and a full wheat crop will block it.",
            "Add a 3 ft GI extension with a socket (8 ft total, bury 2 ft).",
            "Box centre then sits about 1.5 m up, screen at a standard height,",
            "and the camera looks down over the canopy."]):
        s.text(916, 77 + i * 20, t, 12.5, "#3d2c12")
    return s.svg()


# ------------------------------------------------------------------ documents
def connections_md():
    out = ["# Point-to-point connections", "",
           "Generated from `design_data.py`. The sensor power switch and the new pin map are **untested**.",
           "Header pin numbers follow Waveshare's pinout; match the printed pin name on the board.", ""]
    for group, rows in CONNECTIONS.items():
        out += [f"## {group}", "", "| ID | From | To | Colour | Wire | Note | Done |",
                "|---|---|---|---|---|---|---|"]
        out += [f"| {i} | {a} | {b} | {c} | {w} | {n} | [ ] |" for i, a, b, c, _h, w, n in rows]
        out.append("")
    out += ["## Checks before first power-up", ""] + [f"- [ ] {c}" for c in CHECKS] + [""]
    return "\n".join(out)


CHECKS = [
    "All four cells within 0.05 V of each other before they go in any holder.",
    "Holder polarity confirmed with the meter at the connector, before it touches the solar manager.",
    "Battery and panel off the manager: its BAT minus and 5 V out minus beep on continuity. No beep: stop before wiring MAX17048 GND.",
    "Panel label read: Voc below 24 V. MPPT switch (if fitted) near the panel's Vmp, about 18 V.",
    "Power off: no short between 5 V and GND, 3V3 and GND, 12 V and GND.",
    "Power off: resistance from SDA to 3V3, and SCL to 3V3, is above 1.5 kilo-ohm.",
    "Converter on its own: no beep from its TTL GND to PE, A+ or B- (the switch relies on this isolation).",
    "Bench: IO45 high gives under 0.1 V from the IRLZ44N drain to GND with the XL6009 loaded; IO45 low switches it off.",
    "Red probe on sensor BLACK, black probe on system GND: no beep.",
    "12.0 V between XL6009 OUT+ and OUT- with the switch on, before the soil sensor is connected.",
    "Modem powered: IO45 and IO40 measured before wiring them (shared with modem lines).",
    "Antennas fitted before the modem is powered.",
    "SD card fitted. Board switches: CAM on; 4G, HUB and USB off (firmware powers the modem).",
]


def build_guide(svgs):
    tables = []
    for group, rows in CONNECTIONS.items():
        body = "".join(
            f'<tr><td><b>{i}</b></td><td>{escape(a)}</td><td>{escape(b)}</td>'
            f'<td><span class="sw" style="background:{h}"></span>{escape(c)}</td><td>{escape(w)}</td>'
            f'<td>{escape(n)}</td><td><input type="checkbox" data-k="{i}"></td></tr>'
            for i, a, b, c, h, w, n in rows)
        tables.append(f"<h3>{escape(group)}</h3><table><tr><th>ID</th><th>From</th><th>To</th><th>Colour</th>"
                      f"<th>Wire</th><th>Note</th><th>Done</th></tr>{body}</table>")
    checks = "".join(f'<li><label><input type="checkbox" data-k="c{n}"> {escape(c)}</label></li>'
                     for n, c in enumerate(CHECKS))
    sections = [("wiring", "1. Wiring diagram"), ("pinouts", "2. Pin finder"),
                ("layout", "4. Enclosure layout"), ("field", "5. Site elevation")]
    fig = {k: f'<h2 id="{k}">{t}</h2><div class="fig">{svgs[k]}</div>' for k, t in sections}
    return f"""<!doctype html><html lang="en"><head><meta charset="utf-8"><title>AGRINODE build guide</title>
<meta name="viewport" content="width=device-width, initial-scale=1"><style>
body{{font-family:{FONT};margin:0;background:#eef1f5;color:#1c2736}}
main{{max-width:1500px;margin:auto;padding:16px}}
nav{{position:sticky;top:0;background:#10233f;padding:10px 16px;z-index:2}}
nav a{{color:#fff;margin-right:18px;text-decoration:none;font-weight:600}}
.fig{{background:#fff;border-radius:10px;overflow:auto;box-shadow:0 1px 4px #0002}}
.fig svg{{width:100%;height:auto;min-width:900px}}
table{{border-collapse:collapse;width:100%;background:#fff;font-size:13px}}
td,th{{border:1px solid #d6dce5;padding:6px 8px;text-align:left}}th{{background:#e8edf4}}
.sw{{display:inline-block;width:14px;height:10px;border:1px solid #333;margin-right:6px;border-radius:2px}}
li{{margin:6px 0}}@media print{{nav{{display:none}}.fig svg{{min-width:0}}h2{{page-break-before:always}}}}
</style></head><body>
<nav><a href="#wiring">Wiring</a><a href="#pinouts">Pins</a><a href="#table">Connections</a><a href="#layout">Layout</a>
<a href="#field">Site</a><a href="#checks">Checks</a><a href="agrinode-3d.html">Open 3D view</a></nav><main>
<h1>AGRINODE build guide</h1><p>Draft for assembly, 4 December 2026. Tick boxes are remembered in this browser.</p>
{fig["wiring"]}{fig["pinouts"]}<h2 id="table">3. Point-to-point connections</h2>{"".join(tables)}
{fig["layout"]}{fig["field"]}<h2 id="checks">6. Checks before first power-up</h2><ul>{checks}</ul>
</main><script>
document.querySelectorAll('input[data-k]').forEach(b=>{{const k='agrinode-'+b.dataset.k;
b.checked=localStorage.getItem(k)==='1';b.onchange=()=>localStorage.setItem(k,b.checked?'1':'0');}});
</script></body></html>"""


def main():
    svgs = {"wiring": wiring(), "pinouts": pinouts(), "layout": layout(), "field": field()}
    for name, text in svgs.items():
        (OUT / f"{name}.svg").write_text(text, encoding="utf-8")
    (OUT / "connections.md").write_text(connections_md(), encoding="utf-8")
    (OUT / "build-guide.html").write_text(build_guide(svgs), encoding="utf-8")
    template = OUT / "3d_template.html"
    if template.exists():
        data = {"box": BOX, "site": SITE, "parts": PARTS, "glands": GLANDS,
                "conns": [dict(id=r[0], a=r[1], b=r[2], group=g) for g, rows in CONNECTIONS.items() for r in rows]}
        (OUT / "agrinode-3d.html").write_text(
            template.read_text(encoding="utf-8").replace("/*__DATA__*/null", json.dumps(data)), encoding="utf-8")
    print("built:", ", ".join(sorted(p.name for p in OUT.iterdir() if p.suffix in (".svg", ".html", ".md"))))


if __name__ == "__main__":
    main()
