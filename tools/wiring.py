#!/usr/bin/env python3
"""Draws docs/wiring.pdf: the wiring diagrams, in black and white on A4. Needs reportlab.

Usage: python3 tools/wiring.py
"""
import pathlib

import reportlab
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas

FONTS = pathlib.Path(reportlab.__file__).parent / "fonts"
pdfmetrics.registerFont(TTFont("Text", str(FONTS / "Vera.ttf")))
pdfmetrics.registerFont(TTFont("Bold", str(FONTS / "VeraBd.ttf")))
OUT = pathlib.Path(__file__).resolve().parents[1] / "docs/wiring.pdf"
c = canvas.Canvas(str(OUT), pagesize=(297 * mm, 210 * mm), invariant=1)
c.setTitle("DieselHeaterRemote wiring")
PAGES = 4
THIN, THICK = 0.35, 1.3


def text(x, y, s, size=8, bold=False, align="l"):
    c.setFont("Bold" if bold else "Text", size)
    draw = {"l": c.drawString, "r": c.drawRightString, "c": c.drawCentredString}[align]
    draw(x * mm, y * mm - size * 0.35, s)


def wire(*points, width=THIN):
    c.setLineWidth(width * mm)
    c.setLineJoin(1)
    p = c.beginPath()
    p.moveTo(points[0][0] * mm, points[0][1] * mm)
    for x, y in points[1:]:
        p.lineTo(x * mm, y * mm)
    c.drawPath(p)


def dot(x, y, r=0.9):
    c.circle(x * mm, y * mm, r * mm, fill=1, stroke=0)


def box(x, y, w, h, width=0.5, fill=1):
    c.setLineWidth(width * mm)
    c.setFillGray(1)
    c.rect(x * mm, y * mm, w * mm, h * mm, fill=fill)
    c.setFillGray(0)


def tag(x, y, s, side):
    """A net label at the end of a wire. Black for 3.3 V, white for GND."""
    w = 11
    left = x if side == "right" else x - w
    c.setLineWidth(0.3 * mm)
    c.setFillGray(0 if s != "GND" else 1)
    c.rect(left * mm, (y - 2.2) * mm, w * mm, 4.4 * mm, fill=1)
    c.setFillGray(1 if s != "GND" else 0)
    text(left + w / 2, y, s, 7, True, "c")
    c.setFillGray(0)


def stub(x, y, s, side):
    d = 5 if side == "right" else -5
    wire((x, y), (x + d, y))
    tag(x + d, y, s, side)


def unused(x, y, side):
    d = 3 if side == "right" else -3
    wire((x, y), (x + d, y))
    wire((x + d - 1, y - 1), (x + d + 1, y + 1))
    wire((x + d - 1, y + 1), (x + d + 1, y - 1))


def pin(x, y, s, side):
    """A pin on the edge of a box. side is the side of the box it sits on."""
    dot(x, y, 0.6)
    text(x + (2 if side == "left" else -2), y, s, 7.5, False, "l" if side == "left" else "r")


def resistor_v(x, y, s, side="right"):
    c.setFillGray(1)
    c.setLineWidth(0.4 * mm)
    c.rect((x - 1.5) * mm, (y - 4.5) * mm, 3 * mm, 9 * mm, fill=1)
    c.setFillGray(0)
    text(x + (3 if side == "right" else -3), y, s, 7.5, True, "l" if side == "right" else "r")


def fuse(x, y, vertical):
    w, h = (3, 9) if vertical else (12, 4.5)
    c.setFillGray(1)
    c.setLineWidth(0.4 * mm)
    c.rect((x - w / 2) * mm, (y - h / 2) * mm, w * mm, h * mm, fill=1)
    c.setFillGray(0)
    wire(*([(x, y - h / 2), (x, y + h / 2)] if vertical else [(x - w / 2, y), (x + w / 2, y)]))


def switch(x1, x2, y):
    dot(x1, y)
    dot(x2, y)
    wire((x1, y), (x2 - 1, y + 4), width=0.5)


def button(x, y, s):
    """A push button from x to x + 12, then GND."""
    wire((x, y), (x + 2, y))
    dot(x + 2, y)
    dot(x + 10, y)
    wire((x + 2, y + 2), (x + 10, y + 2), width=0.5)
    wire((x + 6, y + 2), (x + 6, y + 4), width=0.5)
    text(x + 8, y + 4, s, 7.5, True)
    wire((x + 10, y), (x + 13, y))
    tag(x + 13, y, "GND", "right")


def notes(x, y, title, lines, step=4.6):
    text(x, y, title, 8.5, True)
    for i, line in enumerate(lines):
        text(x, y - 5.5 - i * step, line, 7.2)


def page(n, title, sub):
    text(12, 200, title, 15, True)
    text(12, 193, sub, 8)
    text(285, 200, f"DieselHeaterRemote  {n}/{PAGES}", 8, False, "r")
    wire((12, 189), (285, 189), width=0.3)


LEGEND = "A dot joins wires. Lines that cross without a dot are not connected. All GND labels are joined, and so are all 3.3 V labels."
ROW = [142 - 9 * i for i in range(8)]


def esp32(left_used, right_used):
    """ESP32-C3 SuperMini seen from above with USB up. Returns the pins' heights."""
    box(128, 70, 40, 82, 0.7)
    box(142, 149, 12, 7, 0.5)
    text(148, 152.5, "USB", 6.5, False, "c")
    text(148, 113, "ESP32-C3", 9, True, "c")
    text(148, 108, "SuperMini", 7.5, False, "c")
    y = {}
    for row, name in zip(ROW, ["5", "6", "7", "8", "9", "10", "20", "21"]):
        pin(128, row, name, "left")
        y[name] = row
        if name not in left_used:
            unused(128, row, "left")
    for row, name in zip(ROW, ["5V", "GND", "3.3", "4", "3", "2", "1", "0"]):
        pin(168, row, name, "right")
        y[name] = row
        if name not in right_used:
            unused(168, row, "right")
    stub(168, y["GND"], "GND", "right")
    stub(168, y["3.3"], "3.3 V", "right")
    return y


def cc1101():
    box(22, 72, 50, 80)
    text(27, 147, "CC1101", 9, True)
    text(27, 142, "E07-M1101D", 7)
    text(27, 137.5, "radio", 7)
    for y, s in zip(ROW, ["7  MISO", "6  MOSI", "4  CSN", "2  VCC", "1  GND", "3  GDO0", "5  SCK", "8  GDO2"]):
        pin(72, y, s, "right")
    stub(72, 115, "3.3 V", "right")
    stub(72, 106, "GND", "right")
    unused(72, 79, "right")
    for y in (142, 133, 124, 97):
        wire((72, y), (128, y))
    # Antenna
    wire((30, 152), (30, 165), width=0.5)
    wire((30, 160), (26, 165), width=0.5)
    wire((30, 160), (34, 165), width=0.5)
    text(37, 161, "Antenna. Always on", 7)
    text(37, 157, "before power.", 7)


# 1. The heater unit's electronics
page(1, "Heater unit: electronics", LEGEND)
y = esp32({"5", "6", "7", "10", "21"}, {"5V", "GND", "3.3", "4", "3", "1", "0"})
cc1101()
wire((168, 142), (176, 142))
text(178, 142, "5 V from page 2", 7.5, True)
# MISO is shared, above the ESP32
dot(112, 142)
wire((112, 142), (112, 172), (215, 172), (215, 142), (225, 142))
text(160, 174.5, "GPIO 5, shared by CC1101 and MAX6675", 7, False, "c")
# SCK is shared, below the ESP32
wire((168, 115), (225, 115))
dot(184, 115)
wire((184, 115), (184, 60), (100, 60), (100, 88), (72, 88))
text(148, 62.5, "GPIO 4, shared by CC1101 and MAX6675", 7, False, "c")
wire((168, 106), (225, 106))
wire((168, 88), (225, 88))
wire((168, 79), (225, 79))
box(225, 100, 55, 51)
text(277, 146, "MAX6675", 9, True, "r")
text(277, 141, "exhaust", 7, False, "r")
for yy, s in ((142, "SO"), (133, "VCC"), (124, "GND"), (115, "SCK"), (106, "CS")):
    pin(225, yy, s, "left")
stub(225, 133, "3.3 V", "left")
stub(225, 124, "GND", "left")
for x, s in ((246, "+"), (258, "-")):
    dot(x, 151, 0.6)
    wire((x, 151), (x, 163), (252, 170))
    text(x + 1.5, 155, s, 10, True)
dot(252, 170, 1.3)
text(252, 175, "Type K thermocouple", 7.5, True, "c")
box(225, 16, 55, 79)
text(277, 90, "INA226", 9, True, "r")
text(277, 85, "current and voltage", 7, False, "r")
text(277, 80.5, "R100 removed", 7, True, "r")
for yy, s in ((88, "SCL"), (79, "SDA"), (70, "VCC"), (61, "GND"), (50, "IN+"), (41, "IN-"), (32, "VBS"), (23, "ALE")):
    pin(225, yy, s, "left")
stub(225, 70, "3.3 V", "left")
stub(225, 61, "GND", "left")
for yy in (50, 41, 32):
    wire((225, yy), (217, yy))
    text(215, yy, "to page 2", 7.5, True, "r")
unused(225, 23, "left")
box(22, 20, 50, 32)
text(27, 47, "DS18B20", 9, True)
text(27, 42, "air", 7)
for yy, s in ((43, "DATA"), (35, "VDD"), (27, "GND")):
    pin(72, yy, s, "right")
stub(72, 35, "3.3 V", "right")
stub(72, 27, "GND", "right")
wire((128, 79), (112, 79), (112, 43), (72, 43))
dot(89, 43)
wire((89, 43), (89, 66))
resistor_v(89, 55, "4.7 k\u03a9", "left")
tag(94.5, 68, "3.3 V", "left")
notes(118, 48, "Notes", [
    "The ESP32 is seen from above with USB up.",
    "Compare with the markings on your board.",
    "A cross means not connected.",
    "ALE on the INA226 must never get 12 V.",
    "4.1 k\u03a9 (two 8.2 k\u03a9 in parallel) also works.",
    "GPIO 20 is free. It is kept for the data line.",
])
c.showPage()

# 2. 12 V and the current measurement
page(2, "Heater unit: 12 V and current measurement",
     "Thick lines carry the heater's full current. A dot joins wires. Lines that cross without a dot are not connected.")
box(18, 125, 32, 55, 0.7)
text(34, 155, "12 V", 10, True, "c")
text(34, 149, "battery", 9, True, "c")
box(238, 125, 40, 55, 0.7)
text(258, 156, "Diesel", 10, True, "c")
text(258, 150, "heater", 10, True, "c")
wire((50, 172), (238, 172), width=THICK)
wire((50, 145), (238, 145), width=THICK)
text(144, 176, "Negative", 7.5, False, "c")
for x, side in ((50, "right"), (238, "left")):
    pin(x, 172, "-", side)
    pin(x, 145, "+", side)
fuse(74, 145, False)
text(74, 151, "Heater's own fuse", 7.5, True, "c")
text(74, 138.5, "keep it", 7, False, "c")
# The shunt
box(115, 139, 56, 12, 0.7)
text(143, 145, "Shunt 50 A / 75 mV", 7.5, True, "c")
text(143, 155, "In the positive wire", 7, False, "c")
for x in (119, 167):
    c.setLineWidth(0.5 * mm)
    c.circle(x * mm, 145 * mm, 2.4 * mm, fill=0)
    wire((x - 1.6, 145), (x + 1.6, 145), width=0.5)
for x in (128, 158):
    dot(x, 139, 1.2)
text(126, 134.5, "small screw", 6.5, False, "r")
text(126, 131.5, "battery side", 6.5, False, "r")
text(182, 134.5, "small screw, heater side", 6.5, False)
wire((128, 139), (128, 82), (215, 82))
wire((158, 139), (158, 91), (215, 91))
dot(158, 134.5)
wire((158, 134.5), (178, 134.5), (178, 100), (215, 100))
for x in (128, 158, 178):
    fuse(x, 117, True)
    text(x + 3, 117, "1 A", 7.5, True)
text(124, 106, "Fuses close to the shunt.", 7, False, "r")
text(124, 102, "Keep the thin wires short", 7, False, "r")
text(124, 98, "and twist them together.", 7, False, "r")
box(215, 72, 62, 36)
text(274, 103, "INA226", 9, True, "r")
text(274, 97, "R100 removed", 7, True, "r")
text(274, 91, "ALE: not connected", 7, False, "r")
text(274, 78, "VCC, GND, SDA, SCL: page 1", 6.5, False, "r")
for yy, s in ((100, "VBS"), (91, "IN-"), (82, "IN+")):
    pin(215, yy, s, "left")
# The electronics' supply
wire((42, 125), (42, 57), (72, 57))
wire((26, 125), (26, 40), (72, 40))
text(42, 128, "+", 9, True, "c")
text(26, 128, "-", 9, True, "c")
fuse(42, 108, True)
text(45, 108, "1 A", 7.5, True)
text(45, 104, "close to the battery", 6.5)
box(72, 30, 46, 36)
text(95, 51, "DC/DC", 9, True, "c")
text(95, 46, "set to 5.0 V", 7.5, True, "c")
pin(72, 57, "IN+", "left")
pin(72, 40, "IN-", "left")
pin(118, 57, "OUT+", "right")
pin(118, 40, "OUT-", "right")
wire((118, 57), (132, 57))
switch(132, 144, 57)
wire((144, 57), (162, 57))
wire((118, 40), (162, 40))
text(138, 65, "Switch", 7.5, True, "c")
box(162, 30, 36, 36, 0.7)
text(188, 50.5, "ESP32", 9, True, "c")
text(188, 45.5, "page 1", 7, False, "c")
pin(162, 57, "5V", "left")
pin(162, 40, "GND", "left")
notes(206, 62, "Important", [
    "Never USB and DC/DC at the same time.",
    "Switch off before you plug in USB.",
    "",
    "Measure 5.0 V before the ESP32 is connected.",
    "",
    "OUT- must be joined to IN- inside the DC/DC.",
    "Measure without power: about 0 \u03a9.",
    "The current reads wrong without shared ground.",
])
text(12, 20, "Work on the 12 V side only when the heater is off and has cooled down, with the battery's negative cable disconnected.", 8, True)
text(12, 14, "Never cut the heater's 12 V while it runs or cools down. The thick cable must be at least as thick as the heater's own positive wire.", 7.5)
c.showPage()

# 3. The remote
page(3, "Remote", LEGEND)
y = esp32({"5", "6", "7", "9", "10", "20", "21"}, {"5V", "GND", "3.3", "4", "3", "1", "0"})
cc1101()
wire((168, 115), (175, 115), (175, 60), (100, 60), (100, 88), (72, 88))
text(150, 62.5, "GPIO 4 to SCK", 7, False, "c")
box(22, 12, 50, 42)
text(27, 49, "OLED", 9, True)
text(27, 44, "SSD1306 0.96\"", 7)
for yy, s in ((43, "SDA"), (35, "SCL"), (27, "VCC"), (19, "GND")):
    pin(72, yy, s, "right")
stub(72, 27, "3.3 V", "right")
stub(72, 19, "GND", "right")
wire((128, 88), (108, 88), (108, 43), (72, 43))
wire((128, 79), (114, 79), (114, 35), (72, 35))
wire((128, 106), (121, 106), (121, 46), (128, 46))
button(128, 46, "Down")
wire((168, 88), (182, 88))
button(182, 88, "OK")
wire((168, 79), (179, 79), (179, 70), (182, 70))
button(182, 70, "Up")
# Battery
wire((168, 142), (223, 142))
switch(223, 235, 142)
wire((235, 142), (243, 142))
text(229, 150, "Switch", 7.5, True, "c")
box(243, 117, 40, 40)
text(280, 152, "Charging module", 8, True, "r")
text(280, 147, "with protection", 7, False, "r")
pin(243, 142, "OUT+", "left")
pin(243, 133, "OUT-", "left")
stub(243, 133, "GND", "left")
for x, s in ((254, "B+"), (272, "B-")):
    dot(x, 117, 0.6)
    text(x, 120.5, s, 7.5, False, "c")
    wire((x, 117), (x, 106))
box(248, 94, 30, 12, 0.7)
text(263, 100, "18650", 9, True, "c")
text(250, 100, "+", 9, True)
text(276, 100, "-", 9, True, "r")
dot(214, 142)
wire((214, 142), (214, 92))
dot(214, 106)
wire((168, 106), (214, 106))
resistor_v(214, 124, "100 k\u03a9", "left")
resistor_v(214, 98, "100 k\u03a9")
tag(219.5, 90, "GND", "left")
text(170, 159, "Battery voltage goes straight to the 5V pin.", 7)
notes(186, 56, "Important", [
    "Never USB in the ESP32 while the switch is on. USB could push 5 V",
    "into the battery. Charge only through the charging module's own port.",
    "The switch can be on while charging, but off is best.",
    "Check that OUT+ and OUT- give 3.0-4.2 V before the ESP32 is connected.",
    "Check the battery's polarity twice. Never solder on the cell itself.",
    "Do not hold Down while the remote starts.",
    "The two 100 k\u03a9 resistors should be about equal.",
    "The ESP32 is seen from above with USB up. Compare with your board.",
])
c.showPage()

# 4. Connection list
page(4, "Connection list", "Tick each wire when it is soldered and checked with the multimeter.")


def column(x, y, title, rows, split=40, step=5.6):
    text(x, y, title, 9, True)
    y -= 6.5
    for row in rows:
        c.setLineWidth(0.3 * mm)
        c.rect(x * mm, (y - 1.5) * mm, 3 * mm, 3 * mm)
        if isinstance(row, str):
            text(x + 5, y, row, 7.5)
        else:
            text(x + 5, y, row[0], 7.5)
            text(x + 5 + split, y, row[1], 7.5)
        y -= step
    return y - 3


y4 = column(12, 183, "Heater unit: electronics", [
    ("CC1101 1 GND", "GND"), ("CC1101 2 VCC", "3.3 V"), ("CC1101 3 GDO0", "GPIO 10"), ("CC1101 4 CSN", "GPIO 7"),
    ("CC1101 5 SCK", "GPIO 4"), ("CC1101 6 MOSI", "GPIO 6"), ("CC1101 7 MISO", "GPIO 5"),
    ("MAX6675 VCC", "3.3 V"), ("MAX6675 GND", "GND"), ("MAX6675 SCK", "GPIO 4"), ("MAX6675 SO", "GPIO 5"),
    ("MAX6675 CS", "GPIO 3"), ("INA226 VCC", "3.3 V"), ("INA226 GND", "GND"), ("INA226 SDA", "GPIO 0"),
    ("INA226 SCL", "GPIO 1"), ("DS18B20 VDD", "3.3 V"), ("DS18B20 GND", "GND"), ("DS18B20 DATA", "GPIO 21"),
    ("4.7 k\u03a9 resistor", "DATA to 3.3 V")])
y4 = column(105, 183, "Heater unit: 12 V", [
    ("Heater's own fuse", "Shunt, large screw 1"), ("Shunt, large screw 2", "Heater +"),
    ("Small screw, battery side", "1 A fuse, IN+"), ("Small screw, heater side", "1 A fuse, IN-"),
    ("Small screw, heater side", "1 A fuse, VBS"), ("Battery +", "1 A fuse, DC/DC IN+"),
    ("Battery -", "DC/DC IN-"), ("DC/DC OUT+", "Switch, 5V pin"), ("DC/DC OUT-", "GND")], 43)
column(105, y4, "Remote: battery", [
    ("18650 +", "B+"), ("18650 -", "B-"), ("OUT+", "Switch, 5V pin"), ("OUT-", "GND"),
    ("100 k\u03a9", "Switched + to GPIO 3"), ("100 k\u03a9", "GPIO 3 to GND")], 43)
y4 = column(205, 183, "Remote: electronics", [
    ("CC1101", "As on the heater unit"), ("OLED VCC", "3.3 V"), ("OLED GND", "GND"), ("OLED SDA", "GPIO 20"),
    ("OLED SCL", "GPIO 21"), ("Up button", "GPIO 0 and GND"), ("OK button", "GPIO 1 and GND"),
    ("Down button", "GPIO 9 and GND")], 30)
column(205, y4, "Before power is turned on", [
    "No beep between 3.3 V and GND", "No beep between 5V and GND", "DC/DC gives 5.0 V without the ESP32",
    "R100 is removed from the INA226", "ALE has no wire", "Antennas are screwed on",
    "All 1 A fuses are in place", "USB and the DC/DC are not used together",
    "The heater is off and has cooled down"])
text(12, 17, "Made for a Jula 034003 (TSD-Y2) heater. Hobby project, at your own risk. Read the safety section in the README first.", 7.5, True)
c.save()
print(OUT)
