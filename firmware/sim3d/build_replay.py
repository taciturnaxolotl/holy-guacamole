"""Record the replays and put them in one self-contained page, with the live
match that web/build.sh made.

    python3 sim3d/build_replay.py build-sim3d build-web/live3d build-web/matches-3d.html

Run it from firmware/.
"""

import base64
import json
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CLIPS = ["hit", "flip", "drive", "drive-aware"]
# Seeds picked to be worth watching, not to be typical.
MATCHES = [("vertical", 1), ("bar", 1), ("drum", 1), ("wedge", 1), ("rammer", 1)]


def main():
    build, live, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]), Path(sys.argv[3])
    here = Path(__file__).resolve().parent
    vendor = here.parents[1] / "cad/viewer/src/vendor"

    def output(program, *args):
        done = subprocess.run([build / program, "record", *args], cwd=here.parent, check=True,
                              capture_output=True, text=True)
        return json.loads(done.stdout)

    def record(name):
        return output("run3d", name)

    def match(which):
        foe, seed = which
        m = output("fights3d", f"opponent={foe}", f"seed={seed}")
        flat = [max(-32768, min(32767, v)) for frame in m["frames"] for v in frame]
        m["width"] = len(m["frames"][0])
        m["frames"] = base64.b64encode(struct.pack(f"<{len(flat)}h", *flat)).decode()
        return m

    with ThreadPoolExecutor() as pool:
        matches = pool.map(match, MATCHES)
        clips = list(pool.map(record, CLIPS))
        matches = list(matches)
    page = (here / "replay.html").read_text()
    for mark, text in [("@@THREE@@", (vendor / "three.min.js").read_text()),
                       ("@@ORBIT@@", (vendor / "OrbitControls.js").read_text()),
                       ("@@LIVE@@", (live / "live3d.js").read_text()),
                       ("@@CLIPS@@", json.dumps(clips, separators=(",", ":"))),
                       ("@@MATCHES@@", json.dumps(matches, separators=(",", ":")))]:
        assert page.count(mark) == 1, mark
        page = page.replace(mark, text)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page)
    print(f"{out}: {len(page)} bytes")


main()
