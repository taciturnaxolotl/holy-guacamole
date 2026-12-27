"""STEP parts, fasteners, board parts and wires -> build/geom.pkl for the drawing sheets.

Each part becomes a mesh with true surface normals (for smooth silhouettes) plus
its sharp B-rep edges. Everything is in chassis coordinates, mm.
"""
import json
import math
import pickle
import sys
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
from pathlib import Path

import cadquery as cq
import numpy as np
from OCP.BRep import BRep_Tool
from OCP.BRepAdaptor import BRepAdaptor_Curve, BRepAdaptor_Surface
from OCP.BRepLProp import BRepLProp_SLProps
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.GCPnts import GCPnts_TangentialDeflection
from OCP.TopAbs import TopAbs_EDGE, TopAbs_FACE, TopAbs_REVERSED
from OCP.TopExp import TopExp
from OCP.TopLoc import TopLoc_Location
from OCP.TopTools import TopTools_IndexedDataMapOfShapeListOfShape

HERE = Path(__file__).resolve().parent
CAD = HERE.parents[1]
BUILD = HERE / "build"
SMOOTH_DEG = 14  # edges flatter than this are tangent lines, not drawn


def face_normal(surf, u, v, flip):
    p = BRepLProp_SLProps(surf, u, v, 1, 1e-6)
    if not p.IsNormalDefined():
        return None
    n = p.Normal()
    s = -1.0 if flip else 1.0
    return np.array([n.X(), n.Y(), n.Z()]) * s


def tessellate(shape, tol=0.03, ang=0.12):
    """-> dict(V, N, F, E): vertices, normals, triangles, list of edge polylines"""
    s = shape.wrapped
    BRepMesh_IncrementalMesh(s, tol, False, ang, False)
    V, N, F, n0 = [], [], [], 0
    for f in shape.Faces():
        face, loc = f.wrapped, TopLoc_Location()
        t = BRep_Tool.Triangulation_s(face, loc)
        if t is None:
            continue
        tr, flip = loc.Transformation(), face.Orientation() == TopAbs_REVERSED
        surf = BRepAdaptor_Surface(face)
        P = [t.Node(i).Transformed(tr) for i in range(1, t.NbNodes() + 1)]
        P = np.array([(p.X(), p.Y(), p.Z()) for p in P])
        T = np.array([t.Triangle(i).Get() for i in range(1, t.NbTriangles() + 1)]) - 1
        if flip:
            T = T[:, [0, 2, 1]]
        fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
        vn = np.zeros_like(P)
        for k in range(3):
            np.add.at(vn, T[:, k], fn)
        vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-12)
        if t.HasUVNodes():
            for i in range(len(P)):
                uv = t.UVNode(i + 1)
                n = face_normal(surf, uv.X(), uv.Y(), flip)
                if n is not None and n @ vn[i] > 0.3:
                    vn[i] = n
        V.append(P), N.append(vn), F.append(T + n0)
        n0 += len(P)

    m = TopTools_IndexedDataMapOfShapeListOfShape()
    TopExp.MapShapesAndAncestors_s(s, TopAbs_EDGE, TopAbs_FACE, m)
    E, S = [], []                                         # S: tangent edges with both face normals, silhouettes can run along them
    for i in range(1, m.Extent() + 1):
        e = cq.Edge(m.FindKey(i))
        if BRep_Tool.Degenerated_s(e.wrapped):
            continue
        smooth = None
        faces = [cq.Face(f) for f in m.FindFromIndex(i)]
        if len(faces) == 2:
            if faces[0].wrapped.IsSame(faces[1].wrapped):
                continue  # seam
            mid = e.positionAt(0.5)
            try:
                a, b = (f.normalAt(mid).toTuple() for f in faces)
                if np.dot(a, b) > math.cos(math.radians(SMOOTH_DEG)):
                    smooth = np.array([a, b])
            except Exception:
                pass
        g = GCPnts_TangentialDeflection(BRepAdaptor_Curve(e.wrapped), 0.06, 0.01)
        q = np.array([(p.X(), p.Y(), p.Z()) for p in (g.Value(k) for k in range(1, g.NbPoints() + 1))])
        if smooth is None:
            E.append(q)
        else:
            S.append((q, smooth))
    return dict(V=np.vstack(V), N=np.vstack(N), F=np.vstack(F), E=E, S=S)


def tube(pts, r, n=16, cap=True):
    """round wire along a polyline, no B-rep needed"""
    P = np.asarray(pts, float)
    keep = np.r_[True, np.linalg.norm(np.diff(P, axis=0), axis=1) > 1e-4]
    P = P[keep]
    T = np.gradient(P, axis=0)
    T /= np.linalg.norm(T, axis=1, keepdims=True)
    a = np.cross(T[0], [0, 0, 1.0])
    if np.linalg.norm(a) < 1e-3:
        a = np.cross(T[0], [1.0, 0, 0])
    V, N = [], []
    th = np.linspace(0, 2 * math.pi, n, endpoint=False)
    for p, t in zip(P, T):
        a = a - t * (a @ t)
        a /= np.linalg.norm(a)
        b = np.cross(t, a)
        d = np.cos(th)[:, None] * a + np.sin(th)[:, None] * b
        V.append(p + r * d), N.append(d)
    k = len(P)
    F = []
    for i in range(k - 1):
        for j in range(n):
            q, w = i * n + j, i * n + (j + 1) % n
            F += [(q, w, q + n), (w, w + n, q + n)]
    V, N = np.vstack(V), np.vstack(N)
    E = []
    if cap:
        for i, s in ((0, -1), (k - 1, 1)):
            c = len(V)
            ring = V[i * n:(i + 1) * n]
            V = np.vstack([V, P[i], ring])
            N = np.vstack([N, np.tile(T[i] * s, (n + 1, 1))])
            F += [(c, c + 1 + j, c + 1 + (j + 1) % n) for j in range(n)]
            E.append(np.vstack([ring, ring[:1]]))
    return dict(V=V, N=N, F=np.array(F), E=E, S=[])


# ---------- fasteners, all modelled along +z with the head's bearing face at z 0 and the shank going to +z ----------
def hexsock(af, depth, z):
    return cq.Workplane("XY").workplane(offset=z).polygon(6, af / math.cos(math.pi / 6)).extrude(depth)


def button(d, L, dk, k, af):
    head = cq.Workplane("XY").circle(dk / 2).extrude(-k).faces("<Z").edges().fillet(k * 0.62)
    return head.union(cq.Workplane("XY").circle(d / 2).extrude(L).faces(">Z").chamfer(d * 0.12)).cut(hexsock(af, k * 0.62, -k))


def shcs(d, L, dk, k, af):
    head = cq.Workplane("XY").circle(dk / 2).extrude(-k).faces("<Z").edges().chamfer(0.3)
    return head.union(cq.Workplane("XY").circle(d / 2).extrude(L).faces(">Z").chamfer(d * 0.12)).cut(hexsock(af, k * 0.55, -k))


def wafer(d, L, dk, k):
    head = cq.Workplane("XY").circle(dk / 2).extrude(-k).faces("<Z").edges().fillet(k * 0.4)
    w, dp = d * 0.28, k * 0.6
    cross = cq.Workplane("XY").workplane(offset=-k).rect(d * 1.1, w).extrude(dp).union(cq.Workplane("XY").workplane(offset=-k).rect(w, d * 1.1).extrude(dp))
    return head.union(cq.Workplane("XY").circle(d / 2).extrude(L).faces(">Z").chamfer(d * 0.12)).cut(cross)


def insert(do, di, L):
    b = cq.Workplane("XY").circle(do / 2).extrude(L)
    for z in (L * 0.3, L * 0.6):
        b = b.cut(cq.Workplane("XY").workplane(offset=z).circle(do).circle(do / 2 - 0.22).extrude(L * 0.1))
    return b.cut(cq.Workplane("XY").circle(di / 2).extrude(L))


def place(w, at, axis="z", rot=0):
    """axis: where the model's +z ends up"""
    w = w.rotate((0, 0, 0), (0, 0, 1), rot)
    turn = {"z": None, "-z": ((1, 0, 0), 180), "x": ((0, 1, 0), 90), "-x": ((0, 1, 0), -90), "y": ((1, 0, 0), -90), "-y": ((1, 0, 0), 90)}[axis]
    if turn:
        w = w.rotate((0, 0, 0), *turn)
    return w.translate(at)


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)).translate(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))


def polar(r, a):
    return r * math.cos(math.radians(a)), r * math.sin(math.radians(a))


RING_ANG = (30, 90, 150, 210, 270, 330)
PLATE_ANG = (30, 150, 210, 330)
PCB_HOLES = [(-16.6, 34.5), (16.6, 34.5), (-17.0, -34.5), (17.0, -34.5)]
MOUNT = {1: [(-6.72, -6.72), (6.72, 6.72), (-5.66, 5.66), (5.66, -5.66)], -1: [(-6.72, 6.72), (6.72, -6.72), (-5.66, -5.66), (5.66, 5.66)]}


def fasteners():
    """sizes and positions from scripts/generate/hw_v33.py"""
    out = {}
    for i, a in enumerate(RING_ANG):
        x, y = polar(68.5, a)
        out[f"bolt{i}"] = place(button(3, 20, 5.7, 1.65, 2), (x, y, 2.8))
        out[f"washer{i}"] = cq.Workplane("XY").circle(3.5).circle(1.6).extrude(0.5).translate((x, y, 2.8))
        out[f"nut{i}"] = place(insert(4.2, 3, 5.7), (x, y, 19.3))
    for i, a in enumerate(PLATE_ANG):
        x, y = polar(59.5, a)
        out[f"pst{i}"] = place(button(2.5, 6, 4.7, 1.3, 1.5), (x, y, 29.22), "-z")
        out[f"psb{i}"] = place(button(2.5, 6, 4.7, 1.3, 1.5), (x, y, -0.22))
        out[f"int{i}"] = place(insert(3.5, 2.5, 5), (x, y, 23.4))
        out[f"inb{i}"] = place(insert(3.5, 2.5, 5), (x, y, 0.6))
    for i, (x, y) in enumerate(PCB_HOLES):
        out[f"pcs{i}"] = place(wafer(2, 4, 3.8, 0.9), (x, y, 0.9))
        out[f"inp{i}"] = place(insert(3.2, 2, 3), (x, y, 2.6))
    for s in (1, -1):
        n = "R" if s > 0 else "L"
        for i, (y, dz) in enumerate(MOUNT[s]):
            out[f"ms{n}{i}"] = place(shcs(3, 6, 5.5, 3, 2.5), (s * 23.5, y, 14.5 + dz), "x" if s > 0 else "-x")
        for k in range(3):
            a = math.radians(120 * k + 90)
            out[f"ws{n}{k}"] = place(button(2, 5, 3.5, 1.1, 1.3), (s * (2.6 + 51.45), 6 * math.sin(a), 14.5 - s * 6 * math.cos(a)), "-x" if s > 0 else "x")
    return out


# ---------- bought parts that the reference STEPs only have as envelopes ----------
def esc():
    """layout from scripts/generate/hw_v33.py, already turned so BAT/GND is on the E side"""
    y0, z0 = -38.7, 7.25
    yb, m = y0 + 1.0, lambda x0, x1, y0, y1, z0, z1: box(-x0, -x1, y0, y1, z0, z1)
    e = box(-14, 14, y0, yb, z0, z0 + 20)
    for sx in (1, -1):
        for k in range(3):
            z = z0 + 4.0 + k * 5.6
            e = e.union(box(sx * 6, sx * 10, yb, yb + 1, z - 1.6, z + 1.6))
            zp = z0 + 3.5 + k * 6.5
            e = e.union(box(sx * 11.6, sx * 14, y0, yb + 0.12, zp - 1.25, zp + 1.25))
    e = e.union(m(-4.5, 1.5, yb, yb + 0.9, z0 + 7, z0 + 13)).union(m(-1.5, 2.5, yb, yb + 1, z0 + 2.2, z0 + 6.2)).union(m(4, 9.5, yb, yb + 0.9, z0 + 0.6, z0 + 2.6))
    for x0 in (-12.6, -8.6):
        e = e.union(m(x0, x0 + 3, y0, yb + 0.12, z0, z0 + 3))
    return e


def battery():
    b = box(-8.5, 8.5, -23.25, 31.65, 7.25, 27.25)
    return b.edges("|Y").fillet(1.6)


def led(z0):
    b = box(38, 59.75, -3.15, 3.15, z0, z0 + 0.8)
    for x in (43, 48.6, 54.2):
        b = b.union(box(x - 1.4, x + 1.4, -1.4, 1.4, z0 + 0.8, z0 + 1.58))
    return b.rotate((0, 0, 0), (0, 0, 1), 225)


def receiver():
    b = box(-5.5, 5.5, -55, -45, 25, 26)
    return b.union(box(-3.2, 1.2, -50.4, -46.2, 26, 27)).union(box(2.2, 4.6, -49.6, -47, 26, 26.8)).union(box(-4.6, 4.6, -54.4, -52.6, 26, 28))


def usb_port():
    b = box(1.5, 11.9, 49.6, 56.4, 21.4, 22.6).union(box(2.2, 11.2, 51.3, 54.6, 22.6, 28).edges("|Z").fillet(1.5))
    return b.cut(box(2.9, 10.5, 51.9, 54.0, 24, 28.1).edges("|Z").fillet(0.9))


def xt30_plug(y0, chamfer):
    """cable half: shell over the pins, narrower solder-cup end on top"""
    s = 1 if y0 > 0 else -1
    b = box(-2.8, 2.8, -5.3, 5.3, 10.9, 17.4)
    b = b.edges("|Z").edges(">Y" if chamfer > 0 else "<Y").chamfer(1.5)
    for y in (-2.5, 2.5):
        b = b.union(cq.Workplane("XY").workplane(offset=17.4).center(0, y).circle(2.1).extrude(5.9))
    return b


def gh_plug(x0, x1, y0, y1, z0, z1):
    return box(x0, x1, y0, y1, z0, z1).union(box((x0 + x1) / 2 - 1, (x0 + x1) / 2 + 1, y0, y1, z1, z1 + 0.35))


# ---------- the board, from the KiCad file ----------
def sexpr(path):
    import re
    st = [[]]
    for t in re.findall(r'"(?:[^"\\]|\\.)*"|[()]|[^\s()]+', Path(path).read_text()):
        if t == "(":
            st.append([])
        elif t == ")":
            x = st.pop()
            st[-1].append(x)
        else:
            st[-1].append(t.strip('"'))
    return st[0][0]


def sub(n, k):
    return [x for x in n if isinstance(x, list) and x and x[0] == k]


def footprints():
    """ref -> dict(x, y in chassis mm, rot, fp, val, pads{num: (x, y, w, h, net)})"""
    out = {}
    for f in sub(sexpr(CAD.parent / "hardware/guac.kicad_pcb"), "footprint"):
        pr = {p[1]: p[2] for p in sub(f, "property")}
        at = [float(v) for v in sub(f, "at")[0][1:4]] + [0.0]
        kx, ky, rot = at[0], at[1], at[2]
        c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        pads = []
        for p in sub(f, "pad"):
            a = [float(v) for v in sub(p, "at")[0][1:3]]
            sz = [float(v) for v in sub(p, "size")[0][1:3]]
            pr_ = [float(v) for v in sub(p, "at")[0][3:4]] or [0.0]
            net = sub(p, "net")
            pads.append(dict(num=p[1], x=kx + a[0] * c + a[1] * s - 80, y=65.5 - (ky - a[0] * s + a[1] * c), w=sz[0], h=sz[1], rot=pr_[0], net=net[0][-1] if net else ""))
        out[pr["Reference"]] = dict(x=kx - 80, y=65.5 - ky, rot=rot, fp=f[1], val=pr["Value"], pads=pads, back="B." in sub(f, "layer")[0][1])
    return out


BODY = {"C_0402": (1.0, 0.5, 0.5), "R_0402": (1.0, 0.5, 0.35), "C_0603": (1.6, 0.8, 0.8), "C_0805": (2.0, 1.25, 1.25), "D_SOD-523": (1.2, 0.8, 0.6), "D_SOD-123F": (2.7, 1.6, 1.0),
        "D_SMA": (4.3, 2.6, 2.2), "CP_EIA-7343": (7.3, 4.3, 4.0), "L_Bourns": (6.65, 6.45, 5.2), "TSOT-23-6": (2.9, 1.6, 0.9), "SOT-23_": (2.9, 1.3, 1.0), "TSSOP-16": (5.0, 4.4, 1.0),
        "LGA-14": (3.0, 2.5, 0.83), "LGA-16": (3.0, 3.0, 1.0)}


def board(fps):
    out, zt = {}, 2.5
    small = None
    for ref, f in fps.items():
        b = next((v for k, v in BODY.items() if k in f["fp"]), None)
        if b is None or f["back"]:
            continue
        w = box(-b[0] / 2, b[0] / 2, -b[1] / 2, b[1] / 2, 0, b[2])
        if ref == "L1":
            w = w.edges("|Z").chamfer(0.9)
        w = w.rotate((0, 0, 0), (0, 0, 1), f["rot"]).translate((f["x"], f["y"], zt))
        if b[0] > 1.7:
            out[f"c_{ref}"] = w
        else:
            small = w if small is None else small.add(w)
    out["c_small"] = small
    for ref, n in (("J2", 2), ("J4", 4), ("J5", 4)):      # JST GH side-entry headers, 4.05 deep x 4.25 tall, mouth to the S
        f = fps[ref]
        hw = (n - 1) * 1.25 / 2 + 2.45 - 0.35
        yc = f["y"]
        b = box(f["x"] - hw, f["x"] + hw, yc - 3.2, yc + 0.85, zt, zt + 4.25).cut(box(f["x"] - hw + 0.6, f["x"] + hw - 0.6, yc - 3.3, yc - 0.4, zt + 0.7, zt + 3.6))
        out[f"c_{ref}"] = b
    for ref in ("J6", "J7"):                              # vertical XT30 PCB halves
        x = fps[ref]["x"]
        b = box(x - 2.8, x + 2.8, -18.6, -8.0, zt, zt + 8.4)
        b = b.edges("|Z").edges(">Y" if ref == "J6" else "<Y").chamfer(1.5)
        out[f"c_{ref}"] = b
    u = cq.importers.importStep(str(CAD.parent / "hardware/libs/3DModels/XIAO_RP2350.step"))
    out["_xiao"] = u
    return out


def wires():
    d = json.loads((CAD / "harness/harness_samples.json").read_text())
    out = {}
    for w in d["wires"]:
        P = np.array(w["pts"])
        if w["id"] == "bal":
            pass
        if w["w"]:                                        # the USB ribbon is a flat strip
            t = 0.35
            V = []
            T = np.gradient(P, axis=0)
            T /= np.linalg.norm(T, axis=1, keepdims=True)
            nrm = np.cross(T, [1.0, 0, 0])
            hw = w["w"] / 2
            ex = np.array([1.0, 0, 0])
            faces = [(P + ex * hw * a + nrm * t * b, P + ex * hw * c + nrm * t * e, n) for a, b, c, e, n in ((-1, 1, 1, 1, nrm), (1, -1, -1, -1, -nrm))]
            VV, NN, FF = [], [], []
            for A, B, n in faces:
                k0 = sum(len(v) for v in VV)
                VV += [A, B]
                NN += [n, n]
                k = len(A)
                for i in range(k - 1):
                    FF += [(k0 + i, k0 + k + i, k0 + i + 1), (k0 + k + i, k0 + k + i + 1, k0 + i + 1)]
            E = [P - ex * hw, P + ex * hw]
            out["w_usb0"] = dict(V=np.vstack(VV), N=np.vstack(NN), F=np.array(FF), E=E, S=[])
            continue
        out[f"w_{w['id']}{w['i']}"] = tube(P[::2] if len(P) > 80 else P, w["r"])
    return out, d["plugs"]


FROM_STEP = {**{n: f"parts/frame/{n}.step" for n in ("lower", "upper", "top", "bot")}, "ring": "parts/ring/ring.step",
             **{n: f"reference/{n}.step" for n in ("liner", "motorL", "motorR", "hubL", "hubR", "wheelL", "wheelR", "brgL", "brgR", "pcb", "switch")},
             **{n: f"parts/wheel/mould/{n}.step" for n in ("mould_half", "mould_cap", "mould_washer")}}


def job(item):
    name, kind, arg = item
    if kind == "step":
        w = cq.importers.importStep(str(CAD / arg))
        if name.startswith("brg"):                        # one plain ring in the STEP: give it races and a shield groove
            s = 1 if name[-1] == "R" else -1
            x0, x1 = 63.6, 67.1
            cyl = lambda r0, r1, a, b: cq.Workplane("YZ").workplane(offset=a).center(0, 14.5).circle(r1).circle(r0).extrude(b - a)
            w = cyl(4, 4.75, x0, x1).union(cyl(5.3, 6, x0, x1)).union(cyl(4.7, 5.35, x0 + 0.35, x1 - 0.35))
            if s < 0:
                w = w.mirror("YZ")
        sh = cq.Compound.makeCompound(w.vals())
    else:
        sh = arg
    fine = name in ("upper", "lower", "ring", "wheelL", "wheelR", "motorL", "motorR")
    return name, tessellate(sh, 0.02 if fine else 0.03, 0.1 if fine else 0.15)


def bent(x):
    return cq.Compound.makeCompound(x.vals())


def main():
    BUILD.mkdir(exist_ok=True)
    fps = footprints()
    json.dump(fps, open(BUILD / "footprints.json", "w"))
    shapes = {**fasteners(), "esc": esc(), "battery": battery(), "ledT": led(26.8), "ledB": led(0.62).mirror("XY").translate((0, 0, 2.82)), "rx": receiver(), "usbf": usb_port(),
              "plug6": xt30_plug(-13.3, 1).translate((13.8, -13.3, 0)), "plug7": xt30_plug(-13.3, -1).translate((-13.8, -13.3, 0)),
              "batfoam": box(-8.5, 8.5, -23.2, 31.6, 27.25, 28.4), "escfoam": box(-14, 14, -38.7, -36.7, 27.25, 28.35)}
    bd = board(fps)
    x = bent(bd.pop("_xiao"))
    bb = x.BoundingBox()
    shapes.update(bd)
    W, plugs = wires()
    for p in plugs:
        if p.get("hidden"):
            continue
        if p["k"] == "box":
            shapes["g_" + p["id"]] = gh_plug(*p["b"]) if p["id"] in ("J2p", "J4p", "J5p") else box(*p["b"])
        elif p["k"] == "bullet":
            shapes["g_" + p["id"]] = cq.Workplane("YZ").workplane(offset=min(p["x0"], p["x1"])).center(p["y"], p["z"]).circle(p["r"]).extrude(abs(p["x1"] - p["x0"]))
        elif p["k"] == "sleeve":
            shapes["g_" + p["id"]] = cq.Workplane("XZ").workplane(offset=-p["y1"]).center(p["x"], p["z"]).circle(p["r"]).extrude(p["y1"] - p["y0"])
    print("xiao bbox", [round(v, 2) for v in (bb.xmin, bb.xmax, bb.ymin, bb.ymax, bb.zmin, bb.zmax)])
    P = dict(W)
    P["_xiao_raw"] = tessellate(x, 0.05, 0.25)
    for n, w in shapes.items():
        P[n] = tessellate(bent(w), 0.03, 0.15)
    with ProcessPoolExecutor(4, mp_context=get_context("spawn")) as ex:
        for n, g in ex.map(job, [(n, "step", p) for n, p in FROM_STEP.items()]):
            P[n] = g
            print(n, len(g["V"]), len(g["F"]), len(g["E"]), flush=True)
    pickle.dump(P, open(BUILD / "geom.pkl", "wb"))
    print(len(P), "parts")


if __name__ == "__main__":
    sys.exit(main())
