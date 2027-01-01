"""Hidden-line removal: meshes + edges -> clean vector polylines at paper scale.

Every edge and every smooth silhouette is tested against a depth buffer, then cut into its visible runs. Lines where a part ends
against something further away come back as "outline" (drawn heavy), the rest as "edge" (drawn light), which is how the technical
illustrators did it.
"""
import math

import numpy as np
from numba import njit
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import polygonize, unary_union

PXMM = 18.0  # depth buffer pixels per paper mm


def view(right, up):
    r, u = np.asarray(right, float), np.asarray(up, float)
    r = r / np.linalg.norm(r)
    u = u - r * (u @ r)
    u /= np.linalg.norm(u)
    return np.vstack([r, u, np.cross(r, u)])  # rows: right, up, toward the viewer


TOP = view([1, 0, 0], [0, 1, 0])
BOTTOM = view([-1, 0, 0], [0, 1, 0])
FRONT = view([1, 0, 0], [0, 0, 1])   # from the S
RIGHT = view([0, 1, 0], [0, 0, 1])   # from the E


def iso(az=-60, el=30):
    """looking at the origin from azimuth az, elevation el (degrees)"""
    a, e = math.radians(az), math.radians(el)
    d = np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])
    r = np.array([-math.sin(a), math.cos(a), 0])
    return np.vstack([r, np.cross(d, r), d])


@njit(cache=True)
def _raster(P, F, ids, dmax, Z, I):
    h, w = Z.shape
    for t in range(F.shape[0]):
        a, b, c = F[t]
        x0, y0, z0 = P[a]
        x1, y1, z1 = P[b]
        x2, y2, z2 = P[c]
        if min(z0, z1, z2) > dmax:
            continue
        A = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(A) < 1e-9:
            continue
        ya, yb = max(0, int(min(y0, y1, y2))), min(h - 1, int(max(y0, y1, y2)) + 1)
        xa, xb = max(0, int(min(x0, x1, x2))), min(w - 1, int(max(x0, x1, x2)) + 1)
        for j in range(ya, yb + 1):
            py = j + 0.5
            for i in range(xa, xb + 1):
                px = i + 0.5
                l1 = ((px - x0) * (y2 - y0) - (x2 - x0) * (py - y0)) / A
                l2 = ((x1 - x0) * (py - y0) - (px - x0) * (y1 - y0)) / A
                if l1 < -1e-6 or l2 < -1e-6 or l1 + l2 > 1 + 1e-6:
                    continue
                z = z0 + l1 * (z1 - z0) + l2 * (z2 - z0)
                if z <= dmax and z > Z[j, i]:
                    Z[j, i] = z
                    I[j, i] = ids


@njit(cache=True)
def _test(S, Z, I, pid, eps, jump, rad):
    """0 hidden, 1 visible, 2 visible and on an outline"""
    h, w = Z.shape
    out = np.zeros(len(S), np.uint8)
    for k in range(len(S)):
        x, y, z = S[k]
        i, j = int(x), int(y)
        lo = 1e18
        for b in range(j - 1, j + 2):
            for a in range(i - 1, i + 2):
                v = Z[b, a] if 0 <= b < h and 0 <= a < w else -1e18
                if v < lo:
                    lo = v
        if z < lo - eps:
            continue
        out[k] = 1
        for b in range(j - rad, j + rad + 1):
            for a in range(i - rad, i + rad + 1):
                v = Z[b, a] if 0 <= b < h and 0 <= a < w else -1e18
                q = I[b, a] if 0 <= b < h and 0 <= a < w else -1
                if q != pid and v < z - jump:
                    out[k] = 2
    return out


@njit(cache=True)
def _sil(P, G, F):
    """zero lines of the interpolated facing ratio"""
    out = np.empty((len(F), 6))
    n = 0
    for t in range(len(F)):
        q = 0
        for k in range(3):
            a, b = F[t, k], F[t, (k + 1) % 3]
            ga, gb = G[a], G[b]
            if (ga > 0) != (gb > 0):
                s = ga / (ga - gb)
                if q < 2:
                    for m in range(3):
                        out[n, 3 * q + m] = P[a, m] + s * (P[b, m] - P[a, m])
                q += 1
        if q == 2:
            n += 1
    return out[:n]


def chain(segs, tol=1e-3):
    """segments -> polylines"""
    if not len(segs):
        return []
    key = lambda p: (round(p[0] / tol), round(p[1] / tol), round(p[2] / tol))
    ends = {}
    for i, s in enumerate(segs):
        a, b = key(s[:3]), key(s[3:])
        if a == b:
            continue
        ends.setdefault(a, []).append((i, 1))
        ends.setdefault(b, []).append((i, 0))
    used, out = np.zeros(len(segs), bool), []
    for i, s in enumerate(segs):
        if used[i] or key(s[:3]) == key(s[3:]):
            continue
        used[i] = True
        line = [s[:3], s[3:]]
        for _ in range(2):
            while True:
                nx = [(j, e) for j, e in ends.get(key(line[-1]), []) if not used[j]]
                if not nx:
                    break
                j, e = nx[0]
                used[j] = True
                line.append(segs[j][3:] if e else segs[j][:3])
            line.reverse()
        out.append(np.array(line))
    return out


def join(polys, tol=2e-3, bend=40):
    """merge edge pieces that run on into each other, so short facets are not lost as crumbs"""
    key = lambda p: tuple(np.round(p / tol).astype(int))
    ends = {}
    for i, q in enumerate(polys):
        for e in (0, -1):
            ends.setdefault(key(q[e]), []).append((i, e))
    used, out, cb = set(), [], math.cos(math.radians(bend))
    def unit(v):
        return v / max(np.linalg.norm(v), 1e-12)
    for i, q in enumerate(polys):
        if i in used:
            continue
        used.add(i)
        cur = q
        for _ in range(2):
            while True:
                t = unit(cur[-1] - cur[-2])
                best = None
                for j, e in ends.get(key(cur[-1]), []):
                    if j in used:
                        continue
                    n = polys[j] if e == 0 else polys[j][::-1]
                    c = t @ unit(n[1] - n[0])
                    if c > cb and (best is None or c > best[0]):
                        best = (c, j, n)
                if best is None:
                    break
                used.add(best[1])
                cur = np.vstack([cur, best[2][1:]])
            cur = cur[::-1]
        out.append(cur)
    return out


def moved(g, off):
    if off is None:
        return g
    off = np.asarray(off, float)
    return dict(V=g["V"] + off, N=g["N"], F=g["F"], E=[e + off for e in g["E"]], S=[(e + off, n) for e, n in g["S"]])


def slice_polys(g, R, d, s):
    """cut a mesh with the plane depth = d, as polygons in view coordinates x paper scale"""
    P = g["V"] @ R.T
    F = g["F"]
    z = P[:, 2] - d
    sg = z > 0
    k = sg[F].sum(1)
    segs = []
    for t in F[(k == 1) | (k == 2)]:
        q = []
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            if sg[a] != sg[b]:
                if a > b:
                    a, b = b, a
                u = z[a] / (z[a] - z[b])
                p = P[a] + u * (P[b] - P[a])
                q.append((round(p[0], 3), round(p[1], 3)))
        if len(q) == 2 and q[0] != q[1]:
            segs.append(LineString(q))
    if not segs:
        return []
    cells = list(polygonize(unary_union(segs)))
    # even-odd fill: a cell is solid if it sits inside an odd number of loops
    solid = Polygon()
    for c in sorted((Polygon(c.exterior) for c in cells), key=lambda p: -p.area):
        if c.area > 0.01:
            solid = solid.symmetric_difference(c)
    solid = solid.buffer(0)
    from shapely.affinity import scale
    solid = scale(solid, s, s, origin=(0, 0))
    return [p for p in (solid.geoms if hasattr(solid, "geoms") else [solid]) if isinstance(p, Polygon) and p.area > 0.02]


def simplify(p, tol=0.012):
    if len(p) < 3:
        return p
    c = p - p.mean(0)
    u = np.linalg.svd(c, full_matrices=False)[2][0]
    if np.abs(c @ [-u[1], u[0]]).max() < tol:          # a circle seen edge on doubles back on itself: keep its extent
        t = c @ u
        return p[[t.argmin(), t.argmax()]]
    return np.array(LineString(p).simplify(tol).coords)


class Scene:
    """parts: list of (name, geometry, offset). Result: .lines = [(kind, part, Nx2)], .caps = {part: [polygons]}, paper mm about the origin."""

    def __init__(self, parts, R, scale, dmax=1e17, eps=0.12, jump=0.9, cut=(), light=(), clip=None, whole=(), minlen=0.3, pxmm=PXMM):
        self.R, self.s, self.lines, self.caps = R, scale, [], {}
        s = scale
        G = []
        for n, g, off in parts:
            g = moved(g, off)
            P = g["V"] @ R.T
            if n in whole and P[:, 2].min() > dmax - 0.05:
                continue                               # wholly on the near side of the cut
            G.append((n, g, P))
        lo = np.min([np.r_[P[:, 0].min(), P[:, 1].min()] for _, _, P in G], 0) * s
        hi = np.max([np.r_[P[:, 0].max(), P[:, 1].max()] for _, _, P in G], 0) * s
        if clip:
            lo, hi = np.maximum(lo, clip[:2]), np.minimum(hi, clip[2:])
        self.lo, self.hi = lo, hi
        k = s * pxmm
        org = lo * pxmm - 6
        w, h = (np.ceil((hi - lo) * pxmm) + 12).astype(int)
        Z = np.full((h, w), -1e18)
        I = np.full((h, w), -1, np.int32)
        cam = lambda P: np.column_stack([P[:, 0] * k - org[0], P[:, 1] * k - org[1], P[:, 2]])
        for i, (n, g, P) in enumerate(G):
            _raster(cam(P), g["F"].astype(np.int64), i, 1e17 if n in whole else dmax, Z, I)
        if cut:
            from PIL import Image, ImageDraw
            for i, (n, g, P) in enumerate(G):
                if n not in cut:
                    continue
                polys = slice_polys(g, R, dmax, s)
                if not polys:
                    continue
                self.caps[n] = polys
                m = Image.new("1", (w, h))
                d = ImageDraw.Draw(m)
                T = lambda c: [(x * pxmm - org[0], y * pxmm - org[1]) for x, y in c]
                for p in polys:
                    d.polygon(T(p.exterior.coords), fill=1)
                    for r in p.interiors:
                        d.polygon(T(r.coords), fill=0)
                m = np.array(m)
                m &= Z < dmax                          # whole parts stand in front of the cut
                Z[m], I[m] = dmax, i
        step = 0.7
        for i, (n, g, P) in enumerate(G):
            C = cam(P)
            gz = g["N"] @ R[2]
            gz = np.where(np.abs(gz) < 2e-3, 2e-3, gz)
            near = [e for e, m in g["S"] if (m[0] @ R[2] > 1e-6) != (m[1] @ R[2] > 1e-6)]
            polys = [cam(e @ R.T) for e in join(list(g["E"]) + near)] + chain(_sil(C, gz, g["F"].astype(np.int64)))
            for q in polys:
                L = np.r_[0, np.cumsum(np.hypot(*np.diff(q[:, :2], axis=0).T))]
                if L[-1] < 1.0:
                    continue
                m = max(3, int(L[-1] / step) + 1)
                t = np.linspace(0, L[-1], m)
                S = np.column_stack([np.interp(t, L, q[:, c]) for c in range(3)])
                st = _test(S, Z, I, i, eps, jump, 2)
                if n not in whole:
                    st[S[:, 2] > dmax + 1e-6] = 0
                if n in light:
                    st[st == 2] = 1
                self._runs(n, S, st, t, org, pxmm, minlen)
        self._dedupe()

    def _runs(self, n, S, st, t, org, pxmm, minlen):
        gap, m = 0.22 * pxmm, len(st)
        vis = st > 0
        # close tiny gaps, drop tiny bits
        i = 0
        while i < m:
            j = i
            while j < m and vis[j] == vis[i]:
                j += 1
            if not vis[i] and i > 0 and j < m and t[j - 1] - t[i] < gap:
                vis[i:j] = True
                st[i:j] = st[i - 1]
            i = j
        i = 0
        while i < m:
            if not vis[i]:
                i += 1
                continue
            j = i
            while j < m and vis[j]:
                j += 1
            if t[j - 1] - t[i] >= minlen * pxmm:
                hv = np.convolve((st[i:j] == 2).astype(float), np.ones(9) / 9, "same") * 9 / np.convolve(np.ones(j - i), np.ones(9), "same") if j - i > 9 else (st[i:j] == 2).astype(float)
                hv = hv > 0.5
                a = i
                while a < j:
                    b = a
                    while b < j and hv[b - i] == hv[a - i]:
                        b += 1
                    p = S[a:min(b + 1, j), :2]
                    if len(p) > 1:
                        self.lines.append(("outline" if hv[a - i] else "edge", n, simplify((p + org) / pxmm)))
                    a = b
            i = j

    def _dedupe(self):
        """drop a light line that lies right on a line already kept (stacked edges seen end-on)"""
        cell, seen, out = 0.05, set(), []
        for kind, n, p in sorted(self.lines, key=lambda l: (l[0] != "outline", -len(l[2]))):
            q = LineString(p)
            m = max(2, int(q.length / 0.08))
            pts = [q.interpolate(i / m, normalized=True) for i in range(m + 1)]
            ks = [(round(a.x / cell), round(a.y / cell)) for a in pts]
            hit = sum(any((x + dx, y + dy) in seen for dx in (-1, 0, 1) for dy in (-1, 0, 1)) for x, y in ks)
            if hit / len(ks) > 0.92:
                continue
            seen.update(ks)
            out.append((kind, n, p))
        self.lines = out

    def at(self, p):
        """model point -> paper mm"""
        return (self.R[:2] @ np.asarray(p, float)) * self.s


def thin_out(sc, gap=0.5, minlen=0.9, keep=()):
    """drop what a printer would smear: crumbs, and light lines that run closer than gap to a line already kept. Outlines stay."""
    from shapely import STRtree
    L = [(kind, n, p, LineString(p)) for kind, n, p in sc.lines]
    out = [l for l in L if l[0] == "outline" and l[3].length > .5]
    ends = STRtree([Point(q.coords[e]) for _, _, _, q in L for e in (0, -1)])
    for l in sorted((l for l in L if l[0] != "outline"), key=lambda l: -l[3].length):
        q, g = l[3], gap * (.4 if l[1] in keep else 1)
        loose = sum(len(ends.query(Point(q.coords[e]).buffer(.12), predicate="intersects")) < 2 for e in (0, -1))
        if q.length < ((0, .3, .5) if l[1] in keep else (0, minlen, 4.5))[loose]:
            continue
        # compare in the middle of the line, so meeting another line at a corner doesn't count
        near = [o[3] for o in out if o[3].distance(q) < g] if q.length > .01 else []
        if near and q.difference(unary_union(near).buffer(g, cap_style=2)).length < .3 * q.length:
            continue
        out.append(l)
    sc.lines = [l[:3] for l in out]
    return sc


def crop(sc):
    """trim a scene made with clip= to its window"""
    b = box(*(sc.lo - .01), *(sc.hi + .01))
    bits = lambda g: getattr(g, "geoms", [g])
    sc.lines = [(k, n, np.array(q.coords)) for k, n, p in sc.lines for q in bits(LineString(p).intersection(b)) if q.geom_type == "LineString" and not q.is_empty]
    sc.caps = {n: [q for p in ps for q in bits(p.intersection(b)) if q.geom_type == "Polygon" and q.area > .05] for n, ps in sc.caps.items()}
    return sc


def hatch(poly, spacing, angle):
    """hatch lines inside a polygon (paper mm); lines are on a fixed grid so split parts line up"""
    a = math.radians(angle)
    d, n = np.array([math.cos(a), math.sin(a)]), np.array([-math.sin(a), math.cos(a)])
    c = np.array(poly.exterior.coords)
    t, u = c @ d, c @ n
    out = []
    for k in range(math.ceil(u.min() / spacing), math.floor(u.max() / spacing) + 1):
        p = n * k * spacing
        x = poly.intersection(LineString([p + d * (t.min() - 1), p + d * (t.max() + 1)]))
        for g in getattr(x, "geoms", [x]):
            if g.geom_type == "LineString" and g.length > 0.15:
                out.append(np.array(g.coords))
    return out
