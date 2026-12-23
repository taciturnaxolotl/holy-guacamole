"""Pack the robot's CAD, as the offline viewer has it, small enough for a game.

    python3 sim3d/web/robot.py out.json

Needs trimesh and fast-simplification.
"""

import base64
import json
import re
import sys
from pathlib import Path

import numpy as np
import trimesh

VIEWER = Path(__file__).resolve().parents[3] / "cad/viewer/holy-guacamole.html"
UNIT_MM = 0.003       # of the viewer's coordinates
WELD_MM = 0.3
# What shows from outside: material, then parts and how many triangles to keep.
LOOK = {
    "frame": {"upper": 9000, "lower": 9000, "top": 3056, "bot": 3500},
    "steel": {"ring": 3224},
    "tread": {"wheelL": 2000, "wheelR": 2000},
    "hub": {"hubL": 2000, "hubR": 2000},
    "liner": {"liner": 2000},
    "screw": {"pscrews": 2000, "bolts": 2000, "motorL": 1500, "motorR": 1500},
}

html = VIEWER.read_text()
start = html.rfind("[", 0, re.search(r'"n":\s*"lower"', html).start())
meta = {m["n"]: m for m in json.JSONDecoder().raw_decode(html[start:])[0]}
blob = base64.b64decode(max(re.findall(r"[A-Za-z0-9+/=]{100000,}", html), key=len))


def part(name, keep):
    m = meta[name]
    v = np.frombuffer(blob, np.int16, m["vn"] * 3, m["vo"]).reshape(-1, 3)
    f = np.frombuffer(blob, np.uint32 if m["u32"] else np.uint16, m["fn"] * 3, m["fo"])
    mesh = trimesh.Trimesh(v * UNIT_MM, f.reshape(-1, 3))
    mesh.merge_vertices()
    if len(mesh.faces) <= keep:
        return mesh
    # The viewer's meshes are full of slivers that stop the decimator, so close
    # those up first.
    mesh.vertices = np.round(mesh.vertices / WELD_MM) * WELD_MM
    mesh.merge_vertices()
    mesh.update_faces(mesh.nondegenerate_faces())
    mesh.update_faces(mesh.unique_faces())
    mesh.remove_unreferenced_vertices()
    return mesh.simplify_quadric_decimation(face_count=keep) if len(mesh.faces) > keep else mesh


groups = {k: trimesh.util.concatenate([part(n, keep) for n, keep in parts.items()])
          for k, parts in LOOK.items()}
# The CAD's teeth bite clockwise from above, as the real robot spins. The page's
# robot spins the other way, so its ring goes on the other way up.
groups["steel"].apply_scale([-1, 1, 1])
ring = groups["steel"].bounds[:, 2].mean()      # the sim's origin is the ring's middle
out = {}
for name, mesh in groups.items():
    v = np.round((mesh.vertices - [0, 0, ring]) / UNIT_MM).astype("<i2")
    f = mesh.faces.astype("<u2")
    assert len(v) < 65536, name
    out[name] = [base64.b64encode(a.tobytes()).decode() for a in (v, f)]
    print(name, len(f), "triangles", mesh.bounds.round(1).tolist())
Path(sys.argv[1]).write_text(json.dumps(out))
print(Path(sys.argv[1]).stat().st_size, "bytes")
