"""Record the replays and put them in one self-contained page.

    python3 sim3d/build_replay.py build-sim3d/run3d build-web/replay-3d.html

Run it from firmware/.
"""

import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CLIPS = ["hit", "flip", "drive", "drive-aware"]


def main():
    run3d, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2])
    here = Path(__file__).resolve().parent
    vendor = here.parents[1] / "cad/viewer/src/vendor"

    def record(name):
        done = subprocess.run([run3d, "record", name], cwd=here.parent, check=True,
                              capture_output=True, text=True)
        return json.loads(done.stdout)

    with ThreadPoolExecutor() as pool:
        clips = list(pool.map(record, CLIPS))
    page = (here / "replay.html").read_text()
    for mark, text in [("@@THREE@@", (vendor / "three.min.js").read_text()),
                       ("@@ORBIT@@", (vendor / "OrbitControls.js").read_text()),
                       ("@@CLIPS@@", json.dumps(clips, separators=(",", ":")))]:
        assert page.count(mark) == 1, mark
        page = page.replace(mark, text)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page)
    print(f"{out}: {len(page)} bytes")


main()
