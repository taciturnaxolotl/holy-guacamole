"""Sheets 13 to 15: the assembly sequence, twelve steps."""
import numpy as np

from common import P, inset, names, parts
from hlr import Scene, crop, iso, thin_out
from sheet import H, HAIR, M, THIN, W

CW, X0 = (W - 2 * M) / 2, M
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


def step(s, col, top, n, title, text, view, sets, marks, axes=(), light=(), box=(76, 70), cap=.45, h=119, new=(), near=None):
    """one cell. sets = [(names, offset)], marks = [(part, model point, item)], axes = [(point, offset)].
    Moved parts and the ones in new are drawn bold, the rest light. near = (model point, scale) draws a close-up around that point."""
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
    clip = None
    if near:
        k = near[1]
        ox, oy = np.array([cx, cy]) - (R[:2] @ np.asarray(near[0], float)) * k
        clip = (cx - ox - box[0] / 2, cy - oy - box[1] / 2, cx - ox + box[0] / 2, cy - oy + box[1] / 2)
    sc = Scene([(q, P[q], o) for q, o in off.items()], R, k, jump=2, light=light, clip=clip)
    if near:
        crop(sc)
        s.rect(cx - box[0] / 2, cy - box[1] / 2, *box, THIN)
    fresh = [q for q, o in off.items() if np.any(o)] + names(*new)
    thin_out(sc, keep=fresh)
    size = {q: np.ptp(P[q]["V"] @ R.T, axis=0)[:2].max() * k for q in fresh}
    f = s.scene(sc, ox, oy, heavy=.5, thin=.22, weights={q: (.32, .2) for q in fresh if size[q] < 6}, back=[q for q in off if q not in fresh])
    for p, o in axes:
        a, b = f(p), f(np.asarray(p, float) + o)
        s.line(*a, *b, w=THIN, dash=(3, .9, .9, .9))
        if near:                                          # where it goes
            s.arrow(*a, np.degrees(np.arctan2(a[1] - b[1], a[0] - b[0])), 3.2, .7)
    tips = [(f(np.asarray(p, float) + off[q]), no) for q, p, no in marks]
    for left in (True, False):
        g = sorted((t for t in tips if (t[0][0] < cx) == left), key=lambda t: -t[0][1])
        bx = x + 7 if left else x + CW - 7
        for (t, no), y in zip(g, spread([t[0][1] for t in g], 7.4, top - 14 - box[1], top - 18)):
            s.balloon(t, (bx, y), no, r=3, h=2.2)
    y = top - 14 - box[1] - 7.5
    for t in text:
        for l in s.wrap(t, CW - 9, 2.1):
            s.text(x + 5, y, l, 2.1)
            y -= 3.6
    if y < top - h - .5:
        print("  step", n, "text overruns by", round(top - h - y, 1))


UP, DN = (-58, 27), (-58, -30)
TOP1, TOP2 = H - M, H - M - 119
RING_BOLTS = [(59.3 * np.sign(c), 34.3 * d) for c, d in ((1, 1), (-1, 1), (-1, -1), (1, -1))]


def page(st, title):
    s = st.sheet(title, "NTS")
    s.line(X0 + CW, M + s.TBH, X0 + CW, H - M, w=THIN), s.line(M, TOP2, W - M, TOP2, w=THIN)
    return s


FR = names("lower", "upper", "ring") + WHEELS + names("bolt*", "washer*")
Z = (0, 0, 0)


def steps_a(st):
    s = page(st, "ASSEMBLY, STEPS 1 TO 4")
    step(s, 0, TOP1, 1, "INSERTS, LOWER HALF", ["TURN THE LOWER HALF (1) OVER. MELT IN FOUR M2.5 INSERTS (22) AROUND THE RIM AND FOUR M2 INSERTS (24) IN THE BOARD LEDGES, ALL FLUSH.", "REAM BOTH BEARING SEATS TO \u00d812.0."],
         DN, [(("lower",), Z), (("inb*", "inp*"), (0, 0, -34))], [("lower", (20, -68, 4), 1), ("inb2", (-51.5, -29.7, .6), 22), ("inb3", (51.5, -29.7, .6), 22), ("inp3", (17, -34.5, 2.6), 24)],
         [((x * 51.5, y * 29.7, 0), (0, 0, -32)) for x in (1, -1) for y in (1, -1)] + [((x, y, 0), (0, 0, -30)) for x, y in ((16.6, 34.5), (-16.6, 34.5), (17, -34.5), (-17, -34.5))])
    step(s, 1, TOP1, 2, "INSERTS, UPPER HALF", ["MELT IN FOUR M2.5 INSERTS (22) AND SIX M3 INSERTS (20), ALL FLUSH.", "KEEP THE M3 ONES STRAIGHT. THE RING BOLTS GO IN THEM."],
         UP, [(("upper",), Z), (("int*", "nut*"), (0, 0, 34))], [("upper", (30, -65, 24), 2), ("int3", (51.5, -29.7, 26), 22), ("nut5", (59.3, -34.3, 22), 20), ("nut4", (0, -68.5, 22), 20), ("int2", (-51.5, -29.7, 26), 22)],
         [((x, y, 25), (0, 0, 28)) for x, y in RING_BOLTS + [(0, -68.5), (0, 68.5)]] + [((x * 51.5, y * 29.7, 28.4), (0, 0, 29)) for x in (1, -1) for y in (1, -1)])
    step(s, 0, TOP2, 3, "MOTORS AND WHEELS", ["SCREW THE HUB (8) TO THE MOTOR (7) WITH THREE M2 \u00d7 8 (26) AND THREAD LOCK. IT MUST SIT FLAT ON THE BELL. PUSH THE BEARING (10) ON.", "SET IT IN THE FRAME WITH THE LEADS IN THEIR CHANNEL. PUT IN FOUR M3 \u00d7 6 (25) FROM THE INSIDE. SAME ON THE OTHER SIDE."],
         UP, [(("lower", "motorL", "hubL", "wheelL", "brgL", "wsL*"), Z), (("motorR",), (-6, 0, 44)), (("msR*",), (-22, 0, 44)), (("hubR", "wheelR"), (20, 0, 44)), (("wsR*",), (42, 0, 44)), (("brgR",), (54, 0, 44))],
         [("motorR", (34, -13, 6), 7), ("wsR0", (55, 6, 14.5), 26), ("brgR", (67, -4, 18), 10), ("hubR", (57, -4, 6), 8), ("wheelR", (57, -19, 8), 9), ("msR1", (20.5, 6.7, 21), 25), ("lower", (30, -66, 8), 1)], near=((62, -4, 34), .6))
    step(s, 1, TOP2, 4, "BOTTOM LED", ["STICK 0.3 FOAM (33) TO THE BACK OF THE LED (16) AND PRESS IT INTO ITS SLOT FROM BELOW, FACING OUT.", "RUN THE LEAD OUT THROUGH THE SW CHANNEL."],
         (-112, -42), [(("lower",), Z), (WHEELS, Z), (("ledB",), (0, 0, -26))], [("ledB", (-37.5, -31.5, .6), 16), ("lower", (-8, -68, 2), 1)], [((-34.5, -34.5, 0), (0, 0, -24))], near=((-26, -40, -6), .95))


def steps_b(st):
    s = page(st, "ASSEMBLY, STEPS 5 TO 8")
    step(s, 0, TOP1, 5, "LINERS AND RING", ["SLIDE A LINER (6) ONTO EACH OF THE SIX RING TABS. THE FITS ARE ON SHEET 17.", "SET THE RING (5) ON. SEEN FROM ABOVE, THE STEEP SIDE OF EACH TOOTH POINTS CLOCKWISE."],
         UP, [(("lower",), Z), (WHEELS, Z), (("ring",), (0, 0, 70)), *(((f"liner_{i}",), inset(i, 11) + (0, 0, 70)) for i in range(6))], [("ring", (76, -14, 14), 5), ("liner_3", (-57.5, -33.2, 14), 6), ("lower", (30, -66, 8), 1)])
    step(s, 1, TOP1, 6, "UPPER HALF", ["KEEP THE LED LEAD CLEAR AND CLOSE THE UPPER HALF (2). PUT IN SIX M3 \u00d7 20 (18) WITH WASHERS (19) FROM BELOW.", "TIGHTEN IN A CROSS PATTERN TO 0.3 N\u00b7m. CHECK THAT BOTH WHEELS TURN FREELY."],
         (-58, 20), [(("lower", "liner", "ring"), Z), (WHEELS, Z), (("upper",), (0, 0, 48)), (("washer*",), (0, 0, -34)), (("bolt*",), (0, 0, -40))],
         [("upper", (40, -58, 24), 2), ("ring", (75, -20, 14), 5), ("bolt5", (59.3, -34.3, 8), 18), ("washer3", (-59.3, -37, 3), 19), ("lower", (-30, -66, 8), 1)])
    step(s, 0, TOP2, 7, "TOP LED AND RECEIVER", ["FOAM (33) AND LED (16) IN THE TOP SLOT, LEAD DOWN THE SW CORNER. BOTH LEDS SHARE ONE 2 PIN PLUG (29).", "SOLDER WIRES 11 TO 14 TO THE RECEIVER (15). STICK IT DOWN WITH VHB (34), ANTENNA END TO THE S."],
         (-104, 44), [(FR, Z), (("ledT", "rx"), (0, 0, 26))], [("ledT", (-37.5, -31.5, 28), 16), ("rx", (4, -50, 27), 15), ("upper", (4, -68, 24), 2)], [((-34.5, -34.5, 28), (0, 0, 24)), ((0, -50, 26), (0, 0, 24))], near=((-14, -42, 36), .95))
    step(s, 1, TOP2, 8, "SWITCH AND USB PORT", ["SOLDER THE XT30 LEAD (27) TO THE SWITCH (14). FIT THE SWITCH IN THE N SOCKET WITH FOAM TAPE, HEX UP.", "THE USB PORT (17) GOES BESIDE IT. RUN THE RIBBON DOWN AND UNDER THE N LEDGE."],
         (76, 40), [(FR, Z), (("switch",), (0, 0, 30)), (("usbf",), (0, 0, 30))], [("switch", (-8, 50, 26), 14), ("usbf", (10, 53, 25), 17), ("upper", (24, 64, 24), 2)], [((-5, 48, 28), (0, 0, 17)), ((6.7, 53, 28), (0, 0, 22))], near=((0, 44, 36), .95))


def steps_c(st):
    s = page(st, "ASSEMBLY, STEPS 9 TO 12")
    step(s, 0, TOP1, 9, "BOARD AND ESC", ["SOLDER WIRES 5 TO 10 AND THE BULLETS (30) FIRST. SLIDE THE ESC (12) DOWN ITS SLOT WHILE THE BOARD (11) COMES UP FROM BELOW.", "SCREW THE BOARD IN WITH FOUR M2 \u00d7 4 (23). EPOXY OVER BOTH J1 JOINTS."],
         (-58, 22), [(FR, Z), (names("switch", "usbf", "ledT", "rx"), Z), (("esc",), (0, 0, 42)), (BOARD, (0, 0, -78)), (("pcs*",), (0, 0, -100))],
         [("esc", (10, -38, 20), 12), ("c_J6", (16, -14, 9), 11), ("pcs3", (17, -34.5, 0), 23), ("upper", (40, -58, 24), 2)], [((0, -37.7, 27), (0, 0, 21))])
    step(s, 1, TOP1, 10, "PLUGS AND BOTTOM PLATE", ["PLUG IN J2, J4, J5, USB AND THE SIX MOTOR BULLETS.", "CHECK WITH A METER THAT VBUS ISN'T SHORTED TO GND. SCREW ON THE BOTTOM PLATE (4) WITH FOUR M2.5 \u00d7 6 (21)."],
         DN, [(FR, Z), (BOARD + names("pcs*", "ledB", "esc"), Z), (("bot",), (0, 0, -36)), (("psb*",), (0, 0, -58))], [("bot", (45, -30, 0), 4), ("psb2", (-51.5, -29.7, -1), 21), ("psb3", (51.5, -29.7, -1), 21)],
         [((x * 51.5, y * 29.7, -1), (0, 0, -54)) for x in (1, -1) for y in (1, -1)])
    BAY = names("ledT", "rx", "switch", "usbf", "esc", "w_sw*", "plug7", "w_escpwr*") + BOARD
    step(s, 0, TOP2, 11, "BATTERY", ["SWITCH OFF, WEAPON LOCK ON. PLUG THE SWITCH (27) INTO J7 ON THE W SIDE.", "PUT FOAM (36) ON BOTH SIDES OF THE BATTERY (13). DROP IT IN WITH THE 18 SIDE UPRIGHT AND PLUG IT INTO J6 ON THE E SIDE. RUN THE BALANCE LEAD OVER THE SE CORNER AND STAND ITS PLUG N OF J6, A LITTLE LOW. TAPE OR FOAM THE PLUG TO THE BATTERY."],
         (-72, 42), [(FR, Z), (BAY, Z), (("battery", "plug6", "g_XH", "w_bat*", "w_bal*"), (0, 0, 30))], [("battery", (3, 21, 25.2), 13), ("plug7", (-16, -13, 22), 27), ("upper", (20, -66, 24), 2)], [((8, -21, 24), (0, 0, 14))], new=("plug7", "w_sw*"), near=((0, -8, 30), .68))
    step(s, 1, TOP2, 12, "TOP PLATE", ["PUT FOAM ON THE BATTERY (31) AND ESC (32). THE BATTERY FOAM STOPS 13 SHORT OF THE S END, TO CLEAR THE BALANCE LEAD. SCREW ON THE TOP PLATE (3) WITH FOUR M2.5 \u00d7 6 (21). WEIGH IT AND BALANCE IT.", "THE SWITCH TURNS ON WITH A 3/32 KEY, HALF A TURN. KEEP THE WHEELS OFF THE FLOOR THE FIRST TIME."],
         UP, [(FR, Z), (BAY + names("battery", "plug6", "g_XH", "w_bat*", "w_bal*"), Z), (("batfoam", "escfoam"), (0, 0, 24)), (("top",), (0, 0, 62)), (("pst*",), (0, 0, 80))],
         [("top", (48, -30, 29.2), 3), ("pst3", (51.5, -29.7, 30), 21), ("batfoam", (8.5, 0, 28), 31), ("escfoam", (-14, -38, 28), 32), ("pst2", (-51.5, -29.7, 30), 21)], [((x * 51.5, y * 29.7, 29.2), (0, 0, 80)) for x, y in ((1, -1), (-1, -1))])
