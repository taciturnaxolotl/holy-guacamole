"""Sheets 15 to 18: weapon ring, joint, wheel and screws, the tread mould and casting."""
import math

import numpy as np

from common import P, names, parts
from geom import tube
from hlr import FRONT, TOP, Scene, crop, iso
from sheet import HAIR
from steps import spread

NYL, NYU, RUB = (2.2, 45), (2.2, 135), (1.6, 30, 1)


def pol(r, a):
    return np.array([r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), 0])


def ring(st):
    s = st.sheet("WEAPON RING", "1:1")
    cx, cy = 110, 173
    f = s.scene(Scene(parts(["ring"]), TOP, 1), cx, cy, heavy=.45)
    s.centre(cx, cy - 93, cx, cy + 93), s.centre(cx - 84, cy, cx + 84, cy)
    s.arc(cx, cy, 68.5, 0, 360, HAIR, (6, 1.2, 1.2, 1.2))
    s.dim((cx + 1, cy + 90), (cx + 1, cy - 90), cx - 92, "\u00d8180", "v")
    for a, r, t, e in ((140, 78, "\u00d8156", (-66, 72)), (197, 73, "\u00d8146", (-40, -10))):
        q = f(pol(r, a))
        s.leader(q, (cx + e[0], cy + e[1]), t, side=-1 if a == 140 else 1, land=2)
    q = f(pol(68.5, 30) - (1.2, 1.2, 0))
    s.leader(q, (cx + 22, cy + 8), ["6 \u00d7 \u00d83.4 THRU", "ON \u00d8137 B.C."], land=2, side=1)
    s.arc(cx, cy, 57, 30, 90, HAIR), s.arrow(cx, cy + 57, 180), s.arrow(*f(pol(57, 30)), -60)
    s.line(cx, cy, *f(pol(63, 30)), w=HAIR, dash=(6, 1.2, 1.2, 1.2)), s.text(*(f(pol(57, 60)) - np.array([0, 1.2])), "60\u00b0", 2.5, "c", halo=True)
    s.arc(cx, cy, 34, 150, 34, .35), s.arrow(*f(pol(34, 34)), -58, 4, .8)
    s.text(cx, cy + 22, "SPIN, FROM ABOVE", 2.3, "c", halo=True)
    s.leader(f((3, 86, 0)), (cx + 20, cy + 91), "STEEP SIDE LEADS", side=1, land=2)
    s.leader(f(pol(76, -40)), (cx + 56, cy - 78), ["AR550 PLATE", "3/16 IN (4.76)"], land=2, side=1)
    s.view_label(42, 92, "RING, FROM ABOVE", None, 2.8), s.text(42, 86.5, "ring_AR550_4.76mm.dxf", 2.1, "c")
    # ---- tooth ----
    k, tx, ty = 2, 74, -126
    sc = crop(Scene(parts(["ring"]), TOP, k, clip=(-30 * k, 75 * k, 14 * k, 90.6 * k)))
    g = s.scene(sc, tx + 34, ty + 14, heavy=.45)
    s.dim(g((-1.5, 90, 0)), g((1.5, 90, 0)), g((0, 92.4, 0))[1], "3", out=True)
    s.leader(g((3.6, 84, 0)), (tx + 60, ty + 14 + 87 * k), ["20\u00b0 RAKE"], h=2.2, land=2)
    s.leader(g((6.6, 78.6, 0)), (tx + 72, ty + 14 + 82 * k), "R4", h=2.2, land=2)
    s.text(16, 66, "TOOTH, 2:1", 2.8), s.text(16, 61.5, "TIP CORNERS R0.8", 2.1)


def details(st):
    s = st.sheet("BOLT JOINT, WHEEL AND SCREWS", "NOTED")
    s.shift(-210)
    # ---- ring bolt joint ----
    c30, s30 = math.cos(math.radians(30)), math.sin(math.radians(30))
    R = FRONT @ np.array([[c30, s30, 0], [-s30, c30, 0], [0, 0, 1]])
    k = 3
    cut = names("lower", "upper", "ring", "liner", "washer0", "nut0", "top", "bot", "int0", "inb0", "ledT")
    sc = crop(Scene(parts(cut + names("bolt0", "pst0", "psb0")), R, k, dmax=.013, cut=cut, whole=names("bolt0", "pst0", "psb0"), clip=(53 * k, -2 * k, 80 * k, 31.5 * k), jump=1.5))
    ox, oy = 240 - 53 * k, 164
    ht = {"lower": NYL, "upper": NYU, "ring": (1.2, 45), "liner": (.8, 20, 1), "washer0": (.6, 135), "nut0": (.8, 60), "int0": (.8, 60), "inb0": (.8, 60)}
    s.scene(sc, ox, oy, heavy=.32, thin=.14, hatches=ht, solid=("top", "bot"), thick_cap=.4)
    J = lambda r, z: (ox + r * k, oy + z * k)
    s.centre(*J(68.5, -2), *J(68.5, 31))
    for (r, z), y, n, side in (((59.5, 30), 262, 21, -1), ((58.2, 26), 248, 22, -1), ((62, 17.6), 214, 2, -1), ((62, 6), 180, 1, -1), ((66.9, 22), 238, 20, 1), ((77, 14.5), 206, 5, 1), ((63.6, 14.5), 197, 6, -1), ((71.6, 3), 182, 19, 1), ((70.6, 2), 168, 18, 1)):
        s.balloon(J(r, z), (229 if side < 0 else 326, y), n, r=3.2, h=2.3, dot=n in (1, 2, 5))
    s.view_label(280, 151.5, "RING BOLT JOINT, 3:1", None, 2.8)
    # ---- wheel ----
    k = 2
    cut = names("hubR", "wheelR", "brgR")
    sc = crop(Scene(parts(cut), FRONT, k, dmax=.013, cut=cut, clip=(46 * k, -7 * k, 68 * k, 36 * k), jump=1.5))
    ox, oy = 372 - 59 * k, 176
    s.scene(sc, ox, oy, heavy=.32, thin=.14, hatches={"hubR": (1.4, 135), "wheelR": RUB, "brgR": (.8, 45)}, thick_cap=.4)
    J = lambda x, z: (ox + x * k, oy + z * k)
    s.centre(*J(44.5, 14.5), *J(70, 14.5))
    s.dim(J(51.45, 35.5), J(51.45, -6.5), J(42.5, 0)[0], "\u00d842", "v")
    s.dim(J(67.1, 20.5), J(67.1, 8.5), J(72, 0)[0], "\u00d812", "v", h=2.3)
    s.dim(J(51.45, 35.5), J(63.45, 33.5), J(0, 39.3)[1], "12", h=2.3)
    s.dim(J(47.45, 6.5), J(67.3, 10), J(0, -10.5)[1], "19.9", h=2.3)
    for (x, z), y, n in (((58, 34.3), 254, 9), ((55, 27), 236, 8), ((65.4, 19.6), 222, 10)):
        s.balloon(J(x, z), (410, y), n, r=3.2, h=2.3, dot=n != 10)
    s.view_label(372, 145, "WHEEL, 2:1", "MOTOR SIDE ON THE LEFT", 2.8)
    # ---- schedules ----
    s.shift(210)
    x = 12
    rows = [["18", "M3 \u00d7 20 BUTTON, Ti, + WASHER", "6", "INSERT 20", "2", "0.3 N\u00b7m", "RING, FROM BELOW"], ["21", "M2.5 \u00d7 6 BUTTON", "8", "INSERT 22", "1.5", "SNUG", "TOP AND BOTTOM PLATES"],
            ["23", "M2 \u00d7 4 WAFER", "4", "INSERT 24", "1.5", "SNUG", "BOARD, FROM BELOW"], ["25", "M3 \u00d7 6 SOCKET", "8", "MOTOR", "2.5", "SNUG", "MOTORS, FROM THE BATTERY BAY"], ["26", "M2 \u00d7 8 BUTTON", "6", "MOTOR BELL", "\u2013", "SNUG", "WHEEL HUBS. THREAD LOCK"]]
    s.text(x, 134.5, "SCREWS", 2.6)
    y = s.table(x, 132, [("NO.", 10, "c"), ("SCREW", 55, "l"), ("QTY", 11, "c"), ("INTO", 26, "l"), ("KEY, mm", 16, "c"), ("TORQUE", 18, "c"), ("WHERE", 56, "l")], rows, h=2.1, rh=5.2)
    s.text(x, y - 8, "RING LINERS (6), TPU", 2.6)
    s.table(x, y - 10.5, [("FILE", 46, "l"), ("WALL", 14, "c"), ("GAP", 14, "c")], [["ear_liner_t0.75_gap0.30", "0.75", "0.30"], ["ear_liner_t0.90_gap0.15", "0.90", "0.15"], ["ear_liner_t1.00_gap0.05", "1.00", "0.05"]], h=2.1, rh=5.2)
    s.notes(x + 84, y - 8, 106, ["PRINT ALL THREE LINERS AND KEEP THE TIGHTEST ONE THAT SLIDES ON.", "MEASURE THE RING PLATE BEFORE PRINTING THE FRAME. SLOT = PLATE + 0.3.", "THE HUB GOES OVER THE MOTOR BOSS AND SITS ON THE BELL. DO NOT USE HUB SCREWS LONGER THAN 8."], h=2.1)
    y -= 38
    s.text(x, y, "TOOLS", 2.6)
    s.lines(x, y - 5, ["HEX KEYS 1.5, 2, 2.5 (L-KEY FOR THE MOTORS) AND 3/32 IN. SOLDERING IRON WITH INSERT TIPS. 12.0 REAMER.", "TORQUE DRIVER. SCALE. MULTIMETER. EPOXY, CONFORMAL COAT, VHB, FOAM TAPE, HEAT SHRINK."], 2.1)


# ---------------------------------------------------------------- 10
def xf(g, Q, t=(0, 0, 0)):
    """rotate, then move"""
    Q, t = np.asarray(Q, float), np.asarray(t, float)
    return dict(V=g["V"] @ Q.T + t, N=g["N"] @ Q.T, F=g["F"], E=[e @ Q.T + t for e in g["E"]], S=[(e @ Q.T + t, n @ Q.T) for e, n in g["S"]])


def screw(L, pos, d):
    """M3 socket head cap screw: underside of the head at pos, shank along d. Stretched from the M3 x 6."""
    g = P["msR0"]
    c = np.array([23.5, *(g["V"][:, 1:].min(0) + g["V"][:, 1:].max(0)) / 2])
    long = lambda v: v - c + np.outer(np.where(v[:, 0] > 26, L - 6, 0), (1, 0, 0))
    d = np.asarray(d, float)
    u = np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (1, 0, 0))
    Q = np.column_stack([d, u, np.cross(d, u)])
    return xf(dict(V=long(g["V"]), N=g["N"], F=g["F"], E=[long(e) for e in g["E"]], S=[(long(e), n) for e, n in g["S"]]), Q, pos)


def nut(pos, d, af=5.5, t=2.4):
    """M3 nut, near face at pos, thickness along d"""
    import cadquery as cq
    from geom import tessellate
    n = cq.Workplane("XY").polygon(6, af / math.cos(math.pi / 6)).circle(1.5).extrude(t)
    d = np.asarray(d, float)
    u = np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (1, 0, 0))
    return xf(tessellate(cq.Compound.makeCompound(n.vals()), .03, .15), np.column_stack([u, np.cross(d, u), d]), pos)


FLIP = np.diag([1.0, -1, -1])                                   # the generator draws the mould upside down
Z180 = np.diag([-1.0, -1, 1])
HUBQ = np.array([[0, 0, -1.0], [0, 1, 0], [1, 0, 0]])           # robot axes to the wheel's own axes, as cast


def mould_parts():
    """the closed mould, right way up, and the wheel spacing"""
    X = 34.0
    loc = lambda n: xf(P[n], HUBQ, (14.5, 0, -51.45))
    G = {"halfA": xf(P["mould_half"], FLIP), "halfB": xf(P["mould_half"], FLIP @ Z180)}
    for i, x in enumerate((-X, X)):
        for n, g in (("hub", loc("hubR")), ("tread", loc("wheelR")), ("cap", P["mould_cap"]), ("wash", P["mould_washer"])):
            G[f"{n}{i}"] = xf(g, FLIP, (x, 0, 0))
        G[f"long{i}"] = screw(30, (x, 0, -20.3), (0, 0, 1))
        G[f"cnut{i}"] = nut((x, 0, 6.4), (0, 0, 1))
    # clamp screws: each half holds a nut in the ear on its right, and in the middle head and nut fit either pocket
    for i, z in enumerate((15, -13)):
        G[f"clA{i}"], G[f"clB{i}"] = screw(20, (66, 10, z), (0, -1, 0)), screw(20, (-66, -10, z), (0, 1, 0))
        G[f"nA{i}"], G[f"nB{i}"] = nut((66, -7, z), (0, -1, 0)), nut((-66, 7, z), (0, 1, 0))
    G["clC"], G["nC"] = screw(20, (0, -7, -18), (0, 1, 0)), nut((0, 7, -18), (0, 1, 0))
    G["jA"], G["jB"] = nut((66, -.4, 1), (0, -1, 0)), nut((-66, .4, 1), (0, 1, 0))
    for n, x in (("pinA", 66), ("pinB", -66)):
        G[n] = tube([(x, -4.5, -6), (x, 0, -6), (x, 4.5, -6)], .875)
    return G, X


def mould(st):
    s = st.sheet("WHEEL MOULD", "NTS")
    G, X = mould_parts()
    D = 46
    off = {"halfA": (0, -D, 0), "halfB": (0, D, 0), **{f"clA{i}": (0, D + 22, 0) for i in "01"}, **{f"clB{i}": (0, -D - 22, 0) for i in "01"}, "clC": (0, -D - 40, 0), **{f"nA{i}": (0, -D - 16, 0) for i in "01"}, **{f"nB{i}": (0, D + 16, 0) for i in "01"}, "pinA": (0, -D + 26, 0), "pinB": (0, -D + 26, 0), "nC": (0, D + 30, 0), "jA": (0, -D + 18, 0), "jB": (0, D - 18, 0)}
    for i in "01":
        off.update({f"hub{i}": (0, 0, 66), f"cap{i}": (0, 0, 90), f"cnut{i}": (0, 0, 108), f"wash{i}": (0, 0, -64), f"long{i}": (0, 0, -84)})
    f = s.scene(Scene([(n, G[n], off[n]) for n in off], iso(-62, 30), .84, jump=1.5), 108, 134, heavy=.36, thin=.13)
    q = lambda n, p: f(np.asarray(p, float) + off[n])
    for x in (-X, X):
        s.line(*f((x, 0, 124)), *f((x, 0, 118)), w=HAIR, dash=(3, .9, .9, .9))
    M_ = [("cnut1", (X + 2.7, 0, 7.5), "E"), ("cap1", (X + 14, 0, 9), "B"), ("hub1", (X + 17, -8, -4), "D"), ("halfB", (60, 10, -8), "A"), ("clA0", (66, 13, 15), "G"), ("pinA", (66, 2, -6), "H"), ("halfA", (50, -20, -14), "A"), ("nA0", (66, -9.4, 15), "E"), ("jA", (66, -2.8, 1), "E")]
    L_ = [("cap0", (-X - 14, 0, 9), "B"), ("hub0", (-X - 17, -8, -4), "D"), ("jB", (-66, .4, 1), "E"), ("pinB", (-66, 4.2, -6), "H"), ("wash0", (-X - 6, 0, -18), "C"), ("long0", (-X, 0, -10), "F"), ("clB0", (-66, -12, 15), "G"), ("clB1", (-66, -12, -13), "G"), ("clC", (0, -9, -18), "G")]
    for lst, bx in ((L_, 17), (M_, 199)):
        g = sorted(((q(n, p), c) for n, p, c in lst), key=lambda t: -t[0][1])
        for (t, c), y in zip(g, spread([a[0][1] for a in g], 8.5, 38, 262)):
            s.balloon(t, (bx, y), c, r=3.3, h=2.4)
    s.text(16, 259, "PARTS A TO H ARE LISTED ON SHEET 19", 2.2)


def casting(st):
    s = st.sheet("CASTING THE TREADS", "NOTED")
    G, X = mould_parts()
    # ---- section ----
    k, ox, oy = 1.3, 108, 226
    cut = [n for n in G if n[:3] in ("hal", "hub", "tre", "cap", "was", "cnu")]
    ht = {"halfA": (1.8, 45), "halfB": (1.8, 45)}
    for i in "01":
        ht.update({f"hub{i}": (1.1, 135), f"tread{i}": (1.1, 30, 1), f"cap{i}": (1.8, 135), f"wash{i}": (.8, 135), f"cnut{i}": (.6, 60)})
    e = s.scene(Scene([(n, G[n], None) for n in cut + ["long0", "long1"]], FRONT, k, dmax=.3, cut=cut, whole=("long0", "long1"), jump=1.5), ox, oy, heavy=.3, thin=.13, hatches=ht, thick_cap=.38)
    for x in (-X, X):
        s.centre(*e((x, 0, 14)), *e((x, 0, -30)))
    s.dim(e((-X, 0, 25)), e((X, 0, 25)), 266, "68", h=2.3)
    s.dim(e((-71.5, 0, -23.5)), e((71.5, 0, -23.5)), 185, "143", h=2.3)
    s.leader(e((8.9, 0, 21.9)), (ox + 13, 260.5), "FILL MARK, 14 mL", h=2.0, land=2)
    s.leader(e((X + 21.6, 0, .9)), (ox + 68, 191), "AIR GAP 0.25", h=2.0, land=2)
    s.leader(e((10.5, 0, -9)), (ox + 4, 191), "GATE", h=2.0, land=2)
    s.leader(e((-X + 19.8, 0, -4)), (ox - 24, 191), "TREAD", h=2.0, land=2, side=-1)
    s.view_label(ox, 178, "SECTION ON THE SPLIT, 1.3:1", None, 2.6)
    # ---- parts ----
    x = 13
    rows = [["A", "2", "MOULD HALF", "mould_half.step, PETG OR PLA"], ["B", "2", "CAP", "mould_cap.step. A LID OVER THE TREAD"], ["C", "2", "PRINTED WASHER", "mould_washer.step"], ["D", "2", "WHEEL HUB", "PART 8. THE TREAD STAYS ON IT"],
            ["E", "9", "M3 NUT", "2 IN THE CAPS, 5 ON THE G SCREWS, 2 IN THE SPLIT FOR JACKING"], ["F", "2", "M3 \u00d7 30 SOCKET", "ONE THROUGH EACH WHEEL"], ["G", "5", "M3 \u00d7 20 SOCKET", "HOLD THE HALVES. TWO ALSO JACK IT OPEN"], ["H", "2", "PIN", "1.75 FILAMENT, 9 LONG. LINES UP THE HALVES"]]
    y = s.table(x, 170, [("", 10, "c"), ("QTY", 11, "c"), ("PART", 47, "l"), ("", 122, "l")], rows, h=2.2, rh=5.4)
    y = s.notes(x, y - 8, 190, [
        "SAND THE SPLIT FACES FLAT AND THE ROUND WALLS SMOOTH. SCUFF THE HUBS AND WIPE WITH ALCOHOL.",
        "URETHANE RELEASE ON EVERY MOULD FACE THE RUBBER TOUCHES, NOT ON THE HUBS. 30 MIN TO DRY. NO PETROLEUM JELLY.",
        "NUTS IN THE SPLIT, PINS (H) IN, CLOSE THE HALVES. TIGHTEN THE G SCREWS EVENLY UNTIL NO LIGHT SHOWS. TAPE THE SEAM.",
        "HUBS IN, MOTOR SIDE UP. CAPS ON. WASHERS AND F SCREWS FROM BELOW. PAPER SHOULD SLIDE INTO THE AIR GAP ALL ROUND.",
        "MIX 20 mL OF VYTAFLEX 40 FOR 3 MIN, POUR INTO A CLEAN CUP, MIX AGAIN.",
        "ON A LEVEL BENCH, POUR INTO THE BASIN ONCE, UP TO THE GROOVE (14 mL). ADD A LITTLE IF NO RUBBER SHOWS ROUND A CAP.",
        "LEAVE IT 16 HOURS.",
        "TAKE OUT F, C AND G. PUT A G SCREW IN THE MIDDLE HOLE AT EACH END AND TURN THEM HALF A TURN AT A TIME. IF IT STICKS, TWIST A FLAT SCREWDRIVER IN THE SLOT AT THE TOP OF EACH END.",
        "PULL THE CAPS OFF. TRIM THE FIN, THE PLUG AT THE GATE AND THE SEAM. THE PAIR SHOULD WEIGH WITHIN 0.2 g OF EACH OTHER.",
    ], head="CASTING", h=2.2)
    s.text(x, y - 4, "NOTHING CAST IN THIS BLOCK YET, 2026-12-30.", 2.2)
