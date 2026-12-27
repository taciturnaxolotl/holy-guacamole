"""Drawing sheet: ANSI B, black on white, border with zones, title block, dimensions, leaders, balloons, tables. Units are paper mm."""
import math
from pathlib import Path

import numpy as np
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas

MM = 72 / 25.4
W, H = 431.8, 279.4                      # 17 x 11 in
M = 9.5                                  # border
FD = Path(__file__).resolve().parent / "fonts"
for n, f in (("RG", "routed-gothic.ttf"), ("RGN", "routed-gothic-narrow.ttf"), ("RGI", "routed-gothic-italic.ttf")):
    pdfmetrics.registerFont(TTFont(n, str(FD / f)))
CAPH = 0.72                              # cap height / em, set from the font below
_f = TTFont("RG", str(FD / "routed-gothic.ttf")).face
CAPH = _f.capHeight / 1000 if getattr(_f, "capHeight", 0) else CAPH
HEAVY, MED, THIN, HAIR = 0.5, 0.35, 0.18, 0.13


class Set:
    def __init__(self, path, total, **meta):
        self.c = canvas.Canvas(str(path), pagesize=(W * MM, H * MM), pageCompression=1)
        self.c.setTitle(meta.get("title", ""))
        self.c.setAuthor(meta.get("author", ""))
        self.total, self.meta, self.n, self.live = total, meta, 0, False

    def sheet(self, title, scale, dwg):
        if self.live:
            self.c.showPage()
        self.live = True
        self.n += 1
        return Sheet(self.c, self, title, scale, dwg, self.n)

    def save(self):
        self.c.save()


class Sheet:
    def __init__(self, c, st, title, scale, dwg, n):
        self.c, self.st = c, st
        c.setLineCap(1), c.setLineJoin(1)
        c.setStrokeGray(0), c.setFillGray(0)
        self.frame(), self.title(title, scale, dwg, n)

    # ---- primitives ----
    def pen(self, w=THIN, dash=None):
        self.c.setLineWidth(w * MM)
        self.c.setDash([d * MM for d in dash] if dash else [])

    def line(self, *p, w=THIN, dash=None):
        self.poly(np.asarray(p, float).reshape(-1, 2), w, dash)

    def poly(self, P, w=THIN, dash=None, close=False, fill=None):
        self.pen(w, dash)
        p = self.c.beginPath()
        p.moveTo(P[0][0] * MM, P[0][1] * MM)
        for x, y in P[1:]:
            p.lineTo(x * MM, y * MM)
        if close:
            p.close()
        if fill is not None:
            self.c.setFillGray(fill)
        self.c.drawPath(p, stroke=1 if w else 0, fill=0 if fill is None else 1)
        self.c.setFillGray(0)

    def rect(self, x, y, w, h, lw=THIN, fill=None, dash=None):
        self.poly([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], lw, dash, True, fill)

    def circle(self, x, y, r, w=THIN, fill=None, dash=None):
        self.pen(w, dash)
        if fill is not None:
            self.c.setFillGray(fill)
        self.c.circle(x * MM, y * MM, r * MM, stroke=1 if w else 0, fill=0 if fill is None else 1)
        self.c.setFillGray(0)

    def arc(self, x, y, r, a0, a1, w=THIN, dash=None):
        n = max(4, int(abs(a1 - a0) / 3))
        self.poly([(x + r * math.cos(math.radians(a)), y + r * math.sin(math.radians(a))) for a in np.linspace(a0, a1, n + 1)], w, dash)

    def width(self, t, h=2.5, font="RG"):
        return pdfmetrics.stringWidth(t, font, h / CAPH)

    def text(self, x, y, t, h=2.5, a="l", font="RG", rot=0, halo=False):
        """h = cap height; (x, y) = baseline"""
        w = self.width(t, h, font)
        dx = {"l": 0, "c": -w / 2, "r": -w}[a]
        c = self.c
        c.saveState()
        c.translate(x * MM, y * MM)
        c.rotate(rot)
        if halo:
            c.setFillGray(1)
            c.rect((dx - 0.7) * MM, -0.7 * MM, (w + 1.4) * MM, (h + 1.4) * MM, stroke=0, fill=1)
            c.setFillGray(0)
        c.setFont(font, h / CAPH * MM)
        c.drawString(dx * MM, 0, t)
        c.restoreState()
        return w

    def lines(self, x, y, L, h=2.5, lead=None, font="RG", a="l"):
        lead = lead or h * 1.75
        for i, t in enumerate(L):
            self.text(x, y - i * lead, t, h, a, font)
        return y - len(L) * lead

    def wrap(self, t, w, h=2.5, font="RG"):
        out, cur = [], ""
        for k in t.split():
            q = (cur + " " + k).strip()
            if self.width(q, h, font) > w and cur:
                out.append(cur)
                cur = k
            else:
                cur = q
        return out + [cur]

    def notes(self, x, y, w, items, head="NOTES", h=2.3, lead=None, start=1):
        lead = lead or h * 1.7
        if head:
            self.text(x, y, head + ":", h + 0.3)
            y -= lead * 1.35
        for i, t in enumerate(items, start):
            self.text(x, y, f"{i}.", h)
            for l in self.wrap(t, w - 6, h):
                self.text(x + 6, y, l, h)
                y -= lead
            y -= lead * 0.28
        return y

    # ---- border and title block ----
    def frame(self):
        self.rect(M, M, W - 2 * M, H - 2 * M, 0.7)
        nx, ny = 8, 4
        for i in range(nx):
            x0 = M + (W - 2 * M) * i / nx
            for y0, y1, yt in ((M - 4.5, M, M - 3.4), (H - M, H - M + 4.5, H - M + 1.2)):
                if i:
                    self.line(x0, y0, x0, y1, w=0.25)
                self.text(x0 + (W - 2 * M) / nx / 2, yt, str(nx - i), 2.2, "c")
        for j in range(ny):
            y0 = M + (H - 2 * M) * j / ny
            for x0, x1, xt in ((M - 4.5, M, M - 2.6), (W - M, W - M + 4.5, W - M + 2.6)):
                if j:
                    self.line(x0, y0, x1, y0, w=0.25)
                self.text(xt, y0 + (H - 2 * M) / ny / 2 - 1.1, "ABCD"[j], 2.2, "c")
        for x, y, dx, dy in ((W / 2, M, 0, 5), (W / 2, H - M, 0, -5), (M, H / 2, 5, 0), (W - M, H / 2, -5, 0)):
            self.line(x - dx, y - dy, x, y, w=0.5)

    TBW, TBH = 150.0, 36.0

    def title(self, title, scale, dwg, n):
        x, y, w, h = W - M - self.TBW, M, self.TBW, self.TBH
        self.tb = (x, y, w, h)
        m = self.st.meta
        self.rect(x, y, w, h, 0.7, fill=1)
        xc = x + 52
        self.line(xc, y, xc, y + h, w=MED)
        # left: tolerance and projection
        for i, t in enumerate(("DIMENSIONS ARE IN MILLIMETERS", "DO NOT SCALE DRAWING", "THIRD ANGLE PROJECTION")):
            self.text(x + 2, y + h - 4.2 - i * 3.6, t, 1.7)
        self.third_angle(x + 40, y + h - 10.4, 0.85)
        self.line(x, y + h - 14, xc, y + h - 14)
        for i, (k, v) in enumerate((("DESIGN", m["design"]), ("CHK'D", ""), ("DATE", m["date"]))):
            yy = y + h - 14 - (i + 1) * 22 / 3
            self.line(x, yy, xc, yy)
            self.text(x + 2, yy + 4.5, k, 1.5)
            self.text(x + 16, yy + 2.3, v, 2.3)
        self.line(x + 14, y, x + 14, y + h - 14)
        # right
        self.line(xc, y + h - 11, x + w, y + h - 11, w=MED)
        self.text(xc + 3, y + h - 7.8, m["project"], 4.6)
        self.text(x + w - 2.5, y + h - 7.8, m["sub"], 1.9, "r")
        self.text(xc + 2, y + h - 14, "TITLE", 1.4)
        self.text(xc + 3, y + 14.6, title, 3.6 if self.width(title, 3.6) < w - 58 else 3.6 * (w - 58) / self.width(title, 3.6))
        self.line(xc, y + 10.5, x + w, y + 10.5, w=MED)
        xs = [xc, xc + 12, xc + 48, xc + 58, xc + 78, x + w]
        for a, k, v in zip(xs, ("SIZE", "DWG NO.", "REV", "SCALE", "SHEET"), ("B", dwg, m["rev"], scale, f"{n} OF {self.st.total}")):
            if a > xc:
                self.line(a, y, a, y + 10.5)
            self.text(a + 1.2, y + 8.1, k, 1.4)
            self.text(a + 2, y + 2.6, v, 3.0 if self.width(v, 3.0) < 17 or k == "DWG NO." else 2.2)

    def third_angle(self, x, y, s):
        self.circle(x, y, 2.1 * s, 0.2), self.circle(x, y, 1.15 * s, 0.2)
        X = x + 6.2 * s
        self.poly([(X - 2.6 * s, y - 1.15 * s), (X + 2.2 * s, y - 2.1 * s), (X + 2.2 * s, y + 2.1 * s), (X - 2.6 * s, y + 1.15 * s)], 0.2, close=True)
        self.line(x - 2.9 * s, y, X + 3 * s, y, w=0.1, dash=(1.6, .5, .4, .5))
        self.line(x, y - 2.9 * s, x, y + 2.9 * s, w=0.1, dash=(1.6, .5, .4, .5))

    # ---- views ----
    def scene(self, sc, ox, oy, heavy=0.42, thin=0.16, solid=(), hatches=None, thick_cap=0.45, weights=None):
        """draw a hidden-line result with its origin at (ox, oy)"""
        from hlr import hatch
        for n, polys in sc.caps.items():
            for p in polys:
                E = np.array(p.exterior.coords) + (ox, oy)
                if n in solid:
                    self.poly(E, 0.12, close=True, fill=0)
                    for r in p.interiors:
                        self.poly(np.array(r.coords) + (ox, oy), 0, close=True, fill=1)
                    continue
                h = (hatches or {}).get(n)
                if h:
                    for l in hatch(p, h[0], h[1]):
                        self.poly(l + (ox, oy), 0.12)
                    if len(h) > 2:                       # double lines, for elastomers
                        for l in hatch(p, h[0], h[1] + 90):
                            self.poly(l + (ox, oy), 0.12)
                for r in [p.exterior, *p.interiors]:
                    self.poly(np.array(r.coords) + (ox, oy), thick_cap, close=True)
        for kind, n, p in sorted(sc.lines, key=lambda l: l[0] == "outline"):
            a, b = (weights or {}).get(n, (heavy, thin))
            self.poly(p + (ox, oy), a if kind == "outline" else b)
        self.last = (sc, ox, oy)
        return lambda q: tuple(sc.at(q) + (ox, oy))

    def view_label(self, x, y, t, sub=None, h=3.6):
        w = self.width(t, h)
        self.text(x, y, t, h, "c")
        self.line(x - w / 2 - .5, y - 1.3, x + w / 2 + .5, y - 1.3, w=MED)
        if sub:
            self.text(x, y - 5, sub, 2.2, "c")

    def centre(self, x0, y0, x1, y1):
        self.line(x0, y0, x1, y1, w=HAIR, dash=(6, 1.2, 1.2, 1.2))

    # ---- dimensions ----
    def arrow(self, x, y, ang, L=2.6, w=0.42):
        a = math.radians(ang)
        c, s = math.cos(a), math.sin(a)
        self.poly([(x, y), (x - L * c + w * s, y - L * s - w * c), (x - L * c - w * s, y - L * s + w * c)], 0.05, close=True, fill=0)

    def dim(self, a, b, off, t, axis="h", h=2.5, gap=1.0, over=1.6, tpos=0.5, out=False):
        """linear dimension; off = position of the dimension line (absolute y for 'h', x for 'v')"""
        (ax, ay), (bx, by) = a, b
        if axis == "h":
            if ax > bx:
                ax, ay, bx, by = bx, by, ax, ay
            for x, y in ((ax, ay), (bx, by)):
                s = 1 if off > y else -1
                self.line(x, y + s * gap, x, off + s * over, w=HAIR)
            p, q, rot = (ax, off), (bx, off), 0
        else:
            if ay > by:
                ax, ay, bx, by = bx, by, ax, ay
            for x, y in ((ax, ay), (bx, by)):
                s = 1 if off > x else -1
                self.line(x + s * gap, y, off + s * over, y, w=HAIR)
            p, q, rot = (off, ay), (off, by), 90
        L, w = math.dist(p, q), self.width(t, h) + 2.4
        d = ((q[0] - p[0]) / L, (q[1] - p[1]) / L)
        ang = math.degrees(math.atan2(d[1], d[0]))
        at = lambda s: (p[0] + d[0] * s, p[1] + d[1] * s)
        put = lambda s: self.text(at(s)[0] - (h / 2 if rot else 0) * -1 * (1 if rot else 0), at(s)[1] - (0 if rot else h / 2), t, h, "c", rot=rot)
        if L > w + 6.5 and not out:
            m = L * tpos
            self.line(*p, *at(m - w / 2), w=HAIR), self.line(*at(m + w / 2), *q, w=HAIR)
            self.arrow(*p, ang + 180), self.arrow(*q, ang)
            put(m)
        else:                                             # arrows outside, text beyond the far one
            self.line(*at(-6), *p, w=HAIR), self.line(*q, *at(L + 6), w=HAIR)
            self.arrow(*p, ang), self.arrow(*q, ang + 180)
            if L > w + 0.6 and not out:
                put(L / 2)
            else:
                put(L + 6 + w / 2 - .4)

    def leader(self, tip, elbow, t, h=2.5, dot=False, side=None, lead=None, land=4):
        """arrow at tip, line to elbow, short landing, then text lines"""
        L = [t] if isinstance(t, str) else t
        side = side or (1 if elbow[0] >= tip[0] else -1)
        ang = math.degrees(math.atan2(tip[1] - elbow[1], tip[0] - elbow[0]))
        e2 = (elbow[0] + side * land, elbow[1])
        self.line(*tip, *elbow, *e2, w=HAIR)
        if dot:
            self.circle(*tip, 0.55, 0, 0)
        else:
            self.arrow(*tip, ang)
        for i, s in enumerate(L):
            self.text(e2[0] + side * 1, elbow[1] - h / 2 - i * (lead or h * 1.6), s, h, "l" if side > 0 else "r")

    def balloon(self, tip, c, n, r=3.6, dot=False, h=2.6, more=()):
        """item balloon; more = other tips on the same part"""
        for t in (tip, *more):
            ang = math.atan2(t[1] - c[1], t[0] - c[0])
            self.line(c[0] + r * math.cos(ang), c[1] + r * math.sin(ang), *t, w=HAIR)
            if dot:
                self.circle(*t, 0.55, 0, 0)
            else:
                self.arrow(*t, math.degrees(ang), 2.2, 0.36)
        self.circle(*c, r, 0.3, 1)
        self.text(c[0], c[1] - h / 2, str(n), h, "c")

    def section_arrow(self, x, y, d, t, L=7):
        """cutting plane end at (x, y): d = viewing direction as a unit vector"""
        self.line(x, y, x + d[0] * L, y + d[1] * L, w=0.6)
        self.arrow(x + d[0] * L, y + d[1] * L, math.degrees(math.atan2(d[1], d[0])), 3.6, 0.8)

    # ---- tables ----
    def table(self, x, y, cols, rows, head=None, h=2.1, rh=4.6, up=False, font="RG", title=None):
        """cols = [(name, width, align)]. (x, y) = top left, or bottom left with up=True (parts lists grow upwards)"""
        w = sum(c[1] for c in cols)
        n = len(rows) + 1
        top = y + n * rh if up else y
        order = ([[c[0] for c in cols]] + rows) if not up else (rows[::-1] + [[c[0] for c in cols]])
        self.rect(x, top - n * rh, w, n * rh, MED)
        for i, r in enumerate(order):
            yy = top - (i + 1) * rh
            hd = (i == 0) if not up else (i == n - 1)
            if i < n - 1:
                self.line(x, yy, x + w, yy, w=MED if (hd or (up and i == n - 2)) else HAIR)
            xx = x
            for (nm, cw, al), v in zip(cols, r):
                f = font
                hh = h if not hd else h * 0.86
                v = str(v)
                while self.width(v, hh, f) > cw - 2 and hh > 1.2:
                    if f == "RG":
                        f = "RGN"
                        continue
                    hh -= 0.05
                px = {"l": xx + 1.2, "c": xx + cw / 2, "r": xx + cw - 1.2}[al if not hd else "c" if al == "c" else "l"]
                self.text(px, yy + (rh - hh) / 2, v, hh, {"l": "l", "c": "c", "r": "r"}[al if not hd else "c" if al == "c" else "l"], f)
                xx += cw
        xx = x
        for _, cw, _ in cols[:-1]:
            xx += cw
            self.line(xx, top, xx, top - n * rh, w=HAIR)
        if title:
            self.text(x + w / 2, top + 1.8, title, 2.8, "c")
        return top - n * rh
