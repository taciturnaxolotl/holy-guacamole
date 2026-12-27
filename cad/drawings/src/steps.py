"""Sheets 7 and 8: the assembly sequence, twelve steps."""
import numpy as np

from common import P, names, parts
from hlr import Scene, iso
from sheet import H, HAIR, M, MED, THIN, W

CW, X0 = (W - 2 * M) / 3, M
WHEELS = names("motor*", "hub*", "wheel*", "brg*", "ws*")
BOARD = names("pcb", "c_*")


def spread(ys, d, lo, hi):
    """move a sorted list of balloon heights apart, keeping each close to its part"""
    for _ in range(300):
        for i in range(len(ys) - 1):
            if ys[i] - ys[i + 1] < d:
                m = (ys[i] + ys[i + 1]) / 2
                ys[i], ys[i + 1] = m + d / 2, m - d / 2
        ys = [min(max(v, lo), hi) for v in ys]
    return ys


def step(s, col, top, n, title, text, view, sets, marks, axes=(), light=(), box=(104, 72), cap=.52, h=108):
    """one cell. sets = [(names, offset)], marks = [(part, model point, item)], axes = [(point, offset)]"""
    x = X0 + col * CW
    s.text(x + 5, top - 10, str(n), 5.2), s.text(x + 5 + s.width(str(n), 5.2) + 3, top - 9.2, title, 3)
    R, off = iso(*view), {}
    for ns, o in sets:
        for k in names(*ns) if isinstance(ns, tuple) else ns:
            off[k] = np.asarray(o, float)
    V = np.vstack([(P[k]["V"][::7] + o) @ R.T for k, o in off.items()])[:, :2]
    lo, hi = V.min(0), V.max(0)
    k = min(cap, *(np.array(box) / (hi - lo)))
    cx, cy = x + CW / 2, top - 14 - box[1] / 2
    ox, oy = np.array([cx, cy]) - (lo + hi) / 2 * k
    sc = Scene([(q, P[q], o) for q, o in off.items()], R, k, jump=2, light=light)
    f = s.scene(sc, ox, oy, heavy=.34, thin=.12)
    for p, o in axes:
        a, b = f(p), f(np.asarray(p, float) + o)
        s.line(*a, *b, w=HAIR, dash=(3, .9, .9, .9))
    tips = [(f(np.asarray(p, float) + off[q]), no) for q, p, no in marks]
    for left in (True, False):
        g = sorted((t for t in tips if (t[0][0] < cx) == left), key=lambda t: -t[0][1])
        bx = x + 9 if left else x + CW - 9
        for (t, no), y in zip(g, spread([t[0][1] for t in g], 7.4, top - 14 - box[1], top - 18)):
            s.balloon(t, (bx, y), no, r=3, h=2.2)
    y = top - 14 - box[1] - 7.5
    for t in text:
        for l in s.wrap(t, CW - 10, 2.0):
            s.text(x + 5, y, l, 2.0)
            y -= 3.5
    if y < top - h - .5:
        print("  step", n, "text overruns by", round(top - h - y, 1))


def grid(s, y1, y2):
    for i in (1, 2):
        s.line(X0 + i * CW, y1, X0 + i * CW, H - M, w=THIN)
    s.line(M, y2, W - M, y2, w=THIN), s.line(M, y1, W - M, y1, w=THIN)


UP, DN = (-58, 27), (-58, -30)
TOP1, TOP2, BASE = H - M, H - M - 110, H - M - 220
RING_BOLTS = [(59.3 * np.sign(c), 34.3 * d) for c, d in ((1, 1), (-1, 1), (-1, -1), (1, -1))]


def steps_a(st):
    s = st.sheet("ASSEMBLY SEQUENCE, STEPS 1 TO 6", "NTS", "HG-34H-07")
    grid(s, BASE, TOP2)
    step(s, 0, TOP1, 1, "INSERTS, LOWER HALF", ["TURN ITEM 1 OVER. SET 4 \u00d7 ITEM 22 IN THE RIM AND 4 \u00d7 ITEM 24 IN THE BOARD LEDGES WITH A SOLDERING IRON. FINISH FLUSH OR JUST BELOW.", "REAM BOTH BEARING SEATS TO \u00d812.0."],
         DN, [(("lower",), (0, 0, 0)), (("inb*", "inp*"), (0, 0, -34))], [("lower", (20, -68, 4), 1), ("inb2", (-51.5, -29.7, .6), 22), ("inb3", (51.5, -29.7, .6), 22), ("inp3", (17, -34.5, 2.6), 24)],
         [((x * 51.5, y * 29.7, 0), (0, 0, -32)) for x in (1, -1) for y in (1, -1)] + [((x, y, 0), (0, 0, -30)) for x, y in ((16.6, 34.5), (-16.6, 34.5), (17, -34.5), (-17, -34.5))])
    step(s, 1, TOP1, 2, "INSERTS, UPPER HALF", ["SET 4 \u00d7 ITEM 22 FLUSH WITH THE TOP FACE AND 6 \u00d7 ITEM 20 ON THE SPOT FACES FOR THE RING BOLTS.", "KEEP THE M3 INSERTS SQUARE. THE RING BOLTS PULL ON THEM."],
         UP, [(("upper",), (0, 0, 0)), (("int*", "nut*"), (0, 0, 34))], [("upper", (30, -65, 24), 2), ("int3", (51.5, -29.7, 26), 22), ("nut5", (59.3, -34.3, 22), 20), ("nut4", (0, -68.5, 22), 20), ("int2", (-51.5, -29.7, 26), 22)],
         [((x, y, 25), (0, 0, 28)) for x, y in RING_BOLTS + [(0, -68.5), (0, 68.5)]] + [((x * 51.5, y * 29.7, 28.4), (0, 0, 29)) for x in (1, -1) for y in (1, -1)])
    r = lambda *n: names(*n)
    step(s, 2, TOP1, 3, "MOTORS AND WHEELS", ["ON THE BENCH: HUB TO MOTOR CAN WITH 3 \u00d7 ITEM 26, THEN PUSH ITEM 10 ONTO THE HUB STUB.", "DROP EACH UNIT INTO ITEM 1, LEADS IN THE CHANNEL. FIT 4 \u00d7 ITEM 25 PER MOTOR FROM INSIDE THE BAY."],
         UP, [(("lower", "motorL", "hubL", "wheelL", "brgL", "wsL*"), (0, 0, 0)), (("msL*",), (14, 0, 0)), (("motorR",), (0, 0, 52)), (("hubR", "wheelR"), (24, 0, 52)), (("wsR*",), (42, 0, 52)), (("brgR",), (46, 0, 52))],
         [("motorR", (40, -12, 20), 7), ("wsR0", (55, 6, 14.5), 26), ("brgR", (67, -4, 18), 10), ("hubR", (56, -9, 14.5), 8), ("wheelR", (57, -19, 8), 9), ("msL0", (-20.5, -6.7, 21), 25), ("lower", (30, -66, 8), 1)],
         [])
    step(s, 0, TOP2, 4, "BOTTOM HEADING LED", ["STICK ITEM 33 (0.3 FOAM) TO THE BACK OF ITEM 16. PRESS IT INTO THE SW POCKET FROM BELOW, LEDS FACING OUT.", "LEAD THROUGH THE SW CHANNEL TO THE BOARD BAY."],
         DN, [(("lower",), (0, 0, 0)), (WHEELS, (0, 0, 0)), (("ledB",), (0, 0, -36))], [("ledB", (-40, -40, .6), 16), ("lower", (20, -68, 4), 1)], [((-34.5, -34.5, 0), (0, 0, -34))])
    step(s, 1, TOP2, 5, "LINERS AND WEAPON RING", ["PUSH AN ITEM 6 INTO EACH OF THE 6 NOTCHES. PICK THE FIT FROM SHEET 9.", "LOWER ITEM 5 ON WITH THE STEEP TOOTH FACES LEADING CLOCKWISE, SEEN FROM ABOVE. DO NOT TURN IT OVER."],
         UP, [(("lower",), (0, 0, 0)), (WHEELS, (0, 0, 0)), (("liner",), (0, 0, 40)), (("ring",), (0, 0, 74))], [("ring", (76, -14, 14), 5), ("liner", (60, -40, 14), 6), ("lower", (30, -66, 8), 1), ("liner", (-60, -40, 14), 6)])
    step(s, 2, TOP2, 6, "UPPER HALF AND RING BOLTS", ["PASS THE LED LEAD THROUGH, THEN CLOSE ITEM 2 OVER THE RING. FIT 6 \u00d7 ITEM 18 WITH ITEM 19 FROM BELOW, 2 mm KEY.", "TIGHTEN IN A STAR PATTERN TO 0.3 N\u00b7m. SPIN BOTH WHEELS BY HAND: NO RUB."],
         (-58, 20), [(("lower", "liner", "ring"), (0, 0, 0)), (WHEELS, (0, 0, 0)), (("upper",), (0, 0, 48)), (("washer*",), (0, 0, -34)), (("bolt*",), (0, 0, -40))],
         [("upper", (40, -58, 24), 2), ("ring", (75, -20, 14), 5), ("bolt5", (59.3, -34.3, 8), 18), ("washer3", (-59.3, -37, 3), 19), ("lower", (-30, -66, 8), 1)], box=(104, 64))
    s.text(M + 5, BASE - 6, "TOOLS FOR THE WHOLE SEQUENCE", 2.6)
    T = [("HEX KEYS", "1.5 mm (M2.5, M2 WAFER), 2 mm (M3 BUTTON), 2.5 mm L-KEY (MOTOR SCREWS), 3/32 IN (POWER SWITCH). M2 BUTTON SCREWS: KEY TO SUIT."),
         ("BENCH", "SOLDERING IRON WITH INSERT TIPS, 12.0 REAMER, 0.3 N\u00b7m TORQUE DRIVER, SCALE TO 0.1 g, MULTIMETER."),
         ("CONSUMABLES", "SOLDER, HEAT SHRINK, EPOXY, CONFORMAL COAT, VHB TAPE, FOAM TAPE (0.3, 1.1, 1.2), ISOPROPYL ALCOHOL.")]
    y = BASE - 11.5
    for a, b in T:
        s.text(M + 5, y, a, 2.0)
        for l in s.wrap(b, 218, 2.0):
            s.text(M + 32, y, l, 2.0)
            y -= 3.6
        y -= .9


def steps_b(st):
    s = st.sheet("ASSEMBLY SEQUENCE, STEPS 7 TO 12", "NTS", "HG-34H-08")
    grid(s, BASE, TOP2)
    FR = names("lower", "upper", "ring") + WHEELS + names("bolt*", "washer*")
    step(s, 0, TOP1, 7, "TOP LED AND RECEIVER", ["ITEM 16 WITH ITEM 33 INTO THE TOP SW POCKET, LEAD DOWN THE SW CORNER. SPLICE BOTH LED LEADS INTO ONE 2 PIN PLUG.", "ITEM 15 ON VHB TAPE (ITEM 34) IN THE S POCKET, ANTENNA END TO THE S. SOLDER WIRES 11 TO 14 TO IT FIRST."],
         UP, [(FR, (0, 0, 0)), (("ledT", "rx"), (0, 0, 34))], [("ledT", (-40, -40, 28), 16), ("rx", (3, -52, 27), 15), ("upper", (40, -58, 24), 2)], [((-34.5, -34.5, 28), (0, 0, 32)), ((0, -50, 26), (0, 0, 32))])
    step(s, 1, TOP1, 8, "POWER SWITCH AND USB PORT", ["ITEM 14 INTO THE N SOCKET WITH FOAM TAPE, HEX UP. ITEM 17 INTO THE CHIMNEY BESIDE IT, RIBBON DOWN AND UNDER THE N LEDGE.", "SOLDER THE SWITCH PIGTAIL (ITEM 27) FIRST."],
         (52, 27), [(FR, (0, 0, 0)), (("switch",), (0, 0, 40)), (("usbf",), (0, 0, 40))], [("switch", (-6, 56, 24), 14), ("usbf", (10, 56, 25), 17), ("upper", (40, 58, 24), 2)], [((-5, 52, 28), (0, 0, 28)), ((6.7, 53, 28), (0, 0, 33))])
    step(s, 2, TOP1, 9, "BOARD AND ESC", ["SOLDER WIRES 5 TO 10 AND THE BULLETS FIRST. SLIDE ITEM 12 DOWN ITS SLOT FROM THE TOP WHILE ITEM 11 COMES UP FROM BELOW.", "4 \u00d7 ITEM 23. EPOXY FILLET ON EACH J1 JOINT."],
         (-58, 22), [(FR, (0, 0, 0)), (names("switch", "usbf", "ledT", "rx"), (0, 0, 0)), (("esc",), (0, 0, 42)), (BOARD, (0, 0, -78)), (("pcs*",), (0, 0, -100))],
         [("esc", (10, -38, 20), 12), ("c_J6", (16, -14, 9), 11), ("pcs3", (17, -34.5, 0), 23), ("upper", (40, -58, 24), 2), ("ring", (75, -20, 14), 5)], [((0, -37.7, 27), (0, 0, 21))])
    step(s, 0, TOP2, 10, "PLUG IN, BOTTOM PLATE", ["PLUG IN J5, J2, THE USB RIBBON AND 6 MOTOR BULLETS. TUG EACH ONE.", "CHECK FOR SHORTS: NO CONTINUITY BETWEEN VBUS AND GND. THEN ITEM 4 WITH 4 \u00d7 ITEM 21."],
         DN, [(FR, (0, 0, 0)), (BOARD + names("pcs*", "ledB", "esc"), (0, 0, 0)), (("bot",), (0, 0, -36)), (("psb*",), (0, 0, -58))], [("bot", (45, -30, 0), 4), ("psb2", (-51.5, -29.7, -1), 21), ("psb3", (51.5, -29.7, -1), 21)],
         [((x * 51.5, y * 29.7, -1), (0, 0, -54)) for x in (1, -1) for y in (1, -1)])
    BAY = names("ledT", "rx", "switch", "usbf", "esc", "g_B*", "w_ph*", "w_rx*", "w_sw*", "plug7", "w_escpwr*") + BOARD
    step(s, 1, TOP2, 11, "SWITCH LOOP AND BATTERY", ["SWITCH OFF, WEAPON RESTRAINT ON. ITEM 27 TO J7 (W). LOWER ITEM 13 IN, PLUG IT INTO J6 (E).", "TUCK THE BALANCE PLUG INTO THE GAP S OF THE PACK."],
         UP, [(FR, (0, 0, 0)), (BAY, (0, 0, 0)), (("battery", "plug6", "w_bat*"), (0, 0, 42))], [("battery", (8.5, 5, 18), 13), ("plug7", (-14, -18.6, 20), 27), ("upper", (40, -58, 24), 2)], [((0, 10, 27), (0, 0, 22))])
    step(s, 2, TOP2, 12, "PADS AND TOP PLATE", ["ITEM 31 ON THE PACK, ITEM 32 ON THE ESC EDGE. ITEM 3 WITH 4 \u00d7 ITEM 21.", "WEIGH, BALANCE WITH ITEM 35. POWER ON: 3/32 KEY THROUGH THE PLATE, HALF A TURN."],
         UP, [(FR, (0, 0, 0)), (BAY + names("battery", "plug6", "w_bat*"), (0, 0, 0)), (("batfoam", "escfoam"), (0, 0, 32)), (("top",), (0, 0, 62)), (("pst*",), (0, 0, 80))],
         [("top", (48, -30, 29.2), 3), ("pst3", (51.5, -29.7, 30), 21), ("batfoam", (8.5, 0, 28), 31), ("escfoam", (-14, -38, 28), 32), ("pst2", (-51.5, -29.7, 30), 21)], [((x * 51.5, y * 29.7, 29.2), (0, 0, 80)) for x, y in ((1, -1), (-1, -1))])
    s.notes(M + 5, BASE - 6, 248, ["FIRST POWER-UP WITH THE WHEELS OFF THE FLOOR AND THE RESTRAINT FITTED. CHECK THAT THE ROBOT TURNS CLOCKWISE SEEN FROM ABOVE.",
                                   "TO REACH THE MOTOR SCREWS: TOP PLATE OFF, BATTERY OUT. TO REACH THE BOARD: BOTTOM PLATE OFF.", "ITEM NUMBERS: SHEET 3. WIRE NUMBERS: SHEETS 4 AND 5."], h=2.0)
