"""Put the page, the robot, three.js, MuJoCo and the compiled match in one file."""

import base64
import gzip
import json
import re
import sys
from pathlib import Path

parts, out = Path(sys.argv[1]), Path(sys.argv[2])
here = Path(__file__).resolve().parent
sim3d = here.parent


def fill(name, marks):
    text = (here / name).read_text()
    for mark, value in marks.items():
        assert text.count(f"@@{mark}@@") == 1, mark
        text = text.replace(f"@@{mark}@@", value)
    return text


def squash(path):
    return base64.b64encode(gzip.compress(path.read_bytes(), 9, mtime=0)).decode()


arena = re.sub(r"</?mujoco[^>]*>", "", (sim3d / "arena.xml").read_text())
foes = {p.stem: p.read_text().replace('<include file="../arena.xml"/>', arena)
        for p in sorted((sim3d / "foes").glob("*.xml"))}
mujoco = (parts / "package/mujoco.js").read_text()
assert mujoco.count("export default loadMujoco;") == 1 and "</script" not in mujoco

live = fill("live.js", {
    "MUJOCO_JS": mujoco.replace("export default loadMujoco;", ""),
    "FOES": json.dumps(foes),
    "MUJOCO_WASM": squash(parts / "package/mujoco.wasm"),
    "MATCH_WASM": squash(parts / "match.wasm"),
})
page = fill("index.html", {
    "THREE": (sim3d.parents[1] / "cad/viewer/src/vendor/three.min.js").read_text(),
    "LIVE": live,
    "ROBOT": (parts / "robot.json").read_text(),
    "SOUND": (here / "sound.js").read_text(),
    "GAME": (here / "game.js").read_text(),
})
out.write_text(page)
print(f"{out}: {len(page)} bytes")
