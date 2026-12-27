"""The drawing sheets. python sheets.py [numbers]: all of them, or just some while working on them."""
import math
import sys

import numpy as np

from common import P, names, parts
from hlr import BOTTOM, FRONT, RIGHT, TOP, Scene, iso, view
from sheet import HAIR, H, HEAVY, M, MED, THIN, W, Set

META = dict(design="K. KLUKAS", date="2026-12-27", project="HOLY GUACAMOLE", sub="1 LB MELTYBRAIN", rev="A", title="Holy Guacamole drawing set", author="Kieran Klukas")
NYL, NYU = (2.2, 45), (2.2, 135)

OUTSIDE = names("lower", "upper", "top", "bot", "ring", "wheel*", "hub*", "motor*", "brg*", "bolt*", "washer*", "nut*", "pst*", "psb*", "int*", "inb*", "switch", "usbf", "ledT", "ledB", "esc",
                "escfoam", "rx", "liner", "batfoam", "pcs*", "pcb")
ALL = [n for n in P if not n.startswith("mould")]
WIRES = names("w_*")


def pol(r, a, z=0):
    return (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z)


# ---------------------------------------------------------------- 1
def general(st):
    s = st.sheet("GENERAL ARRANGEMENT", "1:1", "HG-34H-01")
    cx, cy, fz = 118, 164, 37
    s.scene(Scene(parts(OUTSIDE), TOP, 1), cx, cy)
    s.scene(Scene(parts(OUTSIDE), FRONT, 1), cx, fz - 14.5)
    # centre lines
    s.centre(cx, cy - 96, cx, cy + 96), s.centre(cx - 84, cy, cx + 84, cy)
    s.centre(cx, fz - 27, cx, fz + 26)
    # top view
    s.dim((cx + 1, cy + 90), (cx + 1, cy - 90), cx + 113, "\u00d8180 OVER TEETH", "v")
    s.dim((cx - 57.45, cy - 30), (cx + 57.45, cy - 30), cy - 104, "114.9 WHEEL CENTERS", tpos=.25)
    for sx in (-1, 1):
        s.centre(cx + sx * 57.45, cy - 27, cx + sx * 57.45, cy + 27)
    q = pol(78, 148)
    s.leader((cx + q[0], cy + q[1]), (cx - 79, cy + 62), ["\u00d8156", "RING"], side=-1, land=2)
    q = pol(72.6, 214)
    s.leader((cx + q[0], cy + q[1]), (cx - 78, cy - 62), ["\u00d8145.2", "FRAME"], side=-1, land=2)
    s.arc(cx, cy, 68.5, 22, 98, HAIR, (6, 1.2, 1.2, 1.2))
    q = pol(68.5, 30)
    s.leader((cx + q[0] + 2, cy + q[1] + 1), (cx + 74, cy + 70), ["6 \u00d7 M3 ON 137 B.C.", "EQUALLY SPACED"], land=2)
    q = pol(59.5, -30)
    s.leader((cx + q[0] + 1.6, cy + q[1] - 1.7), (cx + 70, cy - 72), ["4 \u00d7 M2.5 ON 119 B.C.", "BOTH PLATES"], land=2)
    for t, p, e in (("POWER SWITCH", (-5, 52.8), (-34, 84)), ("USB-C PORT", (9, 54.6), (32, 92))):
        s.leader((cx + p[0], cy + p[1]), (cx + e[0], cy + e[1]), t, side=-1 if e[0] < 0 else 1, land=2)
    q = pol(57, 225)
    s.leader((cx + q[0], cy + q[1]), (cx - 62, cy - 84), ["HEADING LED", "TOP AND BOTTOM"], side=-1, land=2)
    # which way it turns
    s.arc(cx, cy, 30, 150, 34, 0.35)
    e = pol(30, 34)
    s.arrow(cx + e[0], cy + e[1], -58, 4, .8)
    s.text(cx, cy + 20, "ROTATION", 2.5, "c", halo=True), s.text(cx, cy + 15.6, "CLOCKWISE FROM ABOVE", 2.0, "c", halo=True)
    for t, x, y in (("N", 0, 98), ("S", 0, -98.5), ("W", -88, -1.6), ("E", 88, -1.6)):
        s.text(cx + x, cy + y, t, 3.2, "c", halo=True)
    # front view
    z = fz - 14.5
    s.dim((cx - 56, z - 6.5), (cx - 56, z + 35.5), cx - 92, "\u00d842", "v")
    s.dim((cx + 72, z), (cx + 72, z + 29), cx + 96, "29", "v")
    s.dim((cx + 78, z + 12.12), (cx + 78, z + 16.88), cx + 86, "4.76", "v", out=True)
    s.dim((cx - 78, z + 12.12), (cx - 78, z), cx - 84, "12.1", "v")
    s.view_label(cx, 13.2, "FRONT", h=2.8)
    s.text(cx - 104, cy + 95, "TOP", 2.8), s.line(cx - 104.5, cy + 93.7, cx - 97, cy + 93.7, w=MED)
    # pictorials
    R = iso(-62, 30)
    s.scene(Scene(parts(OUTSIDE), R, 0.86), 330, 207)
    R = iso(-62, -30)
    s.scene(Scene(parts(OUTSIDE), R, 0.45), 380, 118)
    s.text(380, 86, "UNDERSIDE", 2.2, "c")
    data = [("CLASS", "ANTWEIGHT, 1 LB (454 g)"), ("MASS, CALCULATED", "455 g + 3.2 g BALANCE TRIM"), ("BATTERY", "3S LiHV 380 mAh, 13.05 V FULL"), ("MOTORS", "2 \u00d7 D2822 1100 KV, DIRECT DRIVE"),
            ("CONTROL LINK", "ELRS 2.4 GHz, CRSF 420 kBAUD"), ("DESIGN SPEED", "4000 RPM"), ("CHASSIS / CARRIER", "V3.4H / REV 2")]
    s.table(240, 150, [("DATA", 33, "l"), ("", 60, "l")], data, h=2.1, rh=4.7)
    s.notes(240, 107, 98, [
        "WHEELS STAND 6.5 PROUD OF BOTH FACES. ROBOT DRIVES EITHER WAY UP.",
        "N IS THE SWITCH AND USB END. VIEWS AND PART POSITIONS IN THIS SET USE N, S, E, W AS SEEN FROM ABOVE.",
        "STEEP FACE OF EACH TOOTH LEADS. RING, BOTH MOTORS AND ROBOT_SPIN IN FIRMWARE MUST AGREE. SEE SHEET 9.",
        "CALCULATED MASS IS OVER THE CLASS LIMIT. WEIGH ALL PARTS BEFORE FINAL ASSEMBLY.",
        "FIT A WEAPON RESTRAINT BEFORE CONNECTING THE BATTERY.",
    ], h=2.0)


# ---------------------------------------------------------------- 2
def sections(st):
    s = st.sheet("SECTIONS A-A AND B-B", "2:1", "HG-34H-02")
    whole = names("motor*", "battery", "bolt*", "ms*", "ws*", "pst*", "psb*", "pcs*", "w_*", "c_*", "g_*", "plug*", "switch", "esc", "rx", "usbf")
    pp = [n for n in ALL if n not in ("mould",)]
    ht = {"lower": NYL, "upper": NYU, "ring": (1.1, 45), "hubL": (1.3, 135), "hubR": (1.3, 135), "wheelL": (1.5, 30, 1), "wheelR": (1.5, 30, 1), "pcb": (0.9, 45), "liner": (.8, 20, 1), "brgL": (.7, 45), "brgR": (.7, 45),
          **{n: (.6, 60) for n in names("nut*", "int*", "inb*", "inp*")}}
    solid = ("top", "bot", "batfoam", "escfoam", "ledT", "ledB")
    cut = [n for n in pp if n not in whole]
    # A-A, from the S
    ox, oy = 216, 206
    a = [n for n in pp if not n.startswith(("w_", "ms", "bolt", "washer")) and n not in ("ledT", "ledB")]
    f = s.scene(Scene(parts(a), FRONT, 2, dmax=0.013, cut=cut, whole=names("motor*", "battery"), jump=1.6), ox, oy - 29, heavy=0.3, thin=0.15, hatches=ht, solid=solid, thick_cap=.4)
    s.centre(ox, oy - 48, ox, oy + 48), s.centre(ox - 162, oy, ox + 162, oy)
    B = lambda q, c, n, **k: s.balloon(f(q), c, n, **k)
    T, Bm = 262, 157
    for q, x, n in (((-70.6, 0, 21.8), 62, 2), ((-59, 0, 34), 88, 9), ((-65.3, 0, 19.9), 113, 10), ((-49.5, 0, 14.6), 138, 7), ((-24.5, 0, 24), 166, 2), ((-3, 0, 28.8), 205, 3), ((8.6, 0, 27.8), 226, 31), ((5, 0, 20), 246, 13),
                    ((59, 0, 5), 318, 8)):
        if n == 8:
            continue
        B(q, (x, T if n != 2 or x != 62 else T), n, dot=n in (2, 7, 9, 13))
    for q, x, n, d in (((-76, 0, 14), 40, 5, 1), ((-70.6, 0, 7.4), 62, 1, 1), ((-61.6, 0, 27.5 - 26), 88, 8, 1), ((-16, 0, 6), 176, 11, 1), ((16, 0, 1.7), 246, 11, 0), ((20, 0, 0.2), 268, 4, 0)):
        if n == 11 and x == 176:
            continue
        B(q, (x, Bm), n, dot=bool(d))
    s.dim(f((63.6, 0, 20.5)), f((63.6, 0, 8.5)), 397, "\u00d812", "v")
    s.dim(f((58, 0, 35.5)), f((58, 0, -6.5)), 409, "\u00d842", "v")
    s.dim(f((51.45, 0, 35)), f((62.45, 0, 35)), 256.5, "11", "h", out=True)
    s.view_label(ox, 152, "SECTION A-A", h=3.2)
    # B-B, from the E
    ox, oy = 216, 97
    b = [n for n in pp if n not in ("ledT", "ledB")]
    f = s.scene(Scene(parts(b), RIGHT, 2, dmax=0.013, cut=cut, whole=names("battery", "bolt*", "esc", "rx"), jump=1.6), ox, oy - 29, heavy=0.3, thin=0.15, hatches=ht, solid=solid, thick_cap=.4)
    s.centre(ox, oy - 36, ox, oy + 36)
    T, Bm = 139, 56
    for q, x, n, d in (((0, -83, 14), 38, 5, 1), ((0, -68.5, 22), 78, 20, 1), ((0, -50, 27), 118, 15, 1), ((0, -37.7, 20), 146, 12, 1), ((0, -27.5, 24), 166, 33, 1), ((0, 10, 20), 240, 13, 1), ((0, 72, 24), 372, 2, 1)):
        if n == 33:
            continue
        s.balloon(f(q), (x, T), n, dot=bool(d))
    for q, x, n, d in (((0, -68.5, 2), 66, 18, 1), ((0, -66, 14.5), 96, 6, 0), ((0, -26, 1.7), 150, 11, 1), ((0, -12, .2), 180, 4, 0), ((0, 45, 4), 262, 1, 1)):
        if n == 6:
            continue
        s.balloon(f(q), (x, Bm), n, dot=bool(d))
    s.text(ox - 186, oy - 1, "S", 3.2, "c"), s.text(ox + 187, oy - 1, "N", 3.2, "c")
    s.view_label(ox, 49.5, "SECTION B-B", h=3.2)
    # key plan
    kx, ky = 40, 34
    s.scene(Scene(parts(names("lower", "upper", "ring", "top", "wheel*")), TOP, .2, pxmm=40, minlen=.5), kx, ky, heavy=.18, thin=.1)
    s.line(kx - 20, ky, kx + 20, ky, w=.35, dash=(4, 1, 1, 1)), s.line(kx, ky - 20.5, kx, ky + 20.5, w=.35, dash=(4, 1, 1, 1))
    for x in (-20, 20):
        s.section_arrow(kx + x, ky, (0, 1), "A", 5), s.text(kx + x + (3 if x > 0 else -3), ky + 2, "A", 2.8, "c")
    for y in (-20.5, 20.5):
        s.section_arrow(kx, ky + y, (-1, 0), "B", 5), s.text(kx - 8.5, ky + y - 1.4, "B", 2.8, "c")
    s.notes(82, 41, 180, [
        "ITEM NUMBERS REFER TO THE PARTS LIST, SHEET 3.",
        "MOTORS, BATTERY, ESC, RECEIVER AND SCREWS ARE SHOWN WHOLE. WIRES ARE LEFT OUT OF SECTION A-A.",
        "ITEM 13 SITS ON THE SPIN AXIS, Z 7.2 TO 27.2 FROM THE UNDERSIDE OF ITEM 1.",
        "REAM THE BEARING SEATS IN ITEMS 1 AND 2 TO \u00d812.0. THEY PRINT AT \u00d811.8.",
    ], h=2.0)


# ---------------------------------------------------------------- 3
def item_rows():
    v = lambda n, d: abs(volume(n)) / 1000 * d
    r = [("1", "1", "FRAME, LOWER HALF", "MJF PA11", f"{v('lower', 1.05):.1f}"), ("2", "1", "FRAME, UPPER HALF", "MJF PA11", f"{v('upper', 1.05):.1f}"), ("3", "1", "PLATE, TOP", "MJF PA11, 0.8", f"{v('top', 1.05):.1f}"),
         ("4", "1", "PLATE, BOTTOM", "MJF PA11, 0.8", f"{v('bot', 1.05):.1f}"), ("5", "1", "WEAPON RING", "AR550 PLATE, 3/16 IN (4.76)", f"{v('ring', 7.85):.0f}"), ("6", "6", "EAR LINER", "TPU, PRINTED. 3 FITS, SEE SHEET 9", "0.1"),
         ("7", "2", "MOTOR, BRUSHLESS OUTRUNNER", "PALM BEACH BOTS D2822 1100KV, 1/8 IN SHAFT", "44"), ("8", "2", "WHEEL HUB", "MJF PA11", "5.3"), ("9", "2", "TREAD", "VYTAFLEX 40, CAST ON ITEM 8, SHEET 10", "4.8"),
         ("10", "2", "BEARING", "MR128, 8 \u00d7 12 \u00d7 3.5", "1.3"), ("11", "1", "CARRIER BOARD ASSEMBLY", "REV 2, 40 \u00d7 76 \u00d7 1.6, WITH XIAO RP2350", "12"), ("12", "1", "ESC, DUAL BRUSHLESS", "REPEAT ROBOTICS AM32", "6"),
         ("13", "1", "BATTERY", "GNB 3S 380 mAh LiHV, 55 \u00d7 17 \u00d7 20, XT30-F", "32"), ("14", "1", "POWER SWITCH", "FINGERTECH MINI, 3/32 IN HEX", "2.2"), ("15", "1", "RECEIVER", "BETAFPV ELRS LITE 2.4 GHz, FLAT ANTENNA", "0.5"),
         ("16", "2", "HEADING LED", "TINYSLED, ORANGE, 2-3S", "0.4"), ("17", "1", "USB-C EXTENSION", "FLAT RIBBON, SLIM MALE END, PANEL SOCKET", "1.5"),
         ("18", "6", "SCREW, BUTTON HEAD", "M3 \u00d7 20, TITANIUM", ""), ("19", "6", "WASHER", "M3, \u00d87 \u00d7 0.5, DIN 125", ""), ("20", "6", "INSERT, HEAT-SET", "M3 \u00d7 5.7, BRASS", ""),
         ("21", "8", "SCREW, BUTTON HEAD", "M2.5 \u00d7 6", ""), ("22", "8", "INSERT, HEAT-SET", "M2.5 \u00d7 5, BRASS", ""), ("23", "4", "SCREW, WAFER HEAD", "M2 \u00d7 4", ""), ("24", "4", "INSERT, HEAT-SET", "M2 \u00d7 3, BRASS", ""),
         ("25", "8", "SCREW, SOCKET HEAD CAP", "M3 \u00d7 6", ""), ("26", "6", "SCREW, BUTTON HEAD", "M2 \u00d7 5", ""), ("27", "1", "PLUG, SWITCH LOOP", "XT30 MALE, CABLE", ""), ("28", "2", "PLUG AND LEADS", "JST-GH, 4 PIN", ""),
         ("29", "1", "PLUG AND LEADS", "JST-GH, 2 PIN", ""), ("30", "6", "BULLET CONNECTOR, PAIR", "2 mm", ""), ("31", "1", "PAD, BATTERY", "FOAM, 1.2 \u00d7 17 \u00d7 55", ""), ("32", "1", "PAD, ESC TOP EDGE", "FOAM, 1.1", ""),
         ("33", "2", "PAD, HEADING LED", "FOAM, 0.3", ""), ("34", "1", "PAD, RECEIVER", "VHB TAPE, 0.4", ""), ("35", "AR", "BALANCE TRIM", "ABOUT 3.2 g AT R 44", "")]
    return r


def volume(n):
    g = P[n]
    a, b, c = (g["V"][g["F"][:, k]] for k in range(3))
    return np.einsum("ij,ij->i", a, np.cross(b, c)).sum() / 6


def exploded(st):
    s = st.sheet("EXPLODED VIEW AND PARTS LIST", "NTS", "HG-34H-03")
    R = iso(-58, 24)
    z = {}
    def put(dz, *n, dx=0, dy=0):
        for k in names(*n):
            z[k] = (dx, dy, dz)
    put(0, "lower"), put(-26, "inb*", "inp*"), put(-52, "pcb", "c_*"), put(-80, "ledB"), put(-104, "bot"), put(-122, "psb*"), put(-72, "pcs*")
    put(-140, "bolt*"), put(-136, "washer*")
    put(30, "liner"), put(52, "ring")
    for a, k in ((1, "R"), (-1, "L")):
        put(88, f"motor{k}"), put(88, f"hub{k}", f"wheel{k}", dx=a * 24), put(88, f"brg{k}", dx=a * 42), put(88, f"ws{k}*", dx=a * 40), put(88, f"ms{k}*", dx=-a * 14)
    put(140, "upper"), put(166, "nut*", "int*")
    put(190, "battery", "esc", "rx", "ledT"), put(196, "switch", "usbf", dx=14, dy=26)
    z["batfoam"] = (0, 0, 200)
    z["escfoam"] = (0, 0, 200)
    put(244, "top"), put(260, "pst*")
    ns = list(z)
    sc = Scene([(n, P[n], z[n]) for n in ns], R, 0.565, jump=2)
    print("exploded extents", sc.lo, sc.hi)
    ox, oy = 118, 97
    f0 = s.scene(sc, ox, oy, heavy=.36, thin=.13)
    f = lambda n, q: f0(np.asarray(q, float) + z[n])
    # centre lines along the ring bolt axis and the spin axis
    L, Rr = 26, 208
    def b(n, q, c, no, dot=False):
        s.balloon(f(n, q), c, no, dot=dot, r=3.3, h=2.4)
    rt = [("pst3", (51.5, -29.8, 30), 21), ("top", (45, -36, 29.2), 3), ("batfoam", (8, 0, 28.4), 31), ("usbf", (11, 53, 26), 17), ("switch", (-2, 52, 28), 14), ("wsR0", (55, 6, 14.5), 26), ("battery", (8.5, 5, 14), 13), ("int0", (51.5, 29.7, 25), 22), ("nut0", (59.3, 34, 25), 20),
          ("upper", (68, -20, 26), 2), ("brgR", (66, -5, 11), 10), ("wheelR", (57, -20, 11), 9), ("ring", (76, -14, 14), 5), ("liner", (60, -34, 14), 6), ("lower", (70, -22, 9), 1), ("inp3", (17, -34.5, 4), 24),
          ("c_U1", (14, 20, 5), 11), ("bot", (40, -45, 0), 4), ("bolt5", (59.3, -34, 1.5), 18)]
    lf = [("ledT", (-40, -40, 28), 16), ("esc", (-14, -37, 18), 12), ("rx", (-5.5, -52, 26), 15), ("escfoam", (-14, -38, 28), 32), ("hubL", (-57, -12, 14), 8), ("motorL", (-40, -12, 12), 7),
          ("msR0", (21, -6.7, 8), 25), ("inb2", (-53, -29.7, 3), 22), ("pcs2", (-17, -34.5, 0), 23), ("ledB", (-40, -40, 1), 16), ("psb2", (-51.5, -29.7, -1), 21), ("washer3", (-61, -36, 3), 19)]
    for lst, x in ((rt, Rr), (lf, L)):
        q = sorted(((f(n, p), no) for n, p, no in lst), key=lambda t: -t[0][1])
        ys = [t[0][1] for t in q]
        d = 8.2
        for _ in range(400):                              # spread the balloons down the margin, close to their parts
            for i in range(len(ys) - 1):
                if ys[i] - ys[i + 1] < d:
                    m = (ys[i] + ys[i + 1]) / 2
                    ys[i], ys[i + 1] = m + d / 2, m - d / 2
            ys = [min(max(v, 16), H - 16) for v in ys]
        for (t, no), y in zip(q, ys):
            s.balloon(t, (x, y), no, r=3.3, h=2.4)
    rows = item_rows()
    x = W - M - 199
    s.table(x, M + s.TBH, [("ITEM", 11, "c"), ("QTY", 10, "c"), ("DESCRIPTION", 62, "l"), ("MATERIAL / PART", 98, "l"), ("g EACH", 18, "r")], rows, h=2.1, rh=5.35, up=True)
    s.text(x, H - M - 6.5, "PARTS LIST", 3.4)
    s.text(x, H - M - 12.5, "ITEMS 27 TO 30 ARE SHOWN ON SHEETS 4 TO 6, ITEMS 33 AND 34 ON SHEETS 7 AND 8. AR = AS REQUIRED.", 1.9)


from details import details, mould  # noqa: E402
from steps import steps_a, steps_b  # noqa: E402
from wiring import wiring, connectors, harness  # noqa: E402

SHEETS = [general, sections, exploded, wiring, connectors, harness, steps_a, steps_b, details, mould]


def main(pick, out):
    st = Set(out, len(SHEETS), **META)
    for i, f in enumerate(SHEETS, 1):
        if pick and i not in pick:
            continue
        st.n = i - 1
        f(st)
        print("sheet", i, f.__name__, flush=True)
    st.save()


if __name__ == "__main__":
    pick = [int(a) for a in sys.argv[1:] if a.isdigit()]
    out = next((a for a in sys.argv[1:] if a.endswith(".pdf")), "build/set.pdf")
    main(pick, out)
