"""Put live.js, MuJoCo and the compiled match in one script, live3d.js."""

import base64
import gzip
import json
import re
import sys
from pathlib import Path

out, here = Path(sys.argv[1]), Path(__file__).resolve().parent
sim3d = here.parent
arena = re.sub(r"</?mujoco[^>]*>", "", (sim3d / "arena.xml").read_text())
foes = {p.stem: p.read_text().replace('<include file="../arena.xml"/>', arena)
        for p in sorted((sim3d / "foes").glob("*.xml"))}
squash = lambda path: base64.b64encode(gzip.compress(path.read_bytes(), 9, mtime=0)).decode()
mujoco = (out / "package/mujoco.js").read_text()
assert mujoco.count("export default loadMujoco;") == 1 and "</script" not in mujoco
mujoco = mujoco.replace("export default loadMujoco;", "")

script = (here / "live.js").read_text()
for mark, text in [("@@MUJOCO_JS@@", mujoco), ("@@FOES@@", json.dumps(foes)),
                   ("@@MUJOCO_WASM@@", squash(out / "package/mujoco.wasm")),
                   ("@@MATCH_WASM@@", squash(out / "match.wasm"))]:
    assert script.count(mark) == 1, mark
    script = script.replace(mark, text)
(out / "live3d.js").write_text(script)
print(f"{out / 'live3d.js'}: {len(script)} bytes")
