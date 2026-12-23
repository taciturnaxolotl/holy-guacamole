"""Draws the opponents that are real robots next to the melty.

    pip install mujoco pillow
    MUJOCO_GL=osmesa python3 sim3d/foes/picture.py out.png    # or egl; a Mac needs neither

Shows what the simulator collides, not what the robots look like.
"""
import sys
from pathlib import Path

import mujoco
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).parent
BOTS = [("viper_wedge", "Viper wedge", "313 g, no weapon"),
        ("viper_bar", "Viper bar", "428 g, 60 J bar on top"),
        ("viper_drum", "Viper drum", "446 g, 14 J drum"),
        ("ddt", "DDT", "454 g, 139 J blade underneath"),
        ("forked_vert", "Forked vertical", "385 g, 49 J blade between forks"),
        ("viper_lifter", "Viper lifter", "427 g, lifts 190 mm"),
        ("helix", "Helix", "454 g, 128 J ring all round")]
W, H = 960, 520
STEEL, RED, GREY, BLACK, GREEN = ((.72, .74, .78, 1), (.85, .2, .2, 1), (.36, .45, .58, 1),
                                 (.13, .13, .14, 1), (.42, .6, .22, 1))


def colour(name):
    if name in ("roof",) or name.startswith("wall") or "sweep" in name or "skid" in name:
        return (0, 0, 0, 0)
    if name == "floor":
        return (1, 1, 1, 1)
    if name.startswith(("bite", "weapon", "foe_arm", "foe_scoop")):
        return RED
    if name.startswith(("ring", "tooth")):
        return STEEL
    if name == "frame":
        return GREEN
    return GREY if name.startswith("foe") else BLACK


def draw(name):
    spec = mujoco.MjSpec.from_file(str(HERE / f"{name}.xml"))
    spec.visual.global_.offwidth, spec.visual.global_.offheight = W, H
    spec.visual.headlight.ambient[:] = .6
    spec.visual.headlight.diffuse[:] = .55
    spec.visual.headlight.specular[:] = .1
    m = spec.compile()
    d = mujoco.MjData(m)
    for g in range(m.ngeom):
        m.geom_rgba[g] = colour(m.geom(g).name)
    m.geom_size[m.geom("floor").id][:2] = 0           # endless
    foe = m.jnt_qposadr[m.joint("foe").id]
    d.qpos[foe:foe + 7] = [.23, 0, d.qpos[foe + 2], 0, 0, 0, 1]     # facing the melty
    if name == "viper_lifter":
        d.joint("foe_arm").qpos[0] = .5
    mujoco.mj_forward(m, d)
    eye = mujoco.MjvCamera()
    eye.lookat[:] = [.12, 0, .025]
    eye.distance, eye.azimuth, eye.elevation = .46, 62, -38
    with mujoco.Renderer(m, H, W) as r:
        r.update_scene(d, eye)
        return Image.fromarray(r.render())


sheet = Image.new("RGB", (2 * W, (len(BOTS) + 1) // 2 * H), "#efefef")
pen = ImageDraw.Draw(sheet)
for k, (name, title, facts) in enumerate(BOTS):
    x, y = W * (k % 2), H * (k // 2)
    sheet.paste(draw(name), (x, y))
    pen.text((x + 32, y + 24), title, fill="#222", font=ImageFont.load_default(44))
    pen.text((x + 32, y + 78), facts, fill="#555", font=ImageFont.load_default(28))
sheet.save(sys.argv[1])
