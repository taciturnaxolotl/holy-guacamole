"""The drawing sheets. python sheets.py [numbers]: all of them, or just some while working on them."""
import math
import sys

import numpy as np

from common import P, inset, names, parts
from hlr import BOTTOM, FRONT, RIGHT, TOP, Scene, iso, thin_out, view
from sheet import HAIR, H, HEAVY, M, MED, THIN, W, Set

META = dict(design="K. KLUKAS", date="2026-12-30", project="HOLY GUACAMOLE", sub="1 LB MELTYBRAIN", chassis="V3.4H", board="REV 2", title="Holy Guacamole drawing set", author="Kieran Klukas")
NYL, NYU = (1.6, 45), (1.6, 135)

OUTSIDE = names("lower", "upper", "top", "bot", "ring", "wheel*", "hub*", "motor*", "brg*", "bolt*", "washer*", "nut*", "pst*", "psb*", "int*", "inb*", "switch", "usbf", "ledT", "ledB", "esc",
                "escfoam", "rx", "liner", "batfoam", "pcs*", "pcb")
ALL = [n for n in P if not n.startswith(("mould", "liner_"))]
WIRES = names("w_*")


def pol(r, a, z=0):
    return (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z)


# ---------------------------------------------------------------- 1
def general(st):
    s = st.sheet("GENERAL ARRANGEMENT", "3:4")
    k, cx, cy, fz = .75, 104, 182, 65
    f = s.scene(Scene(parts(OUTSIDE), TOP, k), cx, cy)
    g = s.scene(Scene(parts(OUTSIDE), FRONT, k), cx, fz - 14.5 * k)
    s.centre(cx, cy - 73, cx, cy + 73), s.centre(cx - 64, cy, cx + 64, cy)
    s.centre(cx, fz - 20, cx, fz + 19)
    # top view
    s.dim(f((1, 90, 0)), f((1, -90, 0)), cx + 94, "\u00d8180 OVER TEETH", "v")
    s.dim(f((-57.45, -30, 0)), f((57.45, -30, 0)), fz + 26, "114.9 WHEEL CENTERS", tpos=.27, h=2.2)
    for x in (-57.45, 57.45):
        s.centre(*f((x, -27, 0)), *f((x, 27, 0)))
    s.leader(f(pol(78, 146)), (cx - 60, cy + 54), ["\u00d8156", "RING"], side=-1, land=2)
    s.leader(f(pol(72.6, 214)), (cx - 58, cy - 50), ["\u00d8145.2", "FRAME"], side=-1, land=2)
    s.arc(cx, cy, 68.5 * k, 22, 98, HAIR, (6, 1.2, 1.2, 1.2))
    s.leader(f(pol(70.4, 31)), (cx + 48, cy + 58), ["6 \u00d7 M3 ON 137 B.C.", "EQUALLY SPACED"], h=2.3, land=2)
    s.leader(f(pol(61.6, -31)), (cx + 46, cy - 58), ["4 \u00d7 M2.5 ON 119 B.C.", "BOTH PLATES"], h=2.3, land=2)
    for n, p, e in (("POWER SWITCH", (-5, 52.8, 0), (-28, 66)), ("USB-C", (9, 54.6, 0), (26, 74))):
        s.leader(f(p), (cx + e[0], cy + e[1]), n, side=-1 if e[0] < 0 else 1, land=2)
    s.leader(f(pol(57, 225)), (cx - 48, cy - 66), ["HEADING LED", "TOP AND BOTTOM"], side=-1, land=2)
    s.arc(cx, cy, 24, 150, 34, 0.35)
    e = pol(24, 34)
    s.arrow(cx + e[0], cy + e[1], -58, 4, .8)
    s.text(cx, cy + 14.5, "SPINS CLOCKWISE", 2.3, "c", halo=True), s.text(cx, cy + 10.6, "SEEN FROM ABOVE", 2.0, "c", halo=True)
    for n, x, y in (("N", 0, 75), ("S", 0, -77.5), ("W", -68, -1.6), ("E", 68, -1.6)):
        s.text(cx + x, cy + y, n, 3.2, "c", halo=True)
    # front view
    s.dim(g((-56, 0, -6.5)), g((-56, 0, 35.5)), cx - 78, "\u00d842", "v")
    s.dim(g((-78, 0, 12.12)), g((-78, 0, 0)), cx - 69, "12.1", "v", out=True)
    s.dim(g((78, 0, 12.12)), g((78, 0, 16.88)), cx + 68, "4.76", "v", out=True)
    s.dim(g((72, 0, 0)), g((72, 0, 29)), cx + 80, "29", "v")
    s.view_label(cx, 38.5, "FRONT", h=2.8), s.view_label(26, 262, "TOP", h=2.8)


# ---------------------------------------------------------------- 2
def pictorial(st):
    s = st.sheet("PICTORIAL AND DATA", "NTS")
    s.scene(Scene(parts(OUTSIDE), iso(-62, 30), .95), 108, 207)
    s.scene(Scene(parts(OUTSIDE), iso(-62, -30), 0.5), 160, 139)
    s.text(160, 109, "UNDERSIDE", 2.3, "c")
    y = s.table(14, 148, [("", 30, "l"), ("", 62, "l")], [("CLASS", "ANTWEIGHT, 1 LB (454 g)"), ("WEIGHT FROM CAD", "455 g + 3.2 g BALANCE WEIGHT"), ("BATTERY", "3S LiHV 380 mAh, 13.05 V FULL"), ("MOTORS", "2 \u00d7 D2822 1100 KV, DIRECT DRIVE"),
                                                       ("RADIO", "ELRS 2.4 GHz"), ("SPIN SPEED", "4000 RPM")], h=2.2, rh=5.4, head=False)
    s.notes(14, y - 8, 180, [
        "N IS THE SWITCH AND USB END. N, S, E AND W ARE AS SEEN FROM ABOVE.",
        "WHEELS STICK OUT 6.5 TOP AND BOTTOM. IT DRIVES EITHER WAY UP.",
        "STEEP SIDE OF EACH TOOTH LEADS. THE RING, BOTH MOTORS AND ROBOT_SPIN IN THE FIRMWARE HAVE TO MATCH.",
        "CAD WEIGHT IS OVER THE LIMIT. WEIGH EVERYTHING BEFORE CLOSING UP.",
        "WEAPON LOCK ON BEFORE THE BATTERY GOES IN.",
    ], h=2.3)


# ---------------------------------------------------------------- 3
def sections(st):
    s = st.sheet("SECTIONS A-A AND B-B", "1:1")
    whole = names("motor*", "battery", "bolt*", "ms*", "ws*", "pst*", "psb*", "pcs*", "w_*", "c_*", "g_*", "plug*", "switch", "esc", "rx", "usbf")
    pp = [n for n in ALL if n not in ("mould",)]
    ht = {"lower": NYL, "upper": NYU, "ring": (.8, 45), "hubL": (1, 135), "hubR": (1, 135), "wheelL": (1, 30, 1), "wheelR": (1, 30, 1), "pcb": (.7, 45), "batfoam": (.9, 20, 1), "liner": (.6, 20, 1), "brgL": (.5, 45), "brgR": (.5, 45),
          **{n: (.6, 60) for n in names("nut*", "int*", "inb*", "inp*")}}
    solid = ("top", "bot", "escfoam", "ledT", "ledB")
    cut = [n for n in pp if n not in whole]
    # A-A, from the S
    ox, oy, mid = 108, 214, lambda x: 108 + (x - 216) * .53
    a = [n for n in pp if not n.startswith(("w_", "ms", "bolt", "washer")) and n not in ("ledT", "ledB")]
    f = s.scene(Scene(parts(a), FRONT, 1, dmax=0.013, cut=cut, whole=names("motor*", "battery"), jump=1.6, pxmm=28), ox, oy - 14.5, heavy=0.3, thin=0.15, hatches=ht, solid=solid, thick_cap=.4)
    s.centre(ox, oy - 25, ox, oy + 25), s.centre(ox - 82, oy, ox + 82, oy)
    B = lambda q, c, n, **k: s.balloon(f(q), (mid(c[0]), c[1]), n, r=3.2, h=2.3, **k)
    T, Bm = 250, 180
    for q, x, n in (((-70.6, 0, 21.8), 62, 2), ((-59, 0, 34), 88, 9), ((-65.3, 0, 19.9), 113, 10), ((-49.5, 0, 14.6), 138, 7), ((-24.5, 0, 24), 166, 2), ((-3, 0, 28.8), 205, 3), ((6.5, 0, 27), 226, 31), ((5, 0, 20), 246, 13),
                    ((59, 0, 5), 318, 8)):
        if n == 8:
            continue
        B(q, (x, T if n != 2 or x != 62 else T), n, dot=n in (2, 7, 9, 13))
    for q, x, n, d in (((-76, 0, 14), 40, 5, 1), ((-70.6, 0, 7.4), 62, 1, 1), ((-61.6, 0, 27.5 - 26), 88, 8, 1), ((-16, 0, 6), 176, 11, 1), ((16, 0, 1.7), 246, 11, 0), ((20, 0, 0.2), 268, 4, 0)):
        if n == 11 and x == 176:
            continue
        B(q, (x, Bm), n, dot=bool(d))
    s.dim(f((63.6, 0, 20.5)), f((63.6, 0, 8.5)), 195, "\u00d812", "v")
    s.dim(f((58, 0, 35.5)), f((58, 0, -6.5)), 202, "\u00d842", "v")
    s.dim(f((51.45, 0, 35)), f((62.45, 0, 35)), 243, "11", "h", out=True)
    s.view_label(ox, 171, "SECTION A-A", h=3)
    # B-B, from the E
    ox, oy = 108, 126
    b = [n for n in pp if not n.startswith("w_") and n not in ("ledT", "ledB")]
    f = s.scene(Scene(parts(b), RIGHT, 1, dmax=0.013, cut=cut, whole=names("battery", "bolt*", "esc", "rx"), jump=1.6, pxmm=28), ox, oy - 14.5, heavy=0.3, thin=0.15, hatches=ht, solid=solid, thick_cap=.4)
    s.centre(ox, oy - 19, ox, oy + 19)
    T, Bm = 158, 94
    for q, x, n, d in (((0, -83, 14), 38, 5, 1), ((0, -68.5, 22), 78, 20, 1), ((0, -50, 27), 118, 15, 1), ((0, -37.7, 20), 146, 12, 1), ((0, -27.5, 24), 166, 33, 1), ((0, 10, 20), 240, 13, 1), ((0, 72, 24), 372, 2, 1)):
        if n == 33:
            continue
        s.balloon(f(q), (mid(x), T), n, r=3.2, h=2.3, dot=bool(d))
    for q, x, n, d in (((0, -68.5, 2), 66, 18, 1), ((0, -66, 14.5), 96, 6, 0), ((0, -26, 1.7), 150, 11, 1), ((0, -12, .2), 180, 4, 0), ((0, 45, 4), 262, 1, 1)):
        if n == 6:
            continue
        s.balloon(f(q), (mid(x), Bm), n, r=3.2, h=2.3, dot=bool(d))
    s.text(ox - 94, oy - 1, "S", 3.2, "c"), s.text(ox + 94, oy - 1, "N", 3.2, "c")
    s.view_label(ox, 85, "SECTION B-B", h=3)
    # key plan
    kx, ky = 44, 58
    s.scene(Scene(parts(names("lower", "upper", "ring", "top", "wheel*")), TOP, .2, pxmm=40, minlen=.5), kx, ky, heavy=.18, thin=.1)
    s.line(kx - 20, ky, kx + 20, ky, w=.35, dash=(4, 1, 1, 1)), s.line(kx, ky - 20.5, kx, ky + 20.5, w=.35, dash=(4, 1, 1, 1))
    for x in (-20, 20):
        s.section_arrow(kx + x, ky, (0, 1), "A", 5), s.text(kx + x + (3 if x > 0 else -3), ky + 2, "A", 2.8, "c")
    for y in (-20.5, 20.5):
        s.section_arrow(kx, ky + y, (-1, 0), "B", 5), s.text(kx - 8.5, ky + y - 1.4, "B", 2.8, "c")
    s.notes(78, 70, 122, [
        "PART NUMBERS ARE ON SHEET 5.",
        "MOTORS, BATTERY, ESC, RECEIVER AND SCREWS ARE NOT CUT. WIRES ARE LEFT OUT.",
        "REAM THE BEARING SEATS IN 1 AND 2 TO \u00d812.0. THEY PRINT AT \u00d811.8.",
    ], h=2.2)


# ---------------------------------------------------------------- 4, 5
def item_rows():
    v = lambda n, d: abs(volume(n)) / 1000 * d
    r = [("1", "1", "FRAME, LOWER HALF", "MJF PA11", f"{v('lower', 1.05):.1f}"), ("2", "1", "FRAME, UPPER HALF", "MJF PA11", f"{v('upper', 1.05):.1f}"), ("3", "1", "PLATE, TOP", "MJF PA11, 0.8", f"{v('top', 1.05):.1f}"),
         ("4", "1", "PLATE, BOTTOM", "MJF PA11, 0.8", f"{v('bot', 1.05):.1f}"), ("5", "1", "WEAPON RING", "AR550 PLATE, 3/16 IN (4.76)", f"{v('ring', 7.85):.0f}"), ("6", "6", "EAR LINER", "TPU, PRINTED. 3 FITS, SEE SHEET 17", "0.1"),
         ("7", "2", "MOTOR, BRUSHLESS OUTRUNNER", "PALM BEACH BOTS D2822 1100KV", "44"), ("8", "2", "WHEEL HUB", "MJF PA11", "5.3"), ("9", "2", "TREAD", "VYTAFLEX 40, CAST ON 8, SEE SHEET 19", "4.8"),
         ("10", "2", "BEARING", "MR128, 8 \u00d7 12 \u00d7 3.5", "1.3"), ("11", "1", "CARRIER BOARD ASSEMBLY", "REV 2, 40 \u00d7 76 \u00d7 1.6, WITH XIAO RP2350", "12"), ("12", "1", "ESC, DUAL BRUSHLESS", "REPEAT ROBOTICS AM32", "6"),
         ("13", "1", "BATTERY", "GNB 3S 380 mAh LiHV, 55 \u00d7 16 \u00d7 18, XT30-F", "32"), ("14", "1", "POWER SWITCH", "FINGERTECH MINI, 3/32 IN HEX", "2.2"), ("15", "1", "RECEIVER", "BETAFPV ELRS LITE 2.4 GHz, FLAT ANTENNA", "0.5"),
         ("16", "2", "HEADING LED", "TINYSLED, ORANGE", "0.4"), ("17", "1", "USB-C EXTENSION", "FLAT RIBBON, SLIM MALE END, PANEL SOCKET", "1.5"),
         ("18", "6", "SCREW, BUTTON HEAD", "M3 \u00d7 20, TITANIUM", ""), ("19", "6", "WASHER", "M3, \u00d87 \u00d7 0.5, DIN 125", ""), ("20", "6", "INSERT, HEAT-SET", "M3 \u00d7 5.7, BRASS", ""),
         ("21", "8", "SCREW, BUTTON HEAD", "M2.5 \u00d7 6", ""), ("22", "8", "INSERT, HEAT-SET", "M2.5 \u00d7 5, BRASS", ""), ("23", "4", "SCREW, WAFER HEAD", "M2 \u00d7 4", ""), ("24", "4", "INSERT, HEAT-SET", "M2 \u00d7 3, BRASS", ""),
         ("25", "8", "SCREW, SOCKET HEAD CAP", "M3 \u00d7 6", ""), ("26", "6", "SCREW, BUTTON HEAD", "M2 \u00d7 5", ""), ("27", "1", "PLUG, SWITCH LOOP", "XT30 MALE, CABLE", ""), ("28", "2", "PLUG AND LEADS", "JST-GH, 4 PIN", ""),
         ("29", "1", "PLUG AND LEADS", "JST-GH, 2 PIN", ""), ("30", "6", "BULLET CONNECTOR, PAIR", "2 mm", ""), ("31", "1", "PAD, BATTERY TOP", "FOAM, 3.2 \u00d7 16 \u00d7 42", ""), ("32", "1", "PAD, ESC TOP EDGE", "FOAM, 1.1", ""),
         ("33", "2", "PAD, HEADING LED", "FOAM, 0.3", ""), ("34", "1", "PAD, RECEIVER", "VHB TAPE, 0.4", ""), ("35", "\u2013", "BALANCE WEIGHT", "ABOUT 3.2 g AT R 44", ""), ("36", "2", "PAD, BATTERY SIDE", "FOAM, 0.9 \u00d7 18 \u00d7 55", "")]
    return r


def volume(n):
    g = P[n]
    a, b, c = (g["V"][g["F"][:, k]] for k in range(3))
    return np.einsum("ij,ij->i", a, np.cross(b, c)).sum() / 6


def exploded(st):
    s = st.sheet("EXPLODED VIEW", "NTS")
    R = iso(-58, 24)
    z = {}
    def put(dz, *n, dx=0, dy=0):
        for k in names(*n):
            z[k] = (dx, dy, dz)
    put(0, "lower"), put(-26, "inb*", "inp*"), put(-52, "pcb", "c_*"), put(-80, "ledB"), put(-104, "bot"), put(-122, "psb*"), put(-72, "pcs*")
    put(-140, "bolt*"), put(-136, "washer*")
    put(52, "ring")
    for i in range(6):
        z[f"liner_{i}"] = tuple(inset(i, 11) + (0, 0, 52))
    for a, k in ((1, "R"), (-1, "L")):
        put(88, f"motor{k}"), put(88, f"hub{k}", f"wheel{k}", dx=a * 24), put(88, f"brg{k}", dx=a * 42), put(88, f"ws{k}*", dx=a * 40), put(88, f"ms{k}*", dx=-a * 14)
    put(140, "upper"), put(166, "nut*", "int*")
    put(190, "battery", "esc", "rx", "ledT"), put(196, "switch", "usbf", dx=14, dy=26)
    z["batfoam"] = (0, 0, 200)
    z["escfoam"] = (0, 0, 200)
    put(244, "top"), put(260, "pst*")
    ns = list(z)
    sc = thin_out(Scene([(n, P[n], z[n]) for n in ns], R, 0.52, jump=2), gap=.4, keep=[n for n in ns if n not in ("board", "lower", "upper")])
    ox, oy = 108, 119
    f0 = s.scene(sc, ox, oy, heavy=.36, thin=.13)
    f = lambda n, q: f0(np.asarray(q, float) + z[n])
    L, Rr = 20, 196
    def b(n, q, c, no, dot=False):
        s.balloon(f(n, q), c, no, dot=dot, r=3.3, h=2.4)
    rt = [("pst3", (51.5, -29.8, 30), 21), ("top", (45, -36, 29.2), 3), ("batfoam", (8, 0, 28.4), 31), ("usbf", (11, 53, 26), 17), ("switch", (-2, 52, 28), 14), ("wsR0", (55, 6, 14.5), 26), ("battery", (8.5, 5, 14), 13), ("int0", (51.5, 29.7, 25), 22), ("nut0", (59.3, 34, 25), 20),
          ("upper", (68, -20, 26), 2), ("brgR", (66, -5, 11), 10), ("wheelR", (57, -20, 11), 9), ("ring", (76, -14, 14), 5), ("liner_5", (57.5, -33.2, 14), 6), ("lower", (70, -22, 9), 1), ("inp3", (17, -34.5, 4), 24),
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
            ys = [min(max(v, 38), H - 16) for v in ys]
        for (t, no), y in zip(q, ys):
            s.balloon(t, (x, y), no, r=3.3, h=2.4)


def partslist(st):
    s = st.sheet("PARTS LIST", "NONE")
    y = s.table(M + 4, 262, [("NO.", 10, "c"), ("QTY", 10, "c"), ("PART", 60, "l"), ("MATERIAL / TYPE", 92, "l"), ("g EACH", 17, "r")], item_rows(), h=2.2, rh=5.6)
    s.text(M + 4, y - 6, "27 TO 30 ARE ON SHEETS 6 TO 12. 33, 34 AND 36 ARE IN STEPS 4, 7 AND 11. WEIGHTS ARE FROM THE CAD.", 2.1)


from details import casting, details, mould, ring  # noqa: E402
from steps import steps_a, steps_b, steps_c  # noqa: E402
from wiring import board, connectors, esc_bay, routes_power, routes_signal, wires, wiring  # noqa: E402

SHEETS = [general, pictorial, sections, exploded, partslist, wiring, board, connectors, wires, routes_power, routes_signal, esc_bay, steps_a, steps_b, steps_c, ring, details, mould, casting]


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
    if pick:
        main(pick, out)
    else:  # the whole set: a few sheets at a time, then joined in order
        import tempfile
        from concurrent.futures import ProcessPoolExecutor
        import pymupdf
        with tempfile.TemporaryDirectory() as d, ProcessPoolExecutor(4) as ex:
            fs = [f"{d}/{i}.pdf" for i in range(1, len(SHEETS) + 1)]
            list(ex.map(main, [[i] for i in range(1, len(SHEETS) + 1)], fs))
            doc = pymupdf.open()
            for f in fs:
                doc.insert_pdf(pymupdf.open(f))
            doc.set_metadata(pymupdf.open(fs[0]).metadata)
            doc.save(out, garbage=4, deflate=True)
