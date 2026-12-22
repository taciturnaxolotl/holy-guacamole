"""STEP -> meshes + true B-rep edges for render.py.

Reads the parts in ../../parts and ../../reference and writes one .npz per part into ./build. The edge polylines come from the CAD
topology, not from mesh angles, so the render gets the same clean edge lines a
CAD viewer draws.

    python tessellate.py [build_dir] [--cut]

--cut writes the y = 0 section halves (<part>.cut.npz) instead of whole parts.
"""
import sys
from pathlib import Path

import numpy as np
from OCP.BRep import BRep_Builder, BRep_Tool
from OCP.BRepAlgoAPI import BRepAlgoAPI_Common
from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.BRepLProp import BRepLProp_SLProps
from OCP.BRepAdaptor import BRepAdaptor_Surface
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox
from OCP.GCPnts import GCPnts_TangentialDeflection
from OCP.IFSelect import IFSelect_RetDone
from OCP.gp import gp_Pnt
from OCP.STEPControl import STEPControl_Reader
from OCP.TopAbs import TopAbs_EDGE, TopAbs_FACE, TopAbs_REVERSED, TopAbs_SOLID
from OCP.TopExp import TopExp, TopExp_Explorer
from OCP.TopLoc import TopLoc_Location
from OCP.TopoDS import TopoDS, TopoDS_Compound
from OCP.TopTools import TopTools_IndexedDataMapOfShapeListOfShape

HERE = Path(__file__).resolve().parent
CAD = HERE / "../.."
PARTS = [*(CAD / f"parts/frame/{n}.step" for n in ("lower", "upper", "top", "bot")), CAD / "parts/ring/ring.step", *(CAD / "reference").glob("*.step")]
CUT = "--cut" in sys.argv
_pos = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = Path(_pos[0]) if _pos else HERE / "build"
SMOOTH_DEG = 12  # edges whose two faces meet flatter than this are not drawn


def _cast(kind, s):
    for name in (kind, kind + "_s"):
        if hasattr(TopoDS, name):
            return getattr(TopoDS, name)(s)


def load(path):
    r = STEPControl_Reader()
    if r.ReadFile(str(path)) != IFSelect_RetDone:
        raise SystemExit(f"cannot read {path}")
    r.TransferRoots()
    return r.OneShape()


def mesh(shape, tol, ang):
    BRepMesh_IncrementalMesh(shape, tol, False, ang, True)
    V, F, n = [], [], 0
    ex = TopExp_Explorer(shape, TopAbs_FACE)
    while ex.More():
        face = _cast("Face", ex.Current())
        ex.Next()
        loc = TopLoc_Location()
        t = BRep_Tool.Triangulation_s(face, loc)
        if t is None:
            continue
        trsf = loc.Transformation()
        for i in range(1, t.NbNodes() + 1):
            p = t.Node(i).Transformed(trsf)
            V.append((p.X(), p.Y(), p.Z()))
        flip = face.Orientation() == TopAbs_REVERSED
        for i in range(1, t.NbTriangles() + 1):
            a, b, c = t.Triangle(i).Get()
            F.append((a + n - 1, (c if flip else b) + n - 1, (b if flip else c) + n - 1))
        n += t.NbNodes()
    return np.array(V, np.float32).reshape(-1, 3), np.array(F, np.int32).reshape(-1, 3)


def _normal(face, edge, u):
    """Surface normal of `face` at parameter u of `edge` (None if undefined)."""
    c2d, a, b = None, 0.0, 0.0
    try:
        got = BRep_Tool.CurveOnSurface_s(edge, face, 0.0, 0.0)
        c2d = got[0] if isinstance(got, tuple) else got
    except TypeError:
        pass
    if c2d is None:
        return None
    uv = c2d.Value(u)
    p = BRepLProp_SLProps(BRepAdaptor_Surface(face), uv.X(), uv.Y(), 1, 1e-6)
    if not p.IsNormalDefined():
        return None
    d = p.Normal()
    v = np.array([d.X(), d.Y(), d.Z()])
    return -v if face.Orientation() == TopAbs_REVERSED else v


def edges(shape):
    m = TopTools_IndexedDataMapOfShapeListOfShape()
    TopExp.MapShapesAndAncestors_s(shape, TopAbs_EDGE, TopAbs_FACE, m)
    out = []
    cos_t = np.cos(np.radians(SMOOTH_DEG))
    for i in range(1, m.Extent() + 1):
        e = _cast("Edge", m.FindKey(i))
        if BRep_Tool.Degenerated_s(e):
            continue
        faces = [_cast("Face", f) for f in m.FindFromIndex(i)]
        c = BRepAdaptor_Curve(e)
        u0, u1 = c.FirstParameter(), c.LastParameter()
        if len(faces) == 2:
            if faces[0].IsSame(faces[1]):
                continue  # seam of a closed surface
            a, b = (_normal(f, e, (u0 + u1) / 2) for f in faces)
            if a is not None and b is not None and float(a @ b) > cos_t:
                continue
        d = GCPnts_TangentialDeflection(c, 0.08, 0.02)
        pts = [d.Value(k) for k in range(1, d.NbPoints() + 1)]
        if len(pts) > 1:
            out.append(np.array([(p.X(), p.Y(), p.Z()) for p in pts], np.float32))
    return out


def section(shape):
    """The y >= 0 half, solid by solid, so the cut faces are real CAD faces."""
    half = BRepPrimAPI_MakeBox(gp_Pnt(-200, 0, -200), gp_Pnt(200, 200, 200)).Shape()
    out, bld = TopoDS_Compound(), BRep_Builder()
    bld.MakeCompound(out)
    ex = TopExp_Explorer(shape, TopAbs_SOLID)
    while ex.More():
        op = BRepAlgoAPI_Common(ex.Current(), half)
        ex.Next()
        if op.IsDone():
            bld.Add(out, op.Shape())
    return out


def convert(path, name, cut=False, tol=0.02, ang=0.12):
    s = load(path)
    if cut:
        s, name = section(s), name + ".cut"
    V, F = mesh(s, tol, ang)
    E = edges(s)
    np.savez_compressed(
        OUT / f"{name}.npz", V=V, F=F,
        P=np.concatenate(E) if E else np.zeros((0, 3), np.float32),
        N=np.array([len(e) for e in E], np.int32))
    print(f"{name:14s} {len(F):7d} tris {len(E):5d} edges", flush=True)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for p in sorted(PARTS):
        convert(p, p.stem, CUT)
