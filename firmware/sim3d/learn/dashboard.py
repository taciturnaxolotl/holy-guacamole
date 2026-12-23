#!/usr/bin/env python3
"""Watch a training run: the newest network's matches, live, above its graphs.

    python3 sim3d/learn/dashboard.py runs/a      # then open http://localhost:8008

Run from firmware/, beside train.py or after it. It only reads the run's folder. It
plays its own matches, on two cores at low priority, and only while a page is watching.
"""

import argparse
import ctypes
import json
import multiprocessing as mp
import os
import pickle
import queue
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import train  # noqa: E402

FPS = 2000 / 33         # env.c keeps a frame every 33 firmware ticks
THREE = train.HERE.parents[2] / "cad/viewer/src/vendor/three.min.js"


def bodies(name):
    """The shapes the simulator collides, for the page to draw."""
    import mujoco
    m = mujoco.MjModel.from_xml_path(str(train.HERE.parent / "foes" / f"{name}.xml"))
    kinds = {int(getattr(mujoco.mjtGeom, f"mjGEOM_{k.upper()}")): k for k in ("sphere", "box", "cylinder", "capsule")}
    out = []
    for g in range(m.ngeom):
        label, kind = m.geom(g).name, kinds.get(int(m.geom_type[g]))
        body = m.body(m.geom_bodyid[g]).name
        if kind is None or not body or "sweep" in label or label == "world" or label.startswith(("foot", "wall")):
            continue
        out.append({"name": label, "body": int(m.geom_bodyid[g]), "of": body, "kind": kind,
                    "size": m.geom_size[g].tolist(), "pos": m.geom_pos[g].tolist(), "quat": m.geom_quat[g].tolist()})
    return {"bodies": int(m.nbody), "melty": int(m.body("melty").id), "foe": int(m.body("foe").id), "geoms": out}


def performer(build, actor, robot, want, stage):
    """Play the matches the page asks for."""
    os.nice(10)
    lib = train.library(build)
    lib.env_film.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int]
    foes, rng = train.opponents(lib), np.random.default_rng()
    most = int(130 * FPS)
    film = np.zeros(most * 100, np.float32)
    parent = os.getppid()
    act, stamp, moments = train.rules, None, None
    while os.getppid() == parent:
        try:
            name = want.get(timeout=1.0)
        except queue.Empty:
            continue
        if actor.exists() and actor.stat().st_mtime != stamp:
            stamp, act = actor.stat().st_mtime, train.best(pickle.loads(actor.read_bytes()))
            rows = train.numbers(actor.parent)["rows"]
            moments = rows[-1]["moments"] if rows and actor.name == "actor.pkl" else None
        info = {"ok": False}
        while not info["ok"]:
            lib.env_film(film.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), most)
            _, info = train.play(lib, act, foes[name], int(rng.integers(train.TEST_SEED, 2 * train.TEST_SEED)),
                                 robot=robot)
        n, row = lib.env_filmed(), lib.env_film_row()
        head = {"foe": name, "won": info["won"], "seconds": info["s"], "dealt": info["dealt"], "taken": info["taken"],
                "row": row, "fps": FPS, "moments": moments, "network": stamp is not None}
        stage.put((name, json.dumps(head).encode(), film[:n * row].tobytes()))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("run", help="the folder train.py is writing")
    a.add_argument("--build", default="build-sim3d")
    a.add_argument("--players", type=int, default=2, help="cores to play on")
    a.add_argument("--port", type=int, default=8008)
    a.add_argument("--rock", type=float, default=0.0, help="as given to train.py")
    a.add_argument("--flat", type=float, default=-1.0, help="as given to train.py")
    args = a.parse_args()
    folder = Path(args.run)
    names = list(train.opponents(train.library(args.build)))
    foes = json.dumps({n: bodies(n) for n in names})

    ctx = mp.get_context("spawn")
    want, stage = ctx.Queue(), ctx.Queue()
    for _ in range(args.players):
        ctx.Process(target=performer, daemon=True, args=(args.build, folder / "actor.pkl", (args.rock, args.flat),
                                                         want, stage)).start()
    ready, asked, lock = {}, set(), threading.Lock()

    def collect():
        while True:
            name, head, frames = stage.get()
            with lock:
                ready[name] = (head, frames)
                asked.discard(name)

    threading.Thread(target=collect, daemon=True).start()

    def take(name):
        """The match waiting for this opponent, if any. Asks for the next one."""
        with lock:
            got = ready.pop(name, None)
            if name not in asked:
                asked.add(name)
                want.put(name)
        return got

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def answer(self, body, kind, code=200, **headers):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            for k, v in headers.items():
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            path = self.path.split("?")[0]
            if path == "/":
                data = json.dumps(train.numbers(folder) | {"live": running(folder), "served": True})
                page = (train.HERE / "graphs.html").read_text().replace("/*DATA*/null", data)
                page = page.replace("<!--MATCHES-->", (train.HERE / "matches.html").read_text())
                self.answer(page.replace("/*FOES*/null", foes).encode(), "text/html; charset=utf-8")
            elif path == "/data.json":
                self.answer(json.dumps(train.numbers(folder) | {"live": running(folder)}).encode(), "application/json")
            elif path == "/three.js":
                self.answer(THREE.read_bytes(), "text/javascript")
            elif path.startswith("/match/") and path[7:] in names:
                got = take(path[7:])
                if got:
                    self.answer(got[1], "application/octet-stream", Match=got[0].decode())
                else:
                    self.answer(b"", "text/plain", 204)
            else:
                self.answer(b"not here", "text/plain", 404)

    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"watching {folder}: open http://localhost:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


def running(folder):
    log = folder / "log.csv"
    return log.exists() and time.time() - log.stat().st_mtime < 300


if __name__ == "__main__":
    main()
