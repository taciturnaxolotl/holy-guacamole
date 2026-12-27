"""Sheet 9: weapon ring, joint and wheel details, fastener schedule. Sheet 10: the tread mould."""
import math

import numpy as np

from common import P, names, parts
from hlr import FRONT, TOP, Scene, crop, iso
from sheet import HAIR

NYL, NYU, RUB = (2.2, 45), (2.2, 135), (1.6, 30, 1)


def pol(r, a):
    return np.array([r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), 0])


def details(st):
    s = st.sheet("RING, JOINT AND WHEEL DETAILS", "1:1", "HG-34H-09")
    # ---- ring ----
    cx, cy = 118, 164
    f = s.scene(Scene(parts(["ring"]), TOP, 1), cx, cy, heavy=.45)
    s.centre(cx, cy - 95, cx, cy + 95), s.centre(cx - 84, cy, cx + 84, cy)
    s.arc(cx, cy, 68.5, 0, 360, HAIR, (6, 1.2, 1.2, 1.2))
    s.dim((cx + 1, cy + 90), (cx + 1, cy - 90), cx - 102, "\u00d8180", "v")
    for a, r, t, e in ((160, 78, "\u00d8156", (-62, 74)), (197, 73, "\u00d8146", (-40, -10))):
        q = f(pol(r, a))
        s.leader(q, (cx + e[0], cy + e[1]), t, side=-1 if a == 160 else 1, land=2)
    q = f(pol(68.5, 30) + (1.2, 1.2, 0))
    s.leader(q, (cx + 72, cy + 62), ["6 \u00d7 \u00d83.4 THRU", "ON \u00d8137 B.C.", "60\u00b0 APART"], land=2)
    s.arc(cx, cy, 57, 30, 90, HAIR), s.arrow(cx, cy + 57, 180), s.arrow(*f(pol(57, 30)), -60)
    s.line(cx, cy, *f(pol(63, 30)), w=HAIR, dash=(6, 1.2, 1.2, 1.2)), s.text(*(f(pol(57, 60)) - np.array([0, 1.2])), "60\u00b0", 2.5, "c", halo=True)
    s.arc(cx, cy, 34, 150, 34, .35), s.arrow(*f(pol(34, 34)), -58, 4, .8)
    s.text(cx, cy + 22, "ROTATION, FROM ABOVE", 2.3, "c", halo=True)
    s.leader(f((3, 86, 0)), (cx + 20, cy + 97), "STEEP FACE LEADS", side=1, land=2)
    s.leader(f(pol(76, -40)), (cx + 50, cy - 86), ["AR550 PLATE", "4.76 (3/16 IN) THICK"], land=2)
    s.view_label(cx - 40, 66, "ITEM 5, WEAPON RING", "SEEN FROM ABOVE. CUT FROM ring_AR550_4.76mm.dxf", 2.8)
    # ---- tooth ----
    k, tx, ty = 2, 62, -146
    sc = crop(Scene(parts(["ring"]), TOP, k, clip=(-36 * k, 74 * k, 14 * k, 90.6 * k)))
    g = s.scene(sc, tx + 34, ty + 14, heavy=.45)
    s.dim(g((-1.5, 90, 0)), g((1.5, 90, 0)), g((0, 92.4, 0))[1], "3", out=True)
    s.leader(g((3.6, 84, 0)), (tx + 56, ty + 14 + 87 * k), ["20\u00b0 RAKE"], h=2.2, land=2)
    s.leader(g((6.6, 78.6, 0)), (tx + 72, ty + 14 + 82 * k), "R4", h=2.2, land=2)
    s.text(tx - 46, ty + 14 + 88 * k, "TOOTH, 2:1", 2.6), s.text(tx - 46, ty + 14 + 88 * k - 4.5, "TIP CORNERS R0.8", 1.9)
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
    sc = crop(Scene(parts(cut), FRONT, k, dmax=.013, cut=cut, clip=(50 * k, -7 * k, 68 * k, 36 * k), jump=1.5))
    ox, oy = 372 - 59 * k, 176
    s.scene(sc, ox, oy, heavy=.32, thin=.14, hatches={"hubR": (1.4, 135), "wheelR": RUB, "brgR": (.8, 45)}, thick_cap=.4)
    J = lambda x, z: (ox + x * k, oy + z * k)
    s.centre(*J(48, 14.5), *J(70, 14.5))
    s.dim(J(51.45, 35.5), J(51.45, -6.5), J(46.5, 0)[0], "\u00d842", "v")
    s.dim(J(67.1, 20.5), J(67.1, 8.5), J(72, 0)[0], "\u00d812", "v", h=2.3)
    s.dim(J(51.45, 35.5), J(63.45, 33.5), J(0, 39.3)[1], "12", h=2.3)
    s.dim(J(51.45, -6.5), J(67.3, 10), J(0, -10.5)[1], "15.9", h=2.3)
    for (x, z), y, n in (((58, 34.3), 254, 9), ((55, 27), 236, 8), ((65.4, 19.6), 222, 10)):
        s.balloon(J(x, z), (414, y), n, r=3.2, h=2.3, dot=n != 10)
    s.view_label(372, 145, "WHEEL, 2:1", "MOTOR FACE TO THE LEFT", 2.8)
    # ---- schedules ----
    x = 214
    rows = [["18, 19", "M3 \u00d7 20 BUTTON, Ti, WITH WASHER", "6", "INSERT, ITEM 20", "2", "0.3 N\u00b7m", "RING, FROM BELOW"], ["21", "M2.5 \u00d7 6 BUTTON", "8", "INSERT, ITEM 22", "1.5", "SNUG", "TOP AND BOTTOM PLATES"],
            ["23", "M2 \u00d7 4 WAFER", "4", "INSERT, ITEM 24", "1.5", "SNUG", "CARRIER BOARD, FROM BELOW"], ["25", "M3 \u00d7 6 SOCKET HEAD CAP", "8", "MOTOR FACE", "2.5", "SNUG", "MOTORS, FROM INSIDE THE BAY"],
            ["26", "M2 \u00d7 5 BUTTON", "6", "MOTOR CAN", "\u2013", "SNUG", "WHEEL HUBS, FROM OUTBOARD"]]
    y = s.table(x, 132, [("ITEM", 15, "c"), ("SCREW", 57, "l"), ("QTY", 10, "c"), ("THREADS INTO", 33, "l"), ("KEY, mm", 16, "c"), ("TORQUE", 20, "c"), ("WHERE", 56, "l")], rows, h=2.0, rh=4.8)
    s.text(x, 134.5, "FASTENER SCHEDULE", 2.6)
    s.text(x, y - 7, "EAR LINERS, ITEM 6 (TPU)", 2.6)
    s.table(x, y - 9.5, [("FILE", 56, "l"), ("WALL", 14, "c"), ("GAP TO EAR", 22, "c")], [["ear_liner_t0.75_gap0.30", "0.75", "0.30"], ["ear_liner_t0.90_gap0.15", "0.90", "0.15"], ["ear_liner_t1.00_gap0.05", "1.00", "0.05"]], h=2.0, rh=4.8)
    s.notes(x + 98, y - 6.5, 105, ["PRINT ALL THREE LINER FITS. USE THE SNUGGEST SET THAT STILL SLIDES ON.", "ONLY THE RING BOLT TORQUE IS SET BY THE DESIGN. SNUG = STOP WHEN THE HEAD SEATS.",
                                    "MEASURE THE RING STOCK BEFORE PRINTING THE FRAME. THE SLOT IS RING THICKNESS + 0.3."], h=1.9)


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


def mould(st):
    s = st.sheet("WHEEL TREAD MOULD", "NOTED", "HG-34H-10")
    X = 34.0
    loc = lambda n: xf(P[n], HUBQ, (14.5, 0, -51.45))
    G = {"halfA": xf(P["mould_half"], FLIP), "halfB": xf(P["mould_half"], FLIP @ Z180)}
    for i, x in enumerate((-X, X)):
        for n, g in (("hub", loc("hubR")), ("tread", loc("wheelR")), ("cap", P["mould_cap"]), ("wash", P["mould_washer"])):
            G[f"{n}{i}"] = xf(g, FLIP, (x, 0, 0))
        G[f"long{i}"] = screw(25, (x, 0, -20.3), (0, 0, 1))
        G[f"cnut{i}"] = nut((x, 0, 2.0), (0, 0, 1))
    # clamp screws: each half holds a nut in the ear on its right, and in the middle head and nut fit either pocket
    G["clA"], G["clB"], G["clC"] = screw(20, (65.5, 8, -3), (0, -1, 0)), screw(20, (-65.5, -8, -3), (0, 1, 0)), screw(20, (0, -5, -17.5), (0, 1, 0))
    G["nA"], G["nB"], G["nC"] = nut((65.5, -5, -3), (0, -1, 0)), nut((-65.5, 5, -3), (0, 1, 0)), nut((0, 5, -17.5), (0, 1, 0))
    G["jA"], G["jB"] = nut((65.5, -.4, -12), (0, -1, 0)), nut((-65.5, .4, -12), (0, 1, 0))
    # ---- exploded ----
    D = 46
    off = {"halfA": (0, -D, 0), "halfB": (0, D, 0), "clA": (0, D + 22, 0), "clB": (0, -D - 22, 0), "clC": (0, -D - 40, 0), "nA": (0, -D - 16, 0), "nB": (0, D + 16, 0), "nC": (0, D + 30, 0), "jA": (0, -D + 18, 0), "jB": (0, D - 18, 0)}
    for i in "01":
        off.update({f"hub{i}": (0, 0, 52), f"cap{i}": (0, 0, 78), f"cnut{i}": (0, 0, 100), f"wash{i}": (0, 0, -64), f"long{i}": (0, 0, -84)})
    f = s.scene(Scene([(n, G[n], off[n]) for n in off], iso(-62, 30), .92, jump=1.5), 112, 132, heavy=.36, thin=.13)
    q = lambda n, p: f(np.asarray(p, float) + off[n])
    for x in (-X, X):
        s.line(*f((x, 0, 112)), *f((x, 0, 104)), w=HAIR, dash=(3, .9, .9, .9))
    M_ = [("cnut1", (X + 2.7, 0, 3), "E"), ("cap1", (X + 15, 0, 5), "B"), ("hub1", (X + 17, -8, -4), "D"), ("halfB", (60, 10, -8), "A"), ("clA", (65.5, 11, -3), "G"), ("halfA", (50, -20, -14), "A"), ("nA", (65.5, -8, -3), "E"), ("jA", (65.5, -3, -12), "E")]
    L_ = [("cap0", (-X - 15, 0, 5), "B"), ("hub0", (-X - 17, -8, -4), "D"), ("jB", (-65.5, 2, -12), "E"), ("wash0", (-X - 6, 0, -18), "C"), ("long0", (-X, 0, -10), "F"), ("clB", (-65.5, -9, -3), "G"), ("clC", (0, -6, -17.5), "G")]
    from steps import spread
    for lst, bx in ((L_, 18), (M_, 206)):
        g = sorted(((q(n, p), c) for n, p, c in lst), key=lambda t: -t[0][1])
        for (t, c), y in zip(g, spread([a[0][1] for a in g], 8.5, 20, 262)):
            s.balloon(t, (bx, y), c, r=3.3, h=2.4)
    # ---- section ----
    k, ox, oy = 1.3, 322, 228
    cut = [n for n in G if n[:3] in ("hal", "hub", "tre", "cap", "was", "cnu")]
    ht = {"halfA": (1.8, 45), "halfB": (1.8, 45)}
    for i in "01":
        ht.update({f"hub{i}": (1.1, 135), f"tread{i}": (1.1, 30, 1), f"cap{i}": (1.8, 135), f"wash{i}": (.8, 135), f"cnut{i}": (.6, 60)})
    e = s.scene(Scene([(n, G[n], None) for n in cut + ["long0", "long1"]], FRONT, k, dmax=.3, cut=cut, whole=("long0", "long1"), jump=1.5), ox, oy, heavy=.3, thin=.13, hatches=ht, thick_cap=.38)
    for x in (-X, X):
        s.centre(*e((x, 0, 13)), *e((x, 0, -30)))
    s.dim(e((-X, 0, 11)), e((X, 0, 11)), 265, "68", h=2.3)
    s.dim(e((-71, 0, -23.5)), e((71, 0, -23.5)), 185, "142", h=2.3)
    s.leader(e((3, 0, 10)), (ox + 50, 254), "BASIN, FILL TO BRIM", h=2.0, land=2)
    s.leader(e((10.5, 0, -9)), (ox + 4, 191), "GATE", h=2.0, land=2)
    s.leader(e((-X + 19.8, 0, -4)), (ox - 24, 191), "TREAD", h=2.0, land=2, side=-1)
    s.view_label(ox, 178, "SECTION ON THE SPLIT, 1.3:1", None, 2.6)
    # ---- parts ----
    x = 222
    rows = [["A", "2", "MOULD HALF", "mould_half.step, PETG OR PLA"], ["B", "2", "CAP", "mould_cap.step"], ["C", "2", "WASHER, PRINTED", "mould_washer.step"], ["D", "2", "WHEEL HUB", "ITEM 8, SHEET 3. BECOMES PART OF THE WHEEL"],
            ["E", "7", "NUT, M3", "2 IN CAPS, 3 CLAMP, 2 HIDDEN FOR JACKING"], ["F", "2", "SCREW, M3 \u00d7 25 OR 30", "SOCKET HEAD CAP, ONE THROUGH EACH WHEEL"], ["G", "3", "SCREW, M3 \u00d7 20", "SOCKET HEAD CAP, CLAMP. TWO ARE REUSED AS JACKS"]]
    y = s.table(x, 173, [("REF", 11, "c"), ("QTY", 10, "c"), ("PART", 48, "l"), ("FILE / NOTE", 126, "l")], rows, h=2.0, rh=4.6)
    s.notes(x, y - 6, 195, [
        "SCUFF THE HUBS, WIPE WITH ISOPROPYL ALCOHOL. KEEP RELEASE OFF THEM.",
        "URETHANE MOULD RELEASE ON EVERY MOULD FACE THE RUBBER TOUCHES. DRY 30 MIN. NO PETROLEUM JELLY.",
        "PUT THE JACKING NUTS IN THE SPLIT FACES, CLOSE THE HALVES, FIT 3 \u00d7 G, TAPE THE SEAM.",
        "HUBS IN MOTOR SIDE UP, CAPS ON, C AND F FROM BELOW. NO LIGHT UNDER THE CAP EDGE.",
        "MIX 20 mL VYTAFLEX 40 FOR 3 MIN, CHANGE CUPS, MIX AGAIN. FILL THE BASIN TO THE BRIM ON A LEVEL BENCH.",
        "TOP UP UNTIL THE RUBBER REACHES THE FLARE ALL ROUND. CURE 16 H OR MORE.",
        "OPEN: F, C AND B OFF, 3 \u00d7 G OUT. TURN TWO G INTO THE JACKING HOLES HALF A TURN EACH IN STEP.",
        "TRIM FLUSH. NOTHING MAY STAND ABOVE THE MOTOR FACE. MATCH THE PAIR WITHIN 0.2 g.",
        "THIS MOULD HAD NOT BEEN CAST WHEN THIS SHEET WAS DRAWN.",
    ], head="CASTING", h=1.95)
