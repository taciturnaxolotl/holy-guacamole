"""Wires drawn as clean double lines from the harness centerlines.

The hidden-line renderer turns a 0.6 mm wire next to another one into crumbs, so wires get their own pass: every wire is two
parallel lines of one weight, broken where another wire crosses over it and dashed where a part covers it.
"""
import json

import numpy as np
from shapely.geometry import LineString, Point

from common import P
from geom import CAD
from hlr import _raster

SAMPLES = {f"{w['id']}{w['i']}": (np.array(w["pts"], float), w["r"]) for w in json.loads((CAD / "harness/harness_samples.json").read_text())["wires"] if "pts" in w}
PX = 12.0


def bundle(side, y=-30.4):
    """center of a motor's three twisted leads, from where they come together (first point N of y)"""
    q = [SAMPLES[f"ph{side}{i}"][0] for i in (3, 4, 5)]
    t = np.linspace(0, 1, 400)
    out = []
    for p in q:
        L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        out.append(np.column_stack([np.interp(t * L[-1], L, p[:, k]) for k in range(3)]))
    c = np.mean(out, 0)
    return c[np.argmax(c[:, 1] > y):]


def _even(p, step):
    L = np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, :2], axis=0).T))]
    keep = np.r_[True, np.diff(L) > 1e-9]
    t = np.linspace(0, L[-1], max(3, int(L[-1] / step)))
    return np.column_stack([np.interp(t, L[keep], p[keep, k]) for k in range(3)]), t


def _runs(m):
    i = 0
    while i < len(m):
        j = i
        while j < len(m) and m[j] == m[i]:
            j += 1
        yield i, j, m[i]
        i = j


class Cables:
    """add() wires, then draw(). (ox, oy) is where the model origin lands on the sheet, clip is in paper mm about it."""

    def __init__(self, s, R, k, ox, oy, clip=None, cover=()):
        self.s, self.R, self.k, self.o, self.clip, self.w = s, R, k, np.array([ox, oy]), clip, []
        V = [(P[n]["V"] @ R.T, P[n]["F"]) for n in cover]
        self.Z = None
        if V:
            lo = np.min([v[:, :2].min(0) for v, _ in V], 0) * k - 1
            hi = np.max([v[:, :2].max(0) for v, _ in V], 0) * k + 1
            if clip:
                lo, hi = np.maximum(lo, clip[:2]), np.minimum(hi, clip[2:])
            w, h = (np.ceil((hi - lo) * PX)).astype(int)
            self.Z, I, self.lo = np.full((h, w), -1e18), np.full((h, w), -1, np.int32), lo
            for i, (v, F) in enumerate(V):
                _raster(np.column_stack([(v[:, :2] * k - lo) * PX, v[:, 2]]), F.astype(np.int64), i, 1e17, self.Z, I)

    def add(self, pts, r, twist=False, ends="oo"):
        """ends: o = cut square and left open, r = rounded, for the start and the end of the wire"""
        q = np.asarray(pts, float) @ self.R.T
        q[:, :2] *= self.k
        c, t = _even(q, .12)
        if self.clip:
            a = self.clip
            i = np.flatnonzero((c[:, 0] >= a[0]) & (c[:, 0] <= a[2]) & (c[:, 1] >= a[1]) & (c[:, 1] <= a[3]))
            c, t = c[i[0]:i[-1] + 1], t[i[0]:i[-1] + 1]
        cov = np.zeros(len(c), bool)
        if self.Z is not None:
            ij = np.floor((c[:, :2] - self.lo) * PX).astype(int)
            h, w = self.Z.shape
            ok = (ij[:, 0] >= 0) & (ij[:, 0] < w) & (ij[:, 1] >= 0) & (ij[:, 1] < h)
            cov[ok] = self.Z[ij[ok, 1], ij[ok, 0]] > c[ok, 2] + r + .15
        for i, j, v in list(_runs(cov)):                   # no crumbs
            if t[j - 1] - t[i] < 1.2 and 0 < i and j < len(cov):
                cov[i:j] = not v
        # a wire that doubles back in this view is cut at the fold, and each length gets its own outline
        n, g = max(3, int(r * self.k / .12)), len(c)
        cs = np.ones(g)
        for i in range(2, g - 2):
            a, b = c[i, :2] - c[max(0, i - n), :2], c[min(g - 1, i + n), :2] - c[i, :2]
            cs[i] = a @ b / max(np.linalg.norm(a) * np.linalg.norm(b), 1e-9)
        cuts = [0] + [i + int(cs[i:j].argmin()) for i, j, v in _runs(cs < -.25) if v] + [g - 1]
        self.n = getattr(self, "n", 0) + 1
        for a, b in zip(cuts, cuts[1:]):
            if b - a > 2:
                m = slice(a, b + 1)
                self.w.append(dict(c=c[m], t=t[m], r=r * self.k, cov=cov[m], twist=twist, id=self.n, z=c[m, 2].mean(),
                                   round=(a > 0 or ends[0] == "r", b < g - 1 or ends[1] == "r")))

    def _hidden(self, q, z, me):
        """True where another length of wire passes over the point"""
        out = np.zeros(len(q), bool)
        A = self.w[me]
        for n, B in enumerate(self.w):
            if n == me:
                continue
            c = B["c"]
            d = np.hypot(q[:, None, 0] - c[None, :, 0], q[:, None, 1] - c[None, :, 1])
            i = d.argmin(1)
            over = np.full(len(q), B["z"] > A["z"]) if A["id"] == B["id"] else c[i, 2] > z + (1e-6 if n > me else -1e-6)
            inside = d[np.arange(len(q)), i] < B["r"] - .03
            for e, cap in ((0, B["round"][0]), (len(c) - 1, B["round"][1])):   # nothing past a square end
                if not cap:
                    u = c[e, :2] - c[abs(e - 4), :2]
                    inside &= ~((i == e) & ((q - c[e, :2]) @ u > 0))
            out |= inside & over
        return out

    def _body(self, w, a, b):
        c = w["c"][a:b, :2]
        P = LineString(c).buffer(w["r"], cap_style=2, resolution=24)
        for e, cap in ((0, w["round"][0] and a == 0), (-1, w["round"][1] and b >= len(w["c"]))):
            if cap:
                P = P.union(Point(c[e]).buffer(w["r"], resolution=24))
        return P

    def draw(self, w=.3, thin=.16):
        s, o = self.s, self.o
        for W in self.w:
            for i, j, v in _runs(W["cov"]):
                if not v and j - i > 2:
                    b = self._body(W, i, j)
                    for g in getattr(b, "geoms", [b]):
                        s.poly(np.array(g.exterior.coords) + o, 0, close=True, fill=1)
        for me, W in enumerate(self.w):
            c, t, r = W["c"], W["t"], W["r"]
            jobs = []
            B = self._body(W, 0, len(c))
            for ring in [g.exterior for g in getattr(B, "geoms", [B])]:
                L = ring.length
                q = np.array([ring.interpolate(u).coords[0] for u in np.linspace(0, L, max(8, int(L / .12)))])
                i = np.hypot(q[:, None, 0] - c[None, :, 0], q[:, None, 1] - c[None, :, 1]).argmin(1)
                drop = np.zeros(len(q), bool)
                for e, cap in ((0, W["round"][0]), (len(c) - 1, W["round"][1])):
                    if not cap:                            # leave a square end open
                        drop |= np.hypot(*(q - c[e, :2]).T) < r - .02
                k = np.flatnonzero(drop)
                if len(k):                                 # start the ring at a gap, so no line is split
                    q, i, drop = (np.roll(a, -k[-1] - 1, axis=0) for a in (q, i, drop))
                jobs.append((q, c[i, 2], W["cov"][i], drop, w))
            if W["twist"]:                                 # three strands: one S line across the bundle every third of a turn
                d = np.gradient(c[:, :2], axis=0)
                d /= np.maximum(np.hypot(*d.T), 1e-9)[:, None]
                nrm = np.column_stack([-d[:, 1], d[:, 0]])
                adv, gap = 2.6 * self.k, 3.6 * self.k
                a0 = t[0] + .8 * self.k
                while a0 + adv < t[-1]:
                    m = (t >= a0) & (t <= a0 + adv)
                    jobs.append((c[m, :2] + (r * np.cos(np.pi * (t[m] - a0) / adv))[:, None] * nrm[m], c[m, 2], W["cov"][m], np.zeros(m.sum(), bool), thin))
                    a0 += gap
            for q, z, cv, drop, lw in jobs:
                st = np.where(drop | self._hidden(q, z, me), 0, np.where(cv, 2, 1))
                for i, j, v in _runs(st):
                    if v and j - i > 3:
                        p = np.array(LineString(q[i:min(j + 1, len(q))]).simplify(.015).coords) + o
                        s.poly(p, lw if v == 1 else thin, dash=(1.3, .7) if v == 2 else None)
