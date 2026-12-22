"""Render the README shots with Blender (Cycles, CPU).

    python render.py <shot> [build_dir] [--scale 1.0] [--samples 96]

Shots: hero, underside, exploded, internals, section, board-top, board-bottom.
See README.md in this folder for the full recipe.
"""
import argparse
import json
import math
from pathlib import Path

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
CAD = HERE / "../.."

ap = argparse.ArgumentParser()
ap.add_argument("shot")
ap.add_argument("build", nargs="?", default=str(HERE / "build"))
ap.add_argument("--scale", type=float, default=1.0)
ap.add_argument("--samples", type=int, default=96)
ap.add_argument("--color", choices=("black", "grey", "green"), default="black", help="frame, plates and hubs: dyed black MJF, raw grey MJF, or the old avocado scheme")
ap.add_argument("--edges", action="store_true", help="draw the thin black part edges")
ap.add_argument("--grid", action="store_true", help="draw the ground grid and axes")
args = ap.parse_args()
B = Path(args.build)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ------------------------------------------------------------------ materials
FLESH, SKIN, TREAD = "#a3bc6c", "#35543a", "#cf7440"
COL = dict(
    lower=FLESH, upper=FLESH, top=SKIN, bot=SKIN,
    wheelL=TREAD, wheelR=TREAD, hubL="#e6e4dc", hubR="#e6e4dc",
    ring="#8b9097", liner="#dfe6c8", motorL="#4a4d52", motorR="#4a4d52",
    brgL="#b9bdc2", brgR="#b9bdc2", battery="#4a6a8c", escd="#3d5273",
    rx="#4b4f57", ledT="#f08a2c", ledB="#f08a2c", switch="#c9a14a", usbf="#5b5f66",
    bolts="#8f949b", pscrews="#5a5e65", nuts="#c7a24f", inserts="#c7a24f",
    pcbscrews="#8f949b", mscrews="#5a5e65", wscrews="#5a5e65", escwires="#444444")
INK = "#0d0f0a"
GREEN = "#6f9a4a"                   # TPU
if args.color != "green":           # MJF frame, plates and hubs, with green TPU ear liners
    mjf = dict(grey="#77797b", black="#27282a")[args.color]
    if args.color == "black" and args.shot in ("exploded", "internals"):
        mjf = "#333437"             # a touch lighter, so the pockets still read
    COL.update(lower=mjf, upper=mjf, hubL=mjf, hubR=mjf, top=mjf, bot=mjf, liner=GREEN)
    if args.color == "black" and args.shot == "section":    # touching parts in different tones, as there are no edges
        COL.update(upper="#404145", hubL="#56575b", hubR="#56575b")


def lin(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c] + [1]


_m = {}


def finish(m, p, radius=.22):
    """Matte plastic. The bevel node rounds the shading at every edge, so edges catch a little light without drawn lines."""
    p.inputs["Metallic"].default_value, p.inputs["Roughness"].default_value = 0, .55
    p.inputs["Specular IOR Level"].default_value = .16
    b = m.node_tree.nodes.new("ShaderNodeBevel")
    b.samples, b.inputs["Radius"].default_value = 4, radius
    m.node_tree.links.new(b.outputs[0], p.inputs["Normal"])


def tint(h, k):
    """Mix a colour towards white."""
    c = [int(h.lstrip("#")[i:i + 2], 16) for i in (0, 2, 4)]
    return "#" + "".join(f"{round(x + (255 - x) * k):02x}" for x in c)


def mat(color, emit=False):
    key = (color, emit)
    if key in _m:
        return _m[key]
    m = bpy.data.materials.new(str(key))
    m.use_nodes = True
    nt = m.node_tree
    if emit:
        nt.nodes.clear()
        e, o = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
        e.inputs[0].default_value = lin(color)
        nt.links.new(e.outputs[0], o.inputs[0])
    else:
        p = nt.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = lin(color)
        finish(m, p)
    _m[key] = m
    return m


# ------------------------------------------------------------------- geometry
PARTS = {}      # name -> list of objects, so shots can hide or move a part


def add(name, ob):
    scene.collection.objects.link(ob)
    PARTS.setdefault(name, []).append(ob)
    return ob


def mesh_ob(name, V, F, material, smooth=25):
    me = bpy.data.meshes.new(name)
    me.from_pydata(V.tolist() if hasattr(V, "tolist") else V, [], F.tolist() if hasattr(F, "tolist") else F)
    me.materials.append(material)
    ob = add(name, bpy.data.objects.new(name, me))
    if smooth:
        me.shade_smooth()
        me.set_sharp_from_angle(angle=math.radians(smooth))
    return ob


def line_ob(name, polylines, r, color=INK):
    cu = bpy.data.curves.new(name + "_edges", "CURVE")
    cu.dimensions, cu.bevel_depth, cu.bevel_resolution = "3D", r, 0
    for p in polylines:
        s = cu.splines.new("POLY")
        s.points.add(len(p) - 1)
        s.points.foreach_set("co", np.c_[p, np.ones(len(p))].astype(np.float32).ravel())
    cu.materials.append(mat(color, emit=True))
    return add(name, bpy.data.objects.new(name + "_edges", cu))


def weld(V, F):
    q, inv = np.unique(np.round(V / 1e-4).astype(np.int64), axis=0, return_inverse=True)
    F = inv.ravel()[F]
    ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])
    return q * 1e-4, F[ok]


def sharp(V, F, deg=30):
    """Crease edges of a plain mesh, for the parts that only exist as STL."""
    n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    E = {}
    for i, f in enumerate(F):
        for a, b in ((0, 1), (1, 2), (2, 0)):
            E.setdefault((min(f[a], f[b]), max(f[a], f[b])), []).append(i)
    c = math.cos(math.radians(deg))
    return [V[list(e)] for e, fs in E.items() if len(fs) != 2 or n[fs[0]] @ n[fs[1]] < c]


def read_stl(path):
    d = path.read_bytes()
    if d[:5] == b"solid" and b"facet" in d[:300]:
        v = np.array([l.split()[1:] for l in d.decode().splitlines() if l.strip().startswith("vertex")], float)
    else:
        k = np.frombuffer(d, "<u4", 1, 80)[0]
        v = np.frombuffer(d, np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]), k, 84)["v"].reshape(-1, 3).astype(float)
    return weld(v, np.arange(len(v)).reshape(-1, 3))


def part(name, edge, cut=False):
    m = mat(COL[name])
    z = B / (f"{name}.cut.npz" if cut else f"{name}.npz")
    if z.exists():
        d = np.load(z)
        if not len(d["F"]):                             # nothing left on this side of the cut
            return
        V, F = weld(d["V"].astype(float), d["F"])
        ob = mesh_ob(name, V, F, m)
        if cut:                                         # cut faces a step lighter than what lies behind them
            ob.data.materials.append(mat(tint(COL[name], .13)))
            ob.data.polygons.foreach_set("material_index", (np.abs(V[F][:, :, 1]).max(1) < 1e-3).astype(np.int32))
        i = np.r_[0, np.cumsum(d["N"])]
        L = [d["P"][a:b] for a, b in zip(i[:-1], i[1:])]
    else:
        V, F = read_stl(B / f"v33m_{name}.stl")
        ob = mesh_ob(name, V, F, m)
        L = sharp(V, F)
        if name == "escd":                              # chips stand proud of the PCB, on the S face
            ob.data.materials.append(mat("#26272a"))
            ob.data.polygons.foreach_set("material_index", (V[F][:, :, 1].min(1) < -37.76).astype(np.int32))
    if edge:
        line_ob(name, L, edge)


def box(name, b, color, edge):
    x0, x1, y0, y1, z0, z1 = b
    V = np.array([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], float)
    F = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    mesh_ob(name, V, F, mat(color), 0)
    line_ob(name, [V[[a, b]] for a, b in ((0, 1), (0, 2), (0, 4), (1, 3), (1, 5), (2, 3), (2, 6), (3, 7), (4, 5), (4, 6), (5, 7), (6, 7))], edge)


def cyl(name, p0, p1, r, color, edge=0):
    p0, p1 = Vector(p0), Vector(p1)
    d = (p1 - p0).normalized()
    u = d.orthogonal().normalized()
    w = d.cross(u)
    n = 40
    ring = [[p + (u * math.cos(t) + w * math.sin(t)) * r for t in np.linspace(0, 2 * math.pi, n + 1)] for p in (p0, p1)]
    V = np.array([tuple(v) for q in ring for v in q[:-1]])
    F = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))]
    mesh_ob(name, V, F, mat(color))
    if edge:
        line_ob(name, [np.array([tuple(v) for v in q]) for q in ring], edge)


def spline(P, n=24):
    """Smooth curve through the points (centripetal Catmull-Rom)."""
    P = np.array(P, float)
    P = np.r_[[2 * P[0] - P[1]], P, [2 * P[-1] - P[-2]]]
    out = []
    for p0, p1, p2, p3 in zip(P, P[1:], P[2:], P[3:]):
        t1 = np.linalg.norm(p1 - p0) ** .5
        t2 = t1 + np.linalg.norm(p2 - p1) ** .5
        t3 = t2 + np.linalg.norm(p3 - p2) ** .5
        for t in np.linspace(t1, t2, n, endpoint=False):
            a1, a2, a3 = (t1 - t) / t1 * p0 + t / t1 * p1, (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2, (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            b1, b2 = (t2 - t) / t2 * a1 + t / t2 * a2, (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
            out.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
    return np.array(out + [P[-2]])


def relax(p, mm=1.6):
    """Ease the tight kinks out of a sampled wire, ends fixed."""
    step = np.linalg.norm(np.diff(p, axis=0), axis=1).mean()
    k = max(1, int(mm / step))
    g = np.exp(-.5 * (np.arange(-3 * k, 3 * k + 1) / k) ** 2)
    q = np.r_[2 * p[0] - p[3 * k:0:-1], p, 2 * p[-1] - p[-2:-3 * k - 2:-1]]
    return np.stack([np.convolve(q[:, i], g / g.sum(), "valid") for i in range(3)], 1)


def motor_leads(s, z):
    """The three motor leads as one tidy ribbon: out of the bullets, round, and along the gap to the motor.
    The slack loops of the real 70 mm leads are left out."""
    for k, c in enumerate(PHASE):
        o = k - 1
        P = [(4.5, -32.1, z[k]), (2.4, -31.2, z[k]), (2.2 + .4 * o, -28.8, 14.6 + 1.3 * o), (6, -27.2 - .5 * o, 14.4 + 1.0 * o),
             (13, -26.6 - .5 * o, 14.4 + 1.0 * o), (19, -23.4 - .5 * o, 14.4 + 1.0 * o), (24.4, -20.7, 14.5 + 1.0 * o), (29, -20.6, 14.5 + 1.0 * o)]
        yield spline([(s * x, y, zz) for x, y, zz in P]), .55, c


PHASE = ["#3f6fae", "#d3a63a", "#dcdcd8"]


def harness(edge, skip=()):
    """Wires and plugs from the collision-checked harness samples, smoothed. skip: wire ids and plug ids to leave out."""
    H = json.loads((CAD / "harness/harness_samples.json").read_text())
    red, blk, wht, yel = "#b8352c", "#232326", "#dcdcd8", "#d3a63a"
    C = dict(bat=[red, blk], sw=[red, red], escpwr=[red, blk], phE=PHASE, phW=PHASE, escsig=[blk, wht, yel, blk],
             rx=[red, blk, wht, yel], ledT=[wht], ledB=[wht] * 2, usb=["#b08c3c"], bal=[red, blk, wht, yel])
    z = [q["z"] for q in H["plugs"] if q["id"] in ("BE0", "BE1", "BE2")]
    runs = [w for s, i in ((1, "phE"), (-1, "phW")) if i not in skip for w in motor_leads(s, z)]
    for w in H["wires"]:
        if w["id"] in skip or w["id"] in ("phE", "phW") and w["i"] > 2 or w["id"] == "ledB" and w["i"]:
            continue
        c = C[w["id"]][w["i"] % len(C[w["id"]])]
        p = np.array(w["pts"])
        if w["w"]:                                      # flat USB ribbon, width along x
            h = np.array([w["w"] / 2, 0, 0])
            V = np.r_[p - h, p + h]
            k = len(p)
            mesh_ob("wires", V, [(i, i + 1, k + i + 1, k + i) for i in range(k - 1)], mat(c))
            continue
        runs.append((relax(p, .8 if len(p) < 150 else 1.6), w["r"], c))
        if w["id"] in ("phE", "phW"):                   # solder joint on the ESC pad
            bpy.ops.mesh.primitive_uv_sphere_add(radius=.85, location=p[0], segments=24, ring_count=12)
            o = bpy.context.object
            o.scale = (1.2, .7, 1)
            o.data.materials.append(mat("#b9bdc2"))
            o.data.shade_smooth()
            PARTS.setdefault("wires", []).append(o)
    for p, rad, c in runs:
        ob = line_ob("wires", [p], rad, c)
        ob.data.bevel_resolution, ob.data.use_fill_caps = 6, True
        ob.data.splines[0].use_smooth = True
        ob.data.materials[0] = mat(c)
    for q in H["plugs"]:
        if q.get("hidden") or q["id"] in skip:
            continue
        if q["k"] == "box":
            box("plugs", q["b"], "#e4e0d4" if q["id"] != "USBp" else "#8c9298", edge)
        elif q["k"] == "bullet":
            c = "#1c1c1e"                               # heat shrink
            s = math.copysign(1, q["x1"] - q["x0"])
            P = lambda x: (x, q["y"], q["z"])
            cyl("plugs", P(q["x0"]), P(q["xm"] - .5 * s), q["r"] * .95, c, edge)
            cyl("plugs", P(q["xm"] - .5 * s), P(q["xm"] + .5 * s), q["r"] * .82, "#d4af37")
            cyl("plugs", P(q["xm"] + .5 * s), P(q["x1"]), q["r"], c, edge)
        elif q["k"] == "sleeve":
            cyl("plugs", (q["x"], q["y0"], q["z"]), (q["x"], q["y1"], q["z"]), q["r"], "#1c1c1e")
        elif q["k"] == "xt30":                          # cable-side plug, mated on the board connector
            (x, y0), (_, y1) = q["pins"]
            cy = (y0 + y1) / 2
            for hx, hy, z0, z1 in ((2.8, 5.3, 9.4, 15.2), (2.45, 4.9, 15.2, 19.8)):
                c = 1.7 * q["ch"]                       # the two chamfered corners that key it
                pts = [(-hx, -hy), (hx, -hy), (hx, hy - 1.7), (hx - 1.7, hy), (-hx + 1.7, hy), (-hx, hy - 1.7)]
                pts = [(x + a, cy + b) for a, b in pts]
                n = len(pts)
                V = np.array([(a, b, z) for z in (z0, z1) for a, b in pts])
                F = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))]
                mesh_ob("plugs", V, F, mat("#d9a93a"), 0)
                line_ob("plugs", [np.r_[V[k:k + n], V[k:k + 1]] for k in (0, n)] + [V[[i, i + n]] for i in range(n)], edge)
            for y in (y0, y1):
                cyl("plugs", (x, y, 19.8), (x, y, 23.3), 1.7, "#1c1c1e", edge)


def board(z0=0.9):
    """The real rev 2 board: KiCad's own GLB export (copper, mask, silk, parts)."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(B / "board.glb"))
    new = [o for o in bpy.data.objects if o not in before]
    root = bpy.data.objects.new("board", None)
    scene.collection.objects.link(root)
    for o in new:
        if o.parent is None:
            o.parent = root
    root.scale = (1000,) * 3
    root.location = (-80, 65.5, z0 + .08)               # board centre is (80, 65.5) on the KiCad sheet
    # KiCad exports flat CAD colours; retune the board layers only
    names = {"silkscreen": "#f1f0e8", "soldermask": "#1f6b3c", "pad": "#bd9c60",
             "copper": "#74b88f", "via": "#74b88f", "PCB": "#8a8a5c", "XT30": "#d0a236"}
    GOLD = {(.9, .78, .39), (1, .62, .22), (.6, .54, 0)}      # KiCad's bright pin and pad golds
    for o in new:
        if o.type != "MESH":
            continue
        hit = [v for k, v in names.items() if ("guac_" + k) in o.data.name or (k == "XT30" and k in o.data.name)]
        if hit:
            for i in range(len(o.data.materials)):
                if hit[0] != names["XT30"] or i == len(o.data.materials) - 1 or "UPB-F" in o.data.name and i == 0:
                    o.data.materials[i] = mat(hit[0])
        for m in o.data.materials:
            p = m.node_tree.nodes.get("Principled BSDF")
            if p:                                       # dead matte: any sheen makes a flat board look like plastic
                for l in list(p.inputs["Normal"].links):
                    m.node_tree.links.remove(l)
                p.inputs["Metallic"].default_value, p.inputs["Roughness"].default_value = 0, 1
                p.inputs["Specular IOR Level"].default_value = 0
                b = tuple(round(x, 2) for x in p.inputs["Base Color"].default_value[:3])
                if b in GOLD:
                    p.inputs["Base Color"].default_value = lin("#b9975a")
    m = mat("#0b4523").copy()                           # see-through mask, so the copper shows as it does on a real board
    m.node_tree.nodes["Principled BSDF"].inputs["Alpha"].default_value = .8
    for o in new:
        if o.type == "MESH" and "guac_soldermask" in o.data.name:
            for i in range(len(o.data.materials)):
                o.data.materials[i] = m
        elif o.type == "MESH" and "guac_PCB" in o.data.name:    # bare laminate reads dark green under the mask, tan on the edges
            o.data.materials.append(mat("#10331d"))
            n = np.array([f.normal[:] for f in o.data.polygons])
            o.data.polygons.foreach_set("material_index", (np.abs(n).argmax(1) == np.abs(n).sum(0).argmax()).astype(np.int32) * (len(o.data.materials) - 1))
    PARTS["board"] = [root]
    PARTS["board_meshes"] = [o for o in new if o.type == "MESH"]


# ---------------------------------------------------------------------- stage
def grid(z, half=420, minor=5, major=25, w=.09, fade=(60, 330), axes=True):
    """CAD-viewer ground grid: faint minor lines, brighter majors, muted green axes."""
    if not args.grid:
        return
    V, F, C = [], [], []

    def strip(a, b, w, col):
        a, b = np.array(a, float), np.array(b, float)
        d = (b - a) / np.linalg.norm(b - a)
        s = np.array([-d[1], d[0]]) * w
        k = 60
        i0 = len(V)
        for t in np.linspace(0, 1, k + 1):
            p = a + (b - a) * t
            f = np.clip((fade[1] - np.hypot(*p)) / (fade[1] - fade[0]), 0, 1) ** 1.5
            for q in (p - s, p + s):
                V.append((*q, z))
                C.append((*[c * f for c in col[:3]], 1))
        for i in range(k):
            j = i0 + 2 * i
            F.append((j, j + 1, j + 3, j + 2))

    lo, hi, ax = lin("#2b2d2a"), lin("#474a45"), lin("#6f8a4c")
    for i in range(-half // minor, half // minor + 1):
        c = i * minor
        if c == 0 and axes:
            continue
        M = c % major == 0
        for a, b in (((c, -half), (c, half)), ((-half, c), (half, c))):
            strip(a, b, w * (1.5 if M else 1), hi if M else lo)
    if axes:
        for a, b in (((0, -half), (0, half)), ((-half, 0), (half, 0))):
            strip(a, b, w * 3, ax)
        for c in range(-half // major * major, half + 1, major * 2):
            if c:
                strip((c, -3), (c, 3), w * 2.4, ax)
                strip((-3, c), (3, c), w * 2.4, ax)
    me = bpy.data.meshes.new("grid")
    me.from_pydata(V, [], F)
    at = me.color_attributes.new("c", "FLOAT_COLOR", "POINT")
    at.data.foreach_set("color", np.array(C, np.float32).ravel())
    m = bpy.data.materials.new("grid")
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    a, e, o = (nt.nodes.new(k) for k in ("ShaderNodeVertexColor", "ShaderNodeEmission", "ShaderNodeOutputMaterial"))
    a.layer_name = "c"
    nt.links.new(a.outputs[0], e.inputs[0])
    nt.links.new(e.outputs[0], o.inputs[0])
    me.materials.append(m)
    ob = add("grid", bpy.data.objects.new("grid", me))
    for k in ("visible_diffuse", "visible_glossy", "visible_shadow", "visible_transmission"):
        setattr(ob, k, False)


def lights():
    """Classic CAD shading: shadowless directional lights plus flat ambient, so a
    flat face is one flat colour and only the angle to the light changes the tone."""
    def sun(direction, power):
        d = bpy.data.lights.new("s", "SUN")
        d.energy, d.angle, d.use_shadow = power, 0, False
        o = bpy.data.objects.new("s", d)
        scene.collection.objects.link(o)
        o.rotation_euler = Vector(direction).to_track_quat("-Z", "Y").to_euler()
    sun((.25, .45, -1), 1.75)
    sun((-.8, .55, -.25), .75)
    w = bpy.data.worlds.new("w")
    scene.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = .4


def camera(loc, tgt, lens, w, h, up=None):
    c = bpy.data.cameras.new("cam")
    c.lens, c.clip_start, c.clip_end = lens, 1, 5000
    o = bpy.data.objects.new("cam", c)
    scene.collection.objects.link(o)
    o.location = loc
    q = (Vector(tgt) - Vector(loc)).to_track_quat("-Z", "Y")
    o.rotation_euler = q.to_euler()
    scene.camera = o
    scene.render.resolution_x, scene.render.resolution_y = int(w * args.scale), int(h * args.scale)
    return o


def cut_plain(names, y=0.0):
    """Section the parts that have no STEP (wires, plugs, fasteners, board) at y."""
    import bmesh
    for n in names:
        for ob in list(PARTS.get(n, [])):
            if ob.type == "CURVE":
                r, m, res = ob.data.bevel_depth, ob.data.materials[0], ob.data.bevel_resolution
                keep = []
                for s in ob.data.splines:
                    p = np.array([q.co[:3] for q in s.points])
                    ok = p[:, 1] >= y
                    for run in np.split(np.arange(len(p)), np.flatnonzero(np.diff(ok)) + 1):
                        if ok[run[0]] and len(run) > 1:
                            keep.append(p[run])
                PARTS[n].remove(ob)
                bpy.data.objects.remove(ob)
                if keep:
                    o = line_ob(n, keep, r)
                    o.data.materials[0], o.data.bevel_resolution, o.data.use_fill_caps = m, res, True
                continue
            bm = bmesh.new()
            bm.from_mesh(ob.data)
            bm.transform(ob.matrix_world)
            r = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, y, 0),
                                       plane_no=(0, 1, 0), clear_inner=True, dist=1e-5)
            es = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
            if es:
                bmesh.ops.triangle_fill(bm, use_beauty=True, edges=es, normal=(0, -1, 0))
            bm.to_mesh(ob.data)
            bm.free()
            ob.parent = None
            ob.matrix_world = Matrix.Identity(4)


def sockets(name, af, up):
    """Dark hex recess on every screw head of a part. up: the heads face +z."""
    for ob in PARTS[name][:1]:
        V = np.array([v.co[:] for v in ob.data.vertices])
        z = V[:, 2].max() if up else V[:, 2].min()
        top = V[np.abs(V[:, 2] - z) < .02]
        while len(top):
            near = np.linalg.norm(top[:, :2] - top[0, :2], axis=1) < 8
            c = (top[near].min(0) + top[near].max(0)) / 2
            top = top[~near]
            t = np.arange(6) * math.pi / 3
            H = np.c_[c[0] + af / 3 ** .5 * np.cos(t), c[1] + af / 3 ** .5 * np.sin(t), np.full(6, z + (.03 if up else -.03))]
            mesh_ob(name, H, [tuple(range(6)) if up else tuple(range(5, -1, -1))], mat("#17181a"), 0)


def round_box(name, r):
    for ob in PARTS[name]:
        if ob.type == "MESH":
            b = ob.modifiers.new("b", "BEVEL")
            b.width, b.segments, b.limit_method = r, 6, "ANGLE"


def move(names, dz=0, dx=0, dy=0):
    for n in names:
        for o in PARTS.get(n, []):
            o.location = o.location + Vector((dx, dy, dz))


# ---------------------------------------------------------------------- shots
S = args.shot
EDGE = .11 if args.edges else 0
ALL = ["lower", "upper", "top", "bot", "wheelL", "wheelR", "hubL", "hubR", "ring", "liner", "motorL", "motorR",
       "brgL", "brgR", "battery", "escd", "rx", "ledT", "ledB", "switch", "usbf", "bolts", "pscrews", "nuts",
       "inserts", "pcbscrews", "mscrews", "wscrews"]
ANCHORS = {}

if S in ("hero", "underside"):
    for n in ALL:
        part(n, EDGE)
    sockets("pscrews", 2, True)
    sockets("pscrews", 2, False)
    sockets("bolts", 2, False)
    board()
    harness(EDGE)
    if S == "hero":
        lights()
        camera((300, -200, 215), (0, 0, 5), 74, 2400, 1350)
    else:
        bpy.context.view_layer.update()
        for o in list(scene.objects):                   # roll the bot over so the grid stays a floor
            if o.parent is None:
                o.matrix_world = Matrix.Rotation(math.pi, 4, "X") @ o.matrix_world
        grid(-35.5)
        lights()
        camera((-200, -315, 210), (0, 4, -16), 78, 2400, 1350)

elif S == "internals":
    for n in ALL:
        if n not in ("upper", "top", "battery", "nuts", "inserts", "ledT", "pscrews", "ring", "liner", "rx"):
            part(n, EDGE * .8)
    part("ring", EDGE * .8)
    part("liner", EDGE * .8)
    part("rx", EDGE * .8)
    board()
    # the battery, top LED and upper half are off in this shot, so leave out what plugs into them
    harness(EDGE * .8, skip=("bat", "bal", "ledT", "J6", "XH"))
    cyl("backing", (0, 0, -.6), (0, 0, -.5), 66, COL["bot"])    # keeps the page from showing through the plate gap
    grid(-6.5)
    lights()
    camera((95, -270, 285), (0, 0, 2), 70, 2400, 1500)

elif S == "exploded":
    e = EDGE * 1.25
    for n in ALL:
        part(n, e)
    round_box("battery", 1.6)
    sockets("bolts", 2, False)
    board()
    dz = dict(top=172, ledT=158, upper=82, nuts=82, rx=106, battery=126, ring=36, liner=36, switch=108,
              usbf=108, escd=48, mscrews=0, wscrews=0, lower=-14, inserts=0, pcbscrews=-98, board=-66, bot=-112,
              ledB=-92, bolts=-146)
    for k, v in dz.items():
        move([k], v)
    move(["switch", "usbf"], dy=36)
    for s, a in ((1, "R"), (-1, "L")):
        move(["motor" + a], dx=s * 14, dz=6)
        move(["wheel" + a, "hub" + a], dx=s * 42, dz=6)
        move(["brg" + a], dx=s * 62, dz=6)
    for n in ("pscrews", "inserts", "mscrews", "wscrews"):  # these span several levels, so leave them out
        for o in PARTS.pop(n):
            bpy.data.objects.remove(o)
    grid(-150, half=700, w=.16, fade=(120, 560))
    lights()
    camera((330, -560, 300), (0, 0, 35), 58, 2400, 2300)
    ANCHORS = dict(led=(-38, -38, 185), battery=(-8.5, -10, 143), rx=(-5.5, -50, 133), esc=(-12, -38, 68), wheel=(-100.8, -18, 15.1),
                   board=(-19, -34, -63), switch=(-3, 81, 132), liner=(56.8, 35.3, 48), motor=(51.8, -13, 31.6), bearing=(127.4, -5, 22.7))

elif S == "section":
    for n in ALL:
        part(n, EDGE, cut=True)
    board()
    bpy.context.view_layer.update()
    cut_plain([n for n in ALL if not (B / f"{n}.cut.npz").exists()] + ["board_meshes"])
    box("cap", (-20, 20, -.03, 0, .9, 2.5), "#8a8a5c", EDGE * .7)   # clean face over the cut board
    lights()
    camera((0, -900, 40), (0, 0, 14.5), 168, 2400, 760)

elif S in ("board-top", "board-bottom"):
    board(0)
    if S == "board-bottom":
        PARTS["board"][0].rotation_euler = (0, math.pi, 0)
        PARTS["board"][0].location = (80, 65.5, 1.6)
        grid(-.05, half=160, minor=2, major=10, w=.04, fade=(30, 130), axes=False)
    else:
        grid(-.05, half=160, minor=2, major=10, w=.04, fade=(30, 130), axes=False)
    lights()
    camera((-62, -120, 150), (1, 0, 0), 84, 1500, 1500)
else:
    raise SystemExit(f"unknown shot {S}")

# --------------------------------------------------------------------- render
r = scene.render
r.engine = "CYCLES"
c = scene.cycles
c.device, c.samples, c.use_denoising, c.denoiser = "CPU", args.samples, True, "OPENIMAGEDENOISE"
c.max_bounces, c.diffuse_bounces, c.glossy_bounces = 4, 3, 2
c.use_adaptive_sampling, c.adaptive_threshold = True, .02
r.film_transparent = True
scene.view_settings.view_transform = "Standard"
r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGBA"
r.filepath = str(B / f"{S}.png")
bpy.context.view_layer.update()
if ANCHORS:
    A = {k: tuple(world_to_camera_view(scene, scene.camera, Vector(v)))[:2] for k, v in ANCHORS.items()}
    (B / f"{S}.anchors.json").write_text(json.dumps(A))
bpy.ops.render.render(write_still=True)
