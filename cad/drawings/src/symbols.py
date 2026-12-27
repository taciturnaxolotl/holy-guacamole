"""Circuit symbols, IEEE 315 style. All take the sheet first; coordinates are paper mm."""
import math

from sheet import MED, THIN

LW = 0.3


def wire(s, *p, w=LW, dash=None):
    s.line(*p, w=w, dash=dash)


def dot(s, x, y):
    s.circle(x, y, 0.75, 0, 0)


def ground(s, x, y, d="d"):
    """chassis-less signal ground; d = which way it points"""
    r = {"d": 0, "l": -90, "r": 90}[d]
    c, n = math.cos(math.radians(r)), math.sin(math.radians(r))
    T = lambda a, b: (x + a * c - b * n, y + a * n + b * c)
    s.line(*T(0, 0), *T(0, -2), w=LW)
    for i, h in enumerate((2.4, 1.5, 0.6)):
        s.line(*T(-h, -2 - i * 0.9), *T(h, -2 - i * 0.9), w=LW)


def resistor(s, x0, y0, x1, y1):
    """zigzag between two points"""
    L = math.dist((x0, y0), (x1, y1))
    u = ((x1 - x0) / L, (y1 - y0) / L)
    n = (-u[1], u[0])
    b, m = 7.2, L / 2
    P = [(0, 0), (m - b / 2, 0)] + [(m - b / 2 + b * (k + .5) / 6, 1.25 * (-1) ** k) for k in range(6)] + [(m + b / 2, 0), (L, 0)]
    s.poly([(x0 + u[0] * a + n[0] * q, y0 + u[1] * a + n[1] * q) for a, q in P], LW)


def cap(s, x, y0, y1, pol=False):
    m = (y0 + y1) / 2
    s.line(x, y0, x, m + .7, w=LW), s.line(x, y1, x, m - .7, w=LW)
    s.line(x - 2.6, m + .7, x + 2.6, m + .7, w=MED)
    if pol:
        s.arc(x, m - 5.2, 4.5, 55, 125, MED)
        s.text(x - 3.8, m + 1.8, "+", 2)
    else:
        s.line(x - 2.6, m - .7, x + 2.6, m - .7, w=MED)


def diode(s, x0, y0, x1, y1, led=False, size=1.7, schottky=False):
    """anode at (x0, y0), cathode at (x1, y1)"""
    L = math.dist((x0, y0), (x1, y1))
    u = ((x1 - x0) / L, (y1 - y0) / L)
    T = lambda a, q: (x0 + u[0] * a - u[1] * q, y0 + u[1] * a + u[0] * q)
    m = L / 2
    s.line(*T(0, 0), *T(L, 0), w=LW)
    s.poly([T(m - size, size), T(m + size, 0), T(m - size, -size)], LW, close=True, fill=1)
    s.line(*T(m + size, size), *T(m + size, -size), w=MED)
    if schottky:
        s.line(*T(m + size, size), *T(m + size - .8, size), *T(m + size - .8, size - .6), w=LW)
        s.line(*T(m + size, -size), *T(m + size + .8, -size), *T(m + size + .8, -size + .6), w=LW)
    if led:
        for k in (0, 1.6):
            a, b = T(m - .4 + k, size + .6), T(m + 1.2 + k, size + 3)
            s.line(*a, *b, w=THIN), s.arrow(*b, math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), 1.2, .35)


def tvs(s, x, y0, y1):
    m = (y0 + y1) / 2
    s.line(x, y0, x, y1, w=LW)
    s.poly([(x - 1.7, m + 3), (x + 1.7, m + 3), (x, m)], LW, close=True, fill=1)
    s.poly([(x - 1.7, m - 3), (x + 1.7, m - 3), (x, m)], LW, close=True, fill=1)
    s.line(x - 2.4, m + .7, x - 1.8, m, x + 1.8, m, x + 2.4, m - .7, w=MED)


def coil(s, x0, x1, y, n=4):
    r = (x1 - x0) / n / 2
    for k in range(n):
        s.arc(x0 + r * (2 * k + 1), y, r, 180, 0, LW)


def mosfet(s, x, y):
    """N channel, gate at (x, y), drain up at (x + 6, y + 5), source down at (x + 6, y - 5)"""
    s.line(x, y, x + 2.2, y, w=LW), s.line(x + 2.2, y - 2.6, x + 2.2, y + 2.6, w=MED)
    for d in (-2.6, 0, 2.6):
        s.line(x + 3.2, y + d - .85, x + 3.2, y + d + .85, w=MED)
    s.line(x + 3.2, y + 2.6, x + 6, y + 2.6, x + 6, y + 6, w=LW), s.line(x + 3.2, y - 2.6, x + 6, y - 2.6, x + 6, y - 6, w=LW)
    s.line(x + 3.2, y, x + 6, y, x + 6, y - 2.6, w=LW), s.arrow(x + 3.4, y, 180, 1.5, .55)


def battery(s, x, y0, y1, cells=3):
    """+ at y0 (top)"""
    L, g = y0 - y1, 1.5
    span = (2 * cells - 1) * g
    a = y0 - (L - span) / 2
    s.line(x, y0, x, a, w=LW), s.line(x, a - span, x, y1, w=LW)
    for k in range(2 * cells):
        h = 4.2 if k % 2 == 0 else 2.0
        s.line(x - h, a - k * g, x + h, a - k * g, w=MED if k % 2 == 0 else .6)


def switch(s, x, y0, y1):
    """single throw, drawn open, vertical"""
    s.line(x, y0, x, y0 - 2.2, w=LW), s.line(x, y1, x, y1 + 2.2, w=LW)
    s.circle(x, y0 - 2.9, .7, LW), s.circle(x, y1 + 2.9, .7, LW)
    s.line(x + .4, y1 + 3.5, x + 4.6, y0 - 3.6, w=MED)


def antenna(s, x, y):
    s.line(x, y, x, y + 9, w=LW)
    s.poly([(x - 3, y + 9), (x + 3, y + 9), (x, y + 5)], LW, close=True)


def flag(s, x, y, t, d="r", h=2.0):
    """net name flag; (x, y) is where the wire meets it, d = side the flag lies on"""
    w = s.width(t, h) + 3.4
    k = 1 if d == "r" else -1
    s.poly([(x, y), (x + k * 1.6, y + 1.7), (x + k * w, y + 1.7), (x + k * w, y - 1.7), (x + k * 1.6, y - 1.7)], THIN, close=True, fill=1)
    s.text(x + k * (w / 2 + .5), y - h / 2, t, h, "c")


def pinconn(s, x, ys, nums, ref, plug, side, vertical=False, kind="", half=False):
    """mated connector across the board edge at x. side = -1 board to the right of the edge, +1 to the left (outside is on side)"""
    lo, hi = min(ys) - 3.6, max(ys) + 3.6
    r = (lambda a, b, w, h, **k: s.rect(b, a, h, w, **k)) if vertical else (lambda a, b, w, h, **k: s.rect(a, b, w, h, **k))
    c = (lambda a, b, *k: s.circle(b, a, *k)) if vertical else (lambda a, b, *k: s.circle(a, b, *k))
    A = (x - side * 3,) if half else (x - 3, x + 3)          # half: only the board's side
    for a in A:
        r(a - 3, lo, 6, hi - lo, lw=MED, fill=1)
    for y, n in zip(ys, nums):
        for a in A:
            c(a, y, 1.9, THIN, 1)
            q = (y, a) if vertical else (a, y)
            s.text(q[0], q[1] - .85, n, 1.7, "c")
    inn, out = (x - side * 3, x + side * 3)
    if vertical:
        s.text(lo - 1.5, inn - 1.2, ref, 2.5, "r"), s.text(lo - 1.5, out - 1.2, plug, 2.5, "r")
        if kind:
            s.text(hi + 1.5, out - 1, kind, 1.8)
    else:
        s.text(inn, hi + 1.4, ref, 2.5, "c"), s.text(out, hi + 1.4, plug, 2.5, "c")
        if kind:
            s.text(x, lo - 3.2, kind, 1.8, "c", halo=True)


def tagno(s, x, y, n):
    s.circle(x, y, 2.25, .2, 1)
    s.text(x, y - .95, str(n), 1.9, "c")
