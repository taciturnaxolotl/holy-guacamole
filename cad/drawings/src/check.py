"""Compare what the sheets say with the CAD, the harness samples and the KiCad board. Prints the misses, exits 1 if there are any."""
import json
import re
import sys

import numpy as np

from common import BUILD, P, names
from geom import CAD
from sheets import item_rows
from wiring import SCHED

bad = []


def eq(what, got, want, tol=0.06):
    if abs(got - want) > tol:
        bad.append(f"{what}: drawing {want}, source {got:.3f}")


ext = lambda n, a: P[n]["V"][:, a].max() - P[n]["V"][:, a].min()
rad = lambda n: np.hypot(P[n]["V"][:, 0], P[n]["V"][:, 1])
ring = P["ring"]["V"]
eq("ring OD over teeth", 2 * rad("ring").max(), 180)
eq("ring thickness", ext("ring", 2), 4.76)
eq("ring underside height", ring[:, 2].min(), 12.1)
a = np.degrees(np.arctan2(ring[:, 1], ring[:, 0]))
clear = (np.abs(a) < 20) & (rad("ring") > 76)
eq("ring OD", 2 * rad("ring")[clear].max(), 156)
eq("ring bore", 2 * rad("ring")[(np.abs(a) < 15)].min(), 146)
eq("frame OD", 2 * rad("lower")[P["lower"]["V"][:, 2] < 9].max(), 145.2)
eq("frame height", P["upper"]["V"][:, 2].max() - P["lower"]["V"][:, 2].min(), 29)
eq("wheel diameter", ext("wheelR", 2), 42)
eq("hub length", ext("hubR", 0), 18.6)
eq("wheel centers", 2 * 57.45, 114.9)
eq("tread middle", (P["hubR"]["V"][:, 0].min() + 8.75), 57.45)
eq("board width", ext("pcb", 0), 40), eq("board length", ext("pcb", 1), 76)
eq("battery width", ext("battery", 0), 16), eq("battery height", ext("battery", 2), 18), eq("battery length", ext("battery", 1), 55, .15)
eq("battery foam", ext("batfoam", 2), 3.2), eq("battery foam length", ext("batfoam", 1), 42, .3)
eq("mould length", ext("mould_half", 0), 143)
eq("mould height", ext("mould_half", 2), 48.5)
eq("hub screw into the bell", P["hubR"]["V"][:, 0].min() - P["wsR0"]["V"][:, 0].min(), 2.8)
for i in range(6):
    V = P[f"bolt{i}"]["V"]
    eq(f"ring bolt {i} circle", 2 * np.hypot(*((V.min(0) + V.max(0)) / 2)[:2]), 137)
for i in range(4):
    V = P[f"pst{i}"]["V"]
    eq(f"plate screw {i} circle", 2 * np.hypot(*((V.min(0) + V.max(0)) / 2)[:2]), 119)
Q = {r[0]: r[1] for r in item_rows()}
for item, pat in {"6": None, "7": "motor*", "8": "hub*", "9": "wheel*", "10": "brg*", "16": "led*", "18": "bolt*", "19": "washer*", "20": "nut*", "21": "ps[tb]*", "22": "in[tb]*", "23": "pcs*", "24": "inp*", "25": "ms*", "26": "ws*", "30": "g_B*"}.items():
    if pat:
        n = len(names(*[pat.replace("[tb]", c) for c in "tb"])) if "[" in pat else len(names(pat))
        eq(f"item {item} quantity", n, int(Q[item]))
# wire lengths
L = {}
for w in json.loads((CAD / "harness/harness_samples.json").read_text())["wires"]:
    L[f"{w['id']}{w['i']}"] = np.linalg.norm(np.diff(np.array(w["pts"]), axis=0), axis=1).sum()
print({k: round(v, 1) for k, v in L.items()})
for w, k in {"1": "bat0", "2": "bat1", "5": "escpwr0", "6": "escpwr1", "7": "escsig0", "11": "rx0"}.items():
    eq(f"wire {w} length", L[k], float(next(r for r in SCHED if r[0] == w)[6]), 4)
# component values and nets, from the board file
pcb = (CAD.parent / "hardware/guac.kicad_pcb").read_text()
fp = {}
for b in re.split(r"\n\t\(footprint ", pcb)[1:]:
    ref = re.search(r'"Reference" "([^"]+)"', b)
    val = re.search(r'"Value" "([^"]*)"', b)
    if ref:
        fp[ref[1]] = (val[1] if val else "", re.findall(r'\(pad "([^"]*)".*?\(net (?:\d+ )?"([^"]+)"', b, re.S))
for r in "C4 C5 C12 C21 D2 D7 L1 R6 R7 R8 R9 R10 R12 R13 R16 R17 Q1 U1 U2 U4 U5 U6 U11 J1 J2 J4 J5 J6 J7".split():
    print(r, fp.get(r, ("MISSING", ()))[0], sorted(set(fp.get(r, ("", ()))[1]), key=lambda t: (len(t[0]), t[0])) if r in ("U1", "U11", "U4", "U5", "U6", "Q1", "R12", "R13", "R16", "D7") else "")
# the chamfered end of each XT30 sits at the same pin as on the board. Backwards, J6 would take the battery reversed
for r in ("J6", "J7"):
    b = next(b for b in re.split(r"\n\t\(footprint ", pcb)[1:] if f'"Reference" "{r}"' in b)
    fab = np.array([[float(v) for v in m] for l in re.findall(r"\(fp_line(.*?)\n\t\t\)", b, re.S) if '"F.Fab"' in l for m in re.findall(r"\((?:start|end) ([-\d.]+) ([-\d.]+)\)", l)])
    pin = {n: float(x) for n, x in re.findall(r'\(pad "([12])".*?\(at ([-\d.]+) ', b, re.S)}
    wide = lambda q, i, v: np.ptp(q[np.abs(q[:, i] - v) < .05][:, 1 - i])
    cut = lambda q, i: min((q[:, i].min(), q[:, i].max()), key=lambda v: wide(q, i, v))
    board = min(pin, key=lambda n: abs(pin[n] - cut(fab, 0)))
    y = {n: p["y"] for p in json.loads((BUILD / "footprints.json").read_text())[r]["pads"] for n in [p["num"]] if n in pin}
    for g in (f"c_{r}", f"plug{r[1]}"):
        q = P[g]["V"][P[g]["V"][:, 2] < P[g]["V"][:, 2].min() + 1]
        drawn = min(y, key=lambda n: abs(y[n] - cut(q, 1)))
        if drawn != board:
            bad.append(f"{g}: drawn with its chamfered end at pin {drawn}, the board has it at pin {board}")
print("\n".join(bad) or "all match")
sys.exit(bool(bad))
