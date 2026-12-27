import pickle
from pathlib import Path
import numpy as np
BUILD = Path(__file__).resolve().parent / "build"
P = pickle.load(open(BUILD / "geom.pkl", "rb"))
# the Seeed STEP is y-up with the USB end on +x or -x: put it on the board (courtyard x -2.17..15.61, y 7.86..30.90)
_x = P.pop("_xiao_raw")
_v = _x["V"]
_usb = 1 if _v[_v[:, 1] > 3.5][:, 0].mean() > _v[:, 0].mean() else -1
def _pl(v, off):
    y, x = v[:, 0] * _usb, v[:, 2] * _usb
    return np.column_stack([x, y, v[:, 1]]) + off
_q = _pl(_v, 0)
_off = np.array([-2.17 - _q[:, 0].min(), 30.90 - _q[:, 1].max(), 2.5 - _q[:, 2].min()])
P["c_U1"] = dict(V=_pl(_v, _off), N=_pl(_x["N"], 0), F=_x["F"], E=[_pl(e, _off) for e in _x["E"]], S=[(_pl(e, _off), _pl(n, 0)) for e, n in _x["S"]])
def names(*pre):
    return [n for n in P if any(n == p or (p.endswith("*") and n.startswith(p[:-1])) for p in pre)]
def parts(ns, off=None):
    return [(n, P[n], (off or {}).get(n)) for n in ns]
