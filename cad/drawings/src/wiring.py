"""Sheets 6 to 12: wiring diagram, board circuit, connectors, wire list, wire routes."""
import json

import numpy as np

import symbols as y_
from common import BUILD, P, names, parts
from cables import SAMPLES, Cables, bundle
from hlr import BOTTOM, TOP, Scene, crop, view
from sheet import H, HAIR, M, MED, THIN, W
from symbols import antenna, battery, cap, coil, diode, dot, flag, ground, mosfet, pinconn, resistor, switch, tagno, tvs, wire

FP = json.load(open(BUILD / "footprints.json"))


def wiring(st):
    s = st.sheet("WIRING DIAGRAM", "NONE", wide=True)
    B0, B1 = 92, 134                                       # board edges
    s.shift(0, -49)
    s.rect(B0, 101.5, B1 - B0, 149, 0.45, dash=(7, 1.5, 1.5, 1.5))
    s.text(113, 172, "A1", 3.2, "c"), s.text(113, 167, "BOARD", 2.3, "c"), s.text(113, 163.2, "SHEET 7", 1.9, "c")
    # ---- battery and switch ----
    wire(s, B0 - 3, 240, 28, 240, w=.5), wire(s, B0 - 3, 226, 28, 226, w=.5), switch(s, 28, 240, 226)
    s.rect(17, 222, 20, 22, THIN, dash=(2, 1)), s.text(17, 246, "S1  POWER SWITCH", 2.5), s.text(17, 217.6, "FINGERTECH MINI", 1.9)
    wire(s, B0 - 3, 205, 28, 205, w=.5), wire(s, B0 - 3, 191, 28, 191, w=.5), battery(s, 28, 205, 191)
    s.rect(17, 186, 20, 24, THIN, dash=(2, 1)), s.text(17, 212, "BT1  BATTERY", 2.5), s.text(34, 201.6, "+", 2.4, "c")
    s.lines(17, 182, ["3S LiHV 380 mAh", "BALANCE LEAD IS FOR CHARGING ONLY"], 1.9)
    for n, y, t in ((4, 240, "20 AWG"), (3, 226, "20 AWG"), (1, 205, "RED"), (2, 191, "BLK")):
        tagno(s, 45, y, n), s.text(49.5, y + 1.3, t, 1.9)
    s.text(66, 232, "TWISTED", 1.9, "c")
    # ---- heading LEDs, side by side between two rails ----
    wire(s, B0 - 3, 142, 31, 142, 31, 137), wire(s, B0 - 3, 128, 75, 128, 75, 112, 31, 112, 31, 115)
    wire(s, 59, 142, 59, 137), wire(s, 59, 112, 59, 115), dot(s, 59, 142), dot(s, 59, 112)
    for x, t in ((59, "E1  TOP LED"), (31, "E2  BOTTOM LED")):
        resistor(s, x, 138, x, 127), diode(s, x, 127, x, 115, led=True)
        s.rect(x - 5, 115.4, 13, 23.2, THIN, dash=(2, 1)), s.text(x + 1.5, 107.4, t, 2.2, "c")
    tagno(s, 81, 142, 15), tagno(s, 81, 128, 16), s.text(62, 143.3, "26-28 AWG", 1.9)
    # ---- the same on the other side: ESC, motors, receiver, USB. Drawn with the board edge at x 292 ----
    s.shift(B1 - 292)
    s.rect(338, 160, 38, 90, MED), s.text(357, 208, "A2", 3.2, "c"), s.text(357, 203, "DUAL ESC", 2.3, "c"), s.text(357, 199.4, "REPEAT AM32", 1.9, "c")
    for t, y in (("BAT +", 240), ("BAT \u2013", 226), ("5V", 208), ("GND", 196), ("CH1", 187), ("CH2", 178)):
        s.text(339.6, y - .95, t, 1.9), s.circle(338, y, .9, LW_, 1)
    wire(s, 292, 240, 337, 240, w=.5), wire(s, 292, 226, 337, 226, w=.5)
    s.line(330, 208, 337, 208, w=LW_), s.line(328.6, 206.6, 331.4, 209.4, w=MED), s.line(328.6, 209.4, 331.4, 206.6, w=MED), s.text(327, 207, "N.C.", 1.9, "r")
    for y in (196, 187, 178):
        wire(s, 295, y, 337, y)
    wire(s, 295, 169, 333, 169, 333, 196), dot(s, 333, 196)
    for n, y, t in ((5, 240, "20 AWG RED"), (6, 226, "20 AWG BLK"), (7, 196, "28 AWG BLK"), (8, 187, "28 AWG WHT"), (9, 178, "28 AWG YEL"), (10, 169, "28 AWG BLK")):
        tagno(s, 303, y, n), s.text(306.5, y + 1.2, t, 1.9)
    for y0, m, t, k in ((238, "M1", "W MOTOR", 17), (190, "M2", "E MOTOR", 20)):
        s.circle(408, y0, 9.5, MED, 1), s.text(408, y0 + .6, m, 3, "c"), s.text(408, y0 - 3.6, "3-PH", 1.9, "c"), s.text(408, y0 - 14, t, 2.2, "c")
        for i, dy in enumerate((8, 0, -8)):
            y = y0 + dy
            e = 408 - (9.5 ** 2 - (dy * .72) ** 2) ** .5
            s.circle(376, y, .9, LW_, 1), wire(s, 377, y, 387, y), wire(s, 391.4, y, 396.5, y, e, y0 + dy * .72)
            s.poly([(387, y + 1.5), (388.6, y), (387, y - 1.5)], LW_), s.poly([(388.9, y + 1.5), (390.5, y), (388.9, y - 1.5)], LW_), wire(s, 390.5, y, 391.4, y)
            s.text(374.6, y - .95, "ABC"[i], 1.9, "r"), tagno(s, 381.6, y, k + i)
    s.text(389, 250.4, "2 mm BULLETS", 1.8, "c")
    # ---- receiver and USB ----
    wire(s, 292, 107, 336, 107, w=.5)
    s.rect(338, 116, 38, 41, MED), s.text(360, 137, "A3", 3.2, "c"), s.text(360, 132, "RECEIVER", 2.3, "c"), s.text(360, 128.4, "ELRS LITE", 1.9, "c")
    for t, y, n, c in (("GND", 150, 11, ""), ("5V", 141, 12, ""), ("TX", 132, 13, ""), ("RX", 123, 14, "")):
        s.text(339.6, y - .95, t, 1.9), s.circle(338, y, .9, LW_, 1), wire(s, 295, y, 337, y), tagno(s, 303, y, n), s.text(306.5, y + 1.2, "28 AWG", 1.9)
    wire(s, 376, 145, 388, 145), antenna(s, 388, 145), s.text(393, 149, "2.4 GHz", 1.9)
    s.rect(336, 102, 40, 10, MED), s.text(356, 105.9, "USB-C EXTENSION", 2.1, "c"), tagno(s, 319, 107, 23)
    s.shift(292 - B1)
    # ---- connectors, over the ends of the wires ----
    pinconn(s, B0, (240, 226), "12", "J7", "P7", -1, kind="XT30")
    pinconn(s, B0, (205, 191), "21", "J6", "P6", -1, kind="XT30")
    pinconn(s, B0, (142, 128), "12", "J2", "P2", -1, kind="JST-GH")
    pinconn(s, B1, (240, 226), "12", "J1", "", 1)
    s.rect(B1 + .2, 221, 6.4, 23, 0, fill=1), s.line(B1, 222.4, B1, 243.6, w=MED), wire(s, B1, 240, B1 + 7, 240, w=.5), wire(s, B1, 226, B1 + 7, 226, w=.5)
    s.text(B1 - 1, 217.6, "SOLDER PADS", 1.8, "c", halo=True)
    pinconn(s, B1, (196, 187, 178, 169), "1234", "J4", "P4", 1, kind="JST-GH"), pinconn(s, B1, (150, 141, 132, 123), "1234", "J5", "P5", 1, kind="JST-GH")
    s.rect(B1 - 6, 103.6, 6, 6.8, MED, 1), s.text(B1 - 7.5, 106, "XIAO USB-C", 1.8, "r")
    for x, a, L in ((B0 + 7.5, "l", ((240, "VBUS"), (226, "VBAT_RAW"), (205, "VBAT_RAW"), (191, "GND"), (142, "VBUS"), (128, "HEAD_SW"))),
                    (B1 - 7.5, "r", ((240, "VBUS"), (226, "GND"), (196, "GND"), (187, "DSHOT1"), (178, "DSHOT2"), (169, "GND"), (150, "GND"), (141, "5V"), (132, "CRSF_RX"), (123, "CRSF_TX")))):
        for y, n in L:
            s.text(x, y - .9, n, 1.8, a)
    N = ["J7 HAS NO GROUND PIN. NEVER PLUG THE BATTERY INTO IT.", "LEAVE THE ESC 5V PAD EMPTY. THE BOARD MAKES ITS OWN 5 V.", "RECEIVER TX GOES TO J5-3 AND RX TO J5-4. GO BY THE NAMES ON THE RECEIVER.",
         "CH1 IS THE W MOTOR, CH2 THE E MOTOR.", "IF A MOTOR TURNS THE WRONG WAY, SWAP ANY TWO OF ITS WIRES.", "CIRCLED NUMBERS ARE WIRES, LISTED ON SHEET 9."]
    s.notes(14, 99.5, 118, N[:3], h=2.0), s.notes(140, 94.9, 122, N[3:], head=None, h=2.0, start=4)


def board(st):
    s = st.sheet("BOARD CIRCUIT", "NONE")
    s.shift(-88, -22)
    X0, X1, Y0, Y1 = 100, 292, 60, 256
    s.rect(X0, Y0, X1 - X0, Y1 - Y0, 0.45, dash=(7, 1.5, 1.5, 1.5))
    s.text(X0 + 3, Y1 - 5, "A1  BOARD, REV 2", 2.8)
    wire(s, 103, 205, 114, 205, 114, 226, 103, 226, w=.5), s.text(118.4, 209, "VBAT_RAW", 1.9, rot=90)
    wire(s, 103, 191, 112, 191), ground(s, 112, 191)
    # ---- VBUS and what hangs on it ----
    wire(s, 103, 240, 289, 240, w=.5), s.text(120, 241.6, "VBUS, 9 TO 13.05 V", 1.9)
    x = 130
    dot(s, x, 240), cap(s, x, 240, 224, True), ground(s, x, 224), s.lines(x + 3.6, 233.6, ["C21", "47\u00b5F"], 1.9)
    x = 146
    dot(s, x, 240), tvs(s, x, 240, 224), ground(s, x, 224), s.lines(x + 3.2, 233.6, ["D2", "SMAJ15CA"], 1.9)
    x = 168
    dot(s, x, 240), resistor(s, x, 240, x, 225), s.lines(x + 2.4, 234, ["R9", "120k"], 1.9)
    dot(s, x, 225), resistor(s, x, 225, x, 210), ground(s, x, 210), s.text(x - 2.4, 217.6, "R10", 1.9, "r"), s.text(x - 2.4, 214.2, "33.2k", 1.9, "r")
    wire(s, x, 225, 176, 225, 176, 221), cap(s, 176, 221, 211), ground(s, 176, 211), s.lines(179.4, 216.6, ["C12", "0.1\u00b5F"], 1.9)
    flag(s, x, 225, "VBAT_SNS", "l"), dot(s, x, 225)
    dot(s, 188, 240), wire(s, 188, 240, 188, 226, 193, 226)
    s.rect(193, 214, 24, 17, MED), s.text(205, 224.6, "U2", 2.5, "c"), s.text(205, 220.6, "AP63301", 1.9, "c"), s.text(205, 217.2, "5 V BUCK", 1.9, "c")
    ground(s, 205, 214)
    wire(s, 217, 222.5, 219, 222.5), coil(s, 219, 227, 222.5), wire(s, 227, 222.5, 256, 222.5), s.text(223, 225.6, "L1", 1.9, "c"), s.text(223, 218.6, "5.6\u00b5H", 1.9, "c")
    s.text(244.5, 224, "5V", 1.9)
    dot(s, 242, 222.5), cap(s, 242, 222.5, 212), ground(s, 242, 212), s.lines(245.6, 217.6, ["C4 C5", "2 \u00d7 22\u00b5F"], 1.9)
    dot(s, 232, 222.5), diode(s, 232, 222.5, 232, 197, schottky=True), s.lines(224.6, 212.4, ["D7"], 1.9)
    # ---- U1 ----
    U = (192, 98, 46, 99)
    s.rect(*U, MED, fill=1), s.text(215, 157, "U1", 3.2, "c"), s.text(215, 152, "XIAO RP2350", 2.3, "c")
    s.text(232, 193, "5V", 1.9, "c"), s.text(204, 193, "3V3", 1.9, "c")
    wire(s, 204, 197, 204, 203), flag(s, 204, 203, "3V3", "l"), wire(s, 200, 98, 200, 95), ground(s, 200, 95), s.text(200, 100, "GND", 1.9, "c")
    for t, y in (("D4", 187), ("D5", 178), ("D7 RX", 132), ("D6 TX", 123), ("USB-C", 107)):
        s.text(236.6, y - .95, t, 1.9, "r")
    for t, y in (("D0", 187), ("D2", 174), ("D3", 167), ("D10", 138), ("D8", 131), ("D9", 124)):
        s.text(193.4, y - .95, t, 1.9)
    wire(s, 192, 187, 188, 187), flag(s, 188, 187, "VBAT_SNS", "l")
    # ---- ESC and receiver connectors ----
    for y, r, t in ((187, "R12  33", "DSHOT1"), (178, "R13  33", "DSHOT2")):
        wire(s, 238, y, 264, y), resistor(s, 264, y, 274, y), wire(s, 274, y, 289, y), s.text(269, y + 2, r, 1.9, "c"), s.text(240, y + 1.2, t, 1.9)
    for y in (226, 196, 169, 150):
        wire(s, 289, y, 284, y), ground(s, 284, y, "l")
    wire(s, 256, 222.5, 260, 222.5, 260, 141, 289, 141)
    wire(s, 238, 132, 289, 132), wire(s, 238, 123, 289, 123), s.text(262, 133.2, "CRSF_RX", 1.9), s.text(262, 124.2, "CRSF_TX", 1.9), s.text(262, 142.2, "5V", 1.9)
    # ---- latch and sensors ----
    s.rect(150, 147, 24, 33, MED), s.text(150, 182, "U11  74HC595, CS LATCH", 1.9)
    wire(s, 192, 174, 174, 174), wire(s, 192, 167, 174, 167), s.text(176, 175, "SEL_OE_N", 1.7), s.text(176, 168, "SEL_LAT", 1.7)
    MO, SC, MI = 138, 131, 124
    wire(s, 188.5, MO, 188.5, 160, 174, 160), dot(s, 188.5, MO), wire(s, 185, SC, 185, 153, 174, 153), dot(s, 185, SC)
    s.text(172.6, 173.2, "/OE", 1.5, "r"), s.text(172.6, 166.2, "RCLK", 1.5, "r"), s.text(172.6, 159.2, "SER", 1.5, "r"), s.text(172.6, 152.2, "SRCLK", 1.5, "r")
    for t, y in (("QA", 174), ("QB", 167), ("QC", 160)):
        s.text(151.4, y - .8, t, 1.5)
    im = ((105, "U4", "LSM6DSV320X", "R6"), (133, "U5", "H3LIS331DL", "R7"), (161, "U6", "H3LIS331DL", "R8"))
    wire(s, 192, MO, im[0][0] + 9, MO), wire(s, 192, SC, im[0][0] + 3, SC), wire(s, 192, MI, im[0][0] + 15, MI)
    for i, (x, r, v, rr) in enumerate(im):
        s.rect(x, 80, 23, 24, MED), s.text(x + 11.5, 90.6, r, 2.5, "c"), s.text(x + 11.5, 86.6, v, 1.8, "c")
        for t, dx in (("SCK", 3), ("SDI", 8.6 + .4), ("SDO", 15), ("CS", 20.4)):
            s.text(x + dx, 101, t, 1.4, "c")
        wire(s, x + 3, 104, x + 3, SC), wire(s, x + 9, 104, x + 9, MO), resistor(s, x + 15, 104, x + 15, 120), wire(s, x + 15, 120, x + 15, MI)
        for yy, dx in ((SC, 3), (MO, 9), (MI, 15)):
            if i:
                dot(s, x + dx, yy)
        s.text(x + 21.2, 111, "CS_" + "ABC"[i], 1.6)
        s.text(x + 13, 113.6, rr, 1.7, "r"), s.text(x + 13, 110.6, "33", 1.7, "r")
    wire(s, 150, 174, 125.4, 174, 125.4, 104), wire(s, 150, 167, 141, 167, 141, 141.6, 153.4, 141.6, 153.4, 104), wire(s, 150, 160, 145.5, 160, 145.5, 144.4, 181.4, 144.4, 181.4, 104)
    s.text(171.6, MO + 1, "MOSI", 1.7), s.text(171.6, SC + 1, "SCK", 1.7), s.text(182.6, MI + 1, "MISO", 1.7)
    # ---- heading LEDs ----
    wire(s, 210, 98, 210, 84), s.text(210, 100, "D1", 1.9, "c")
    resistor(s, 210, 84, 221, 84), s.text(218.4, 86.6, "R16  100", 1.9, "c"), dot(s, 223, 84), wire(s, 221, 84, 226, 84), wire(s, 223, 84, 223, 80), resistor(s, 223, 80, 223, 70), ground(s, 223, 70)
    s.text(220.8, 75.4, "R17", 1.9, "r"), s.text(220.8, 72.2, "100k", 1.9, "r")
    mosfet(s, 226, 84), ground(s, 232, 78), s.text(229.6, 91.4, "Q1  AO3402", 1.9, "r")
    wire(s, 232, 90, 243, 90, 243, 63), s.text(244.4, 75, "HEAD_SW", 1.7)
    wire(s, 259, 63, 259, 82), flag(s, 259, 82, "VBUS", "r")
    wire(s, 238, 107, 264, 107, w=.5), s.text(266, 106, "TO USB PORT", 1.9)
    # ---- connectors, over the ends of the wires ----
    H_ = dict(half=True)
    pinconn(s, X0, (240, 226), "12", "J7", "", -1, **H_), pinconn(s, X0, (205, 191), "21", "J6", "", -1, **H_)
    pinconn(s, X1, (240, 226), "12", "J1", "", 1, **H_), pinconn(s, X1, (196, 187, 178, 169), "1234", "J4", "", 1, **H_), pinconn(s, X1, (150, 141, 132, 123), "1234", "J5", "", 1, **H_)
    pinconn(s, Y0, (243, 259), "21", "J2", "", -1, vertical=True, **H_)
    s.notes(102, 286, 188, ["SIMPLIFIED FROM hardware/guac.kicad_sch. IF THEY DISAGREE, GO BY KICAD.", "LEFT OUT: D3 TO D6 (ESD DIODES AT J4 AND J5), R1 R4 R5 R11 R18 R22 (PULL-UPS AND PULL-DOWNS), R25 TO R28 (BUCK DIVIDERS), C1 C3 C18 C19 C20 (BUCK CAPS), DECOUPLING CAPS.", "U4, U5, U6 AND U11 RUN ON 3V3."], h=2.0)


LW_ = 0.3

SCHED = [
    ("1", "BT1 +", "J6-2", "VBAT_RAW", "PACK", "RED", "45"), ("2", "BT1 \u2013", "J6-1", "GND", "PACK", "BLK", "45"),
    ("3", "J7-2", "S1", "VBAT_RAW", "20", "", "85 CUT"), ("4", "S1", "J7-1", "VBUS", "20", "", "85 CUT"),
    ("5", "J1-1", "ESC BAT +", "VBUS", "20", "RED", "21"), ("6", "J1-2", "ESC BAT \u2013", "GND", "20", "BLK", "21"),
    ("7", "J4-1", "ESC GND", "GND", "28", "BLK", "15"), ("8", "J4-2", "ESC CH1", "DSHOT1", "28", "WHT", "15"), ("9", "J4-3", "ESC CH2", "DSHOT2", "28", "YEL", "15"), ("10", "J4-4", "ESC GND", "GND", "28", "BLK", "15"),
    ("11", "J5-1", "RX GND", "GND", "28", "", "33"), ("12", "J5-2", "RX 5V", "5V", "28", "", "33"), ("13", "J5-3", "RX TX", "CRSF_RX", "28", "", "33"), ("14", "J5-4", "RX RX", "CRSF_TX", "28", "", "33"),
    ("15", "J2-1", "E1 +, E2 +", "VBUS", "26-28", "", "73 / 57"), ("16", "J2-2", "E1 \u2013, E2 \u2013", "HEAD_SW", "26-28", "", "73 / 57"),
    ("17-19", "ESC CH1 A B C", "M1 (W)", "PHASES", "MOTOR", "", "70"), ("20-22", "ESC CH2 A B C", "M2 (E)", "PHASES", "MOTOR", "", "70"),
    ("23", "XIAO USB-C", "PORT", "USB", "RIBBON", "", "30")]


def connectors(st):
    s = st.sheet("BOARD CONNECTORS", "2:1")
    ox, oy = 108, 178
    f = s.scene(Scene(parts(names("pcb", "c_*")), TOP, 2, jump=.7, light=("c_small",)), ox, oy, heavy=.32, thin=.14)
    s.centre(ox, oy - 80, ox, oy + 80), s.centre(ox - 44, oy, ox + 44, oy)
    for r in ("J6", "J7"):                                 # contacts
        for p in FP[r]["pads"]:
            x, y = f((p["x"], p["y"], 0))
            s.circle(x, y, 2.5, THIN, 1), s.circle(x, y, 1.3, THIN, 0 if r == "J6" else 1)
    for p in FP["J1"]["pads"]:
        x, y = f((p["x"], p["y"], 0))
        s.rect(x - 2.6, y - 4, 5.2, 8, MED)
    B = lambda ref, tip, side, y, *t: s.leader(f((*tip, 2.5)), (ox + side * 52, y), [ref, *t], h=2.2, side=side, land=2, lead=3.6)
    B("J2  HEADING LEDS", (P["c_J2"]["V"][:, 0].min(), 26), -1, 236, "JST-GH, 2 PIN"), B("L1  STAKE WITH EPOXY", (-19, 11.5), -1, 204), B("U4  IMU", (-13, 3), -1, 186, "LSM6DSV320X")
    B("J7  SWITCH LOOP", (-16.6, -12), -1, 160, "XT30 FEMALE"), B("U5  IMU", (-5.6, -17), -1, 140, "H3LIS331DL"), B("J5  RECEIVER", (-5, -27.8), -1, 118, "JST-GH, 4 PIN")
    B("U1  XIAO RP2350", (14, 22), 1, 230, "HAND SOLDERED,", "USB-C TO THE N"), B("U6  IMU", (18.6, 5), 1, 194, "H3LIS331DL"), B("D2  TVS", (18, -3.4), 1, 177), B("J6  BATTERY", (16.6, -12), 1, 161, "XT30 MALE")
    B("J1  ESC POWER", (19.5, -27), 1, 137, "SOLDER PADS"), B("J4  ESC SIGNAL", (12, -28.5), 1, 118, "JST-GH, 4 PIN")
    s.dim(f((-20, 38, 0)), f((20, 38, 0)), oy + 83, "40"), s.dim(f((-20, 38, 0)), f((-20, -38, 0)), ox - 91, "76", "v")
    s.view_label(ox, 92, "TOP", None, 2.8)
    # underside
    ux, uy = 40, 60
    g = s.scene(Scene(parts(names("pcb")), BOTTOM, .62, pxmm=30), ux, uy, heavy=.3, thin=.12)
    for r, n in (("TP13", "SWDIO"), ("TP14", "SWDCK"), ("TP15", "GND"), ("TP10", "VBAT_SNS")):
        x, y = g((FP[r]["x"], FP[r]["y"], 0))
        s.circle(x, y, .7, THIN, 0)
    for i, (r, n) in enumerate((("TP13", "SWDIO"), ("TP14", "SWDCK"), ("TP15", "GND"), ("TP10", "BATTERY VOLTS / 4.61"))):
        s.leader(g((FP[r]["x"], FP[r]["y"], 0)), (62, 77 - i * 4.8), f"{r}  {n}", h=2.0, land=2)
    s.text(64, 83, "TEST PADS, UNDERSIDE", 2.5)
    s.notes(64, 55, 138, ["TP13 AND TP14 NEED THE PADS UNDER U1 SOLDERED (HOT AIR).", "TRIM J6 AND J7 PINS FLUSH. THE BOTTOM PLATE IS 0.32 AWAY.", "MASK CONNECTORS, USB AND TEST PADS BEFORE CONFORMAL COAT."], h=2.1)


def wires(st):
    s = st.sheet("WIRE LIST AND CONNECTOR PINS", "NONE")
    x = 11.5
    s.table(x, 263, [("WIRE", 15, "c"), ("FROM", 33, "l"), ("TO", 30, "l"), ("NET", 28, "l"), ("AWG", 22, "l"), ("COLOR", 22, "l"), ("LENGTH, mm", 22, "l"), ("ROUTE", 20, "c")],
            [r + (q,) for r, q in zip(SCHED, "AABBCCDDDDEEEEFFGGH")], h=2.05, rh=4.7)
    s.lines(x, 165, ["LENGTHS ARE MEASURED ALONG THE CAD ROUTE. CUT LONG AND TRIM. 3 AND 4 ARE CUT LENGTHS.", "15 AND 16: TOP LED / BOTTOM LED, SPLICED CLOSE TO P2. 17 TO 22 ARE THE MOTORS' OWN LEADS.", "NO COLOR SHOWN: USE WHAT YOU HAVE AND WRITE IT IN. ROUTES ARE ON SHEETS 10 TO 12."], 2.0)
    # connector faces, from above
    s.text(x, 151.6, "CONNECTOR PINS, FROM ABOVE, N UP. CUT CORNERS ON J6 ARE THE MINUS END", 2.6)
    cells = [("J6", "BATTERY", 3, {"1": "GND", "2": "VBAT_RAW"}), ("J7", "SWITCH LOOP", 3, {"1": "VBUS", "2": "VBAT_RAW"}), ("J1", "ESC POWER", 3, {"1": "VBUS", "2": "GND"}),
             ("J2", "LEDS", 3.4, {"1": "VBUS", "2": "HEAD_SW"}), ("J4", "ESC SIGNAL", 3.4, {"1": "GND", "2": "DSHOT1", "3": "DSHOT2", "4": "GND"}), ("J5", "RECEIVER", 3.4, {"1": "GND", "2": "5V", "3": "CRSF_RX", "4": "CRSF_TX"})]
    for i, (r, t, k, pn) in enumerate(cells):
        cw, ch = 64, 48
        cx, cy = x + cw * (i % 3), 101 - ch * (i // 3)
        s.rect(cx, cy, cw, ch, THIN), s.text(cx + 2, cy + ch - 4.4, f"{r}  {t}", 2.3)
        a, b = FP[r]["x"], FP[r]["y"]
        pads = [p for p in FP[r]["pads"] if p["num"] in pn]
        for p in pads:
            net = {"/Power Subsystem/VBAT_RAW": "VBAT_RAW", "Net-(D3-A1)": "DSHOT1", "Net-(D4-A1)": "DSHOT2", "Net-(J2-Pin_2)": "HEAD_SW", "/CRSF_RX": "CRSF_RX", "/CRSF_TX": "CRSF_TX"}.get(p["net"], p["net"])
            assert net == pn[p["num"]], (r, p["num"], net)
        if r in ("J6", "J7"):
            mx, my = cx + 18, cy + 20
            s.scene(Scene([(f"c_{r}", P[f"c_{r}"], (-a, 13.3, 0))], TOP, k), mx, my, heavy=.35, thin=.15)
            for p in pads:
                px, py = mx, my + (p["y"] + 13.3) * k
                s.circle(px, py, 3.6, THIN, 1), s.circle(px, py, 2.0, THIN, 0 if r == "J6" else 1)
                s.leader((px + 3.6, py), (px + 13, py), f"{p['num']}  {pn[p['num']]}", h=2.2, land=1)
        elif r == "J1":
            mx, my = cx + 33, cy + 27
            for p in pads:
                px = mx + (p["x"] - 16.6) * k
                s.rect(px - 3.9, my - 6, 7.8, 12, MED), s.text(px, my - 1.2, p["num"], 2.4, "c")
                e = 1 if p["x"] > a else -1
                s.leader((px, my - 6), (px + e * 5, my - 13), pn[p["num"]], h=2.2, side=e, land=2)
            s.text(cx + 62.5, cy + 6, "BOARD EDGE", 1.7, "r"), s.arrow(cx + 62.5, cy + 4, 0), s.line(cx + 44, cy + 4, cx + 61, cy + 4, w=HAIR)
        else:
            mx, my = cx + 33, cy + 31
            s.scene(Scene([(f"c_{r}", P[f"c_{r}"], (-a, -b, 0))], TOP, k), mx, my, heavy=.35, thin=.15)
            n = len(pads)
            for p in pads:
                j = int(p["num"]) - 1
                px = mx + (p["x"] - a) * k
                s.rect(px - 1, my + 2.9 * 1.0, 2, 5, THIN), s.text(px, my - 3.4, p["num"], 2.2, "c")
                tx = cx + cw * (j + .5) / n if n > 2 else px + (-1) ** (j + 1) * 6
                s.line(px, my - 10.9, px, my - 13, tx, my - 18, w=HAIR), s.text(tx, my - 21.6 - (3.4 if n > 2 and j % 2 else 0), pn[p["num"]], 1.9, "c")


def plan(s, k, ox, oy, show, wires, cover):
    """the battery bay from above: parts light, wires on top"""
    box = (-35 * k, -53.5 * k, 35 * k, 58 * k)
    light = names("lower", "motor*", "ms*", "pcb", "c_*")
    sc = crop(Scene(parts(light + show), TOP, k, jump=1.8, light=("c_small", "lower", *names("motor*")), clip=box))
    f = s.scene(sc, ox, oy, heavy=.32, thin=.13, weights={n: (.15, .1) for n in light})
    c = Cables(s, TOP, k, ox, oy, box, cover)
    for w in wires:
        c.add(*w)
    c.draw(.32)
    for x in (box[0], box[2]):                             # long break lines
        z = [(x, box[1] - 2)] + [(x + a, y + b) for y in (-30 * k, 38 * k) for a, b in ((0, -2.4), (1.6, -.8), (-1.6, .8), (0, 2.4))] + [(x, box[3] + 2)]
        s.poly(np.array(z) + (ox, oy), THIN)
    s.text(ox, oy + box[3] + 2, "N", 3, "c"), s.text(ox, oy + box[1] - 5, "S", 3, "c")
    return f


def route(s, f, L, ox, reach):
    """route letter and its wire numbers in the margin, arrow on the wire"""
    for c, w, tip, side, y, t in L:
        e = (ox + side * reach, y)
        a, b = f(tip), (e[0] - side * 3.2, y)
        s.line(*a, *b, w=THIN), s.arrow(*a, np.degrees(np.arctan2(a[1] - b[1], a[0] - b[0])), 2.6, .45)
        s.circle(*e, 3.2, .3, 1), s.text(e[0], y - 1.25, c, 2.5, "c")
        x = e[0] + side * 4.6
        for i, q in enumerate(([("WIRES " if "," in w or "-" in w else "WIRE ") + w] if w else []) + t):
            s.text(x, y - 1 - i * 3.5, q, 2.0, "l" if side > 0 else "r")


def pick(*n, e="oo"):
    return [(*SAMPLES[i], False, e) for i in n]


def routes_power(st):
    k, ox, oy = 1.7, 108, 158
    sw = [(p[p[:, 1] < 37.4], r, False, "ro") for p, r in (SAMPLES["sw0"], SAMPLES["sw1"])]
    s = st.sheet("WIRE ROUTES, POWER", "1.7:1")
    f = plan(s, k, ox, oy, names("esc", "switch", "plug*", "usbf", "rx", "g_XH"), pick("bat0", "bat1", e="rr") + pick("bal0", "bal1", "bal2", "bal3", "escpwr0", "escpwr1", e="or") + sw, ())
    s.rect(*f((-8, -23.25, 0)), 16 * k, 54.9 * k, .25, dash=(5, 1, 1, 1, 1, 1))
    s.leader(f((8.5, 24, 0)), (ox + 63, f((0, 28, 0))[1]), ["BATTERY", "(LIFTED OUT)"], h=2.0, land=1.5, lead=3.5)
    route(s, f, [("A", "1, 2", (16.9, -19, 24), 1, 134, ["BATTERY", "TO J6"]), ("B", "3, 4", (-16.6, 4, 24), -1, 172, ["SWITCH", "TO J7"]), ("C", "5, 6", (18.8, -30.5, 8), 1, 104, ["J1 TO", "ESC POWER"]), ("I", "", (15.5, 1, 24), 1, 160, ["BALANCE", "LEAD, PLUG"])], ox, 67)
    s.notes(14, 56, 188, ["SEEN FROM ABOVE, WITHOUT THE UPPER HALF.", "MOTOR AND SIGNAL WIRES ARE ON SHEET 11.", "TWIST 3 AND 4 TOGETHER. THEY ARE DRAWN APART."], h=2.1)


def routes_signal(st):
    k, ox, oy = 1.7, 108, 158
    s = st.sheet("WIRE ROUTES, SIGNAL AND MOTORS", "1.7:1")
    sig = pick(*(f"escsig{i}" for i in range(4)), *(f"rx{i}" for i in range(4)), "ledT0", "ledB0", *(f"ph{e}{i}" for e in "EW" for i in range(3)))
    f = plan(s, k, ox, oy, names("esc", "switch", "usbf", "rx", "ledB", "g_B*", "g_J*", "g_SPL", "g_USBp", "g_U*"), sig + [(np.vstack([[4.5 * e, -32.1, 16.3], [3.6 * e, -31.8, 16.3], [2.9 * e, -31.1, 16.3], [2.6 * e, -30.2, 16.2], bundle(q, -29.2), [28.4 * e, -20.6, 14.5]]), 1.2, True) for e, q in ((1, "E"), (-1, "W"))],
             names("esc", "g_B*", "g_J*"))
    route(s, f, [("D", "7-10", (6, -37.6, 4), 1, 84, ["J4 TO ESC"]), ("E", "11-14", (-2.4, -41.5, 27.8), -1, 82, ["J5 TO", "RECEIVER"]), ("F", "15, 16", (-19.9, -6, 3.4), -1, 160, ["LEDS TO J2"]),
                 ("G", "17-19", (-16.8, -25, 16), -1, 110, ["M1 (W)", "TO ESC"]), ("G", "20-22", (16.8, -25, 16), 1, 110, ["M2 (E)", "TO ESC"]), ("H", "23", (10.5, 42, 5), 1, 238, ["USB", "RIBBON"])], ox, 67)
    for x in (2.9, 10.5):
        s.line(*f((x, 31, 0)), *f((x, 46.6, 0)), w=.16, dash=(1.3, .7))
    s.text(*f((-34, -32.4, 0)), "TO LEDS", 1.9, halo=True)
    s.notes(14, 56, 188, ["SEEN FROM ABOVE, WITHOUT THE UPPER HALF. DASHED WHERE A WIRE RUNS UNDER A PART.", "POWER WIRES ARE ON SHEET 10.", "KEEP WIRES OFF THE WHEELS AND MOTOR CANS."], h=2.1)


def esc_bay(st):
    s = st.sheet("ESC BAY AND WIRE ROUTES", "NOTED")
    # elevation of the ESC bay
    R = view([-1, 0, 0], [0, 0, 1])
    vx, vy, q = 108, 210, 3.3
    b = names("lower", "upper", "esc", "g_B*", "g_J4p", "g_J5p", "pcb", "top", "bot")
    clip = (-24.5 * q, -1.5 * q, 24.5 * q, 30.5 * q)
    sc = Scene(parts(b), R, q, dmax=-29.95, cut=("lower", "upper", "pcb", "top", "bot"), whole=names("esc", "g_*"), clip=clip, jump=1.2)
    crop(sc)
    f2 = s.scene(sc, vx, vy - 14.5 * q, heavy=.3, thin=.12, hatches={"lower": (2.2, 45), "upper": (2.2, 135), "pcb": (.9, 45)}, solid=("top", "bot"), thick_cap=.3)
    c = Cables(s, R, q, vx, vy - 14.5 * q, clip, names("esc", "g_B*", "g_J4p", "g_J5p"))
    for e in "EW":
        for i in range(3):
            c.add(*SAMPLES[f"ph{e}{i}"], ends="or")
        for i in (3, 4, 5):
            p, r = SAMPLES[f"ph{e}{i}"]
            c.add(p[:26], r, ends="or")
        c.add(bundle(e, -29.4), 1.27, True, ends="ro")
    for n in ("escpwr0", "escpwr1", *(f"escsig{i}" for i in range(4)), *(f"rx{i}" for i in range(4))):
        c.add(*SAMPLES[n], ends="rr" if n[0] == "r" else "or")
    c.draw(.32)
    s.text(vx - 90, vy - 1, "E", 3, "c"), s.text(vx + 90, vy - 1, "W", 3, "c")
    for q_, x, up, t in (((14.6, 0, 20), -62, 1, "20-22  M2 (E)"), ((-1.1, 0, 25.5), -20, 1, "11-14  RECEIVER"), ((-19.4, 0, 17.6), 64, 1, "17-19  M1 (W)"),
                        ((18.3, 0, 5.4), -76, 0, "5, 6  ESC POWER"), ((8.5, 0, 3.6), -30, 0, "J4 AND 7-10"), ((-1.1, 0, 3.4), 6, 0, "J5"), ((-9, 0, 20.6), 14, 1, "2 mm BULLETS, 3 PER MOTOR")):
        a, y = f2(q_), vy + (55 if up else -58)
        b = (vx + x + 4, y - 1.2 if up else y + 2.8)
        s.line(*a, *b, w=THIN), s.arrow(*a, np.degrees(np.arctan2(a[1] - b[1], a[0] - b[0])), 2.6, .45), s.text(vx + x, y, t, 2.1)
    s.view_label(vx, 142, "ESC BAY, LOOKING S", "BATTERY OUT, 3.3:1", 2.8)
    rows = [["A", "1, 2", "LOW OFF THE S END OF THE PACK, UP THE S GAP AND OVER TO J6. 45 LONG."], ["B", "3, 4", "TWISTED. THROUGH THE N NOTCH, DOWN THE W SIDE NEAR THE TOP PLATE, INTO J7."],
            ["C", "5, 6", "OVER THE S LEDGE IN THE TWO SNAP CHANNELS, RED OUTSIDE."], ["D", "7-10", "OFF THE BOTTOM OF THE ESC, THROUGH THE GROOVE IN THE S LEDGE."],
            ["E", "11-14", "OVER THE TOP OF THE ESC AND DOWN ITS N FACE TO J5. TWIST, 60 MAX."], ["F", "15, 16", "OUT OF THE SW CHANNEL, N ALONG THE W BOARD EDGE, BETWEEN L1 AND U2 TO J2."],
            ["G", "17-22", "TWIST EACH SET OF THREE. SLACK FOLDS BESIDE THE BATTERY, BULLETS N OF THE ESC."], ["H", "23", "UNDER THE N LEDGE AND UP TO THE PORT."],
            ["I", "BALANCE", "OVER THE SE CORNER OF THE PACK. PLUG STANDS BESIDE THE PACK, N OF J6."]]
    y = s.table(14, 128, [("ROUTE", 15, "c"), ("WIRES", 18, "c"), ("", 154, "l")], rows, h=2.2, rh=6)
    s.lines(14, y - 7, ["THE BALANCE LEAD IS 28 LONG AND JUST REACHES. KEEP THE TOP FOAM (31) OFF IT.", "NOTHING HOLDS ITS PLUG: TAPE OR FOAM IT TO THE PACK."], 2.2)
