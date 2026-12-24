#!/usr/bin/env python3
"""Watch a training run: its graphs, and live matches with the newest network.

    python3 sim3d/learn/dashboard.py runs/a      # then open http://localhost:8008

Run from firmware/, beside train.py or after it. It plays its own matches at low
priority, on --players cores, for a page that has them on. If the run is too old to
write pairs.csv, one of those cores also plays with no page open, to fill the graphs by
opponent. What it learns goes in study.pkl and study.json, in the run's folder; it
changes nothing else there.
"""

import argparse
import ctypes
import gzip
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


class Study:
    """What the matches add up to: wins by opponent, where the damage is done, and
    what the network changes, by where it is around the opponent."""
    ARENA, AROUND, HALF, REACH = 10, 9, 1.22, 0.9     # cells across, metres each way
    RECENT = 40                                       # matches an opponent, for its latest wins
    KEEP = 0.997                                      # the maps forget older networks

    def __init__(self, folder, names):
        self.folder, self.names, self.saved = folder, names, time.time()
        self.wins = []                                # moments (-1 the rules), opponent, won
        self.maps = np.zeros((2, self.ARENA, self.ARENA))
        self.steer = np.zeros((5, self.AROUND, self.AROUND))
        if (folder / "study.pkl").exists():
            self.wins, self.maps, self.steer = pickle.loads((folder / "study.pkl").read_bytes())

    @classmethod
    def look(cls, obs, act, film, nbody, melty):
        """One match's share of the maps."""
        maps, steer = np.zeros((2, cls.ARENA, cls.ARENA)), np.zeros((5, cls.AROUND, cls.AROUND))
        at = ((film[:, 7 * melty:7 * melty + 2] / cls.HALF + 1) / 2 * cls.ARENA).astype(int).clip(0, cls.ARENA - 1)
        for k, wear in enumerate((film[:, -1], film[:, -2])):           # done, then taken
            np.add.at(maps[k], (at[1:, 1], at[1:, 0]), np.diff(wear).clip(0))
        o = obs[:-1]
        seen = np.hypot(o[:, 5], o[:, 6]) > 0.5                         # knows which way they face
        o, act = o[seen], act[seen]
        turn = np.pi / 2 - np.arctan2(o[:, 6], o[:, 5])                 # them in the middle, facing up
        ux, uy = np.cos(turn), np.sin(turn)
        cell = ((np.stack([o[:, 0] * uy, o[:, 0] * ux], 1) / cls.REACH + 1) / 2 * cls.AROUND)
        near = ((cell >= 0) & (cell < cls.AROUND)).all(1)
        # Towards them is -u, and to their left as we see it is u turned back a quarter.
        turned = lambda a, b: (-a * ux + b * uy, -a * uy - b * ux)
        rules, both = o[:, 17:19], o[:, 17:19] + train.SCALE * act[:, :2]
        both = both / np.maximum(1, np.hypot(*both.T))[:, None]
        for k, v in enumerate((np.ones(len(o)), *turned(*rules.T), *turned(*both.T))):
            np.add.at(steer[k], tuple(cell[near].astype(int).T), v[near])
        return maps, steer

    def add(self, moments, name, won, maps, steer):
        self.wins.append((-1 if moments is None else moments, self.names.index(name), won))
        if maps is not None:
            self.maps, self.steer = self.KEEP * self.maps + maps, self.KEEP * self.steer + steer
        if time.time() - self.saved > 30:
            self.save()

    def pairs(self):
        """Matches the network and the rules both played, which newer runs write down.
        Those that backfill.py played later come first."""
        got = []
        for name in ("pairs-before.csv", "pairs.csv"):
            if (self.folder / name).exists():
                for line in (self.folder / name).read_text().splitlines()[1:]:
                    r = line.split(",")
                    if len(r) == 4 and r[1] in self.names and r[3]:     # or it's still being written
                        got.append((float(r[0]), self.names.index(r[1]), int(r[2]), int(r[3])))
        return sorted(got, key=lambda p: p[0])

    def save(self, watching=True):
        self.saved = time.time()
        files = [("study.json", json.dumps(self.sum()).encode())]
        if watching:            # another dashboard may be adding to this one
            files.append(("study.pkl", pickle.dumps((self.wins, self.maps, self.steer))))
        for name, data in files:
            tmp = self.folder / (name + ".tmp")
            tmp.write_bytes(data)
            os.replace(tmp, self.folder / name)

    def sum(self):
        """Small enough for the page."""
        # Pairs are the fair comparison, so once a run writes them nothing else counts.
        pairs = self.pairs()
        wins = [w for t, foe, rules, network in pairs for w in ((-1, foe, rules), (t, foe, network))] or self.wins
        tally = lambda won: [len(won), int(sum(won))]
        of = lambda foe, ours: [w[2] for w in wins if w[1] == foe and (w[0] >= 0) == ours]
        foes = range(len(self.names))
        by = np.array([p[3] - p[2] for p in pairs])
        total = np.cumsum(by)
        some = np.unique(np.linspace(0, len(pairs) - 1, 200).astype(int)) if pairs else []
        last = by[-300:].tolist()

        def point(i):
            d = {"moments": pairs[i][0], "score": int(total[i])}
            w = by[max(0, i - 299):i + 1]       # log.csv has this too, but starts over when train.py does
            return d | ({"lead": w.mean(), "range": 1.96 * w.std() / len(w) ** 0.5} if len(w) >= 20 else {})
        n = np.maximum(self.steer[0], 1e-9)
        return {"foes": self.names, "rules": [tally(of(f, False)) for f in foes],
                "recent": [tally(of(f, True)[-self.RECENT:]) for f in foes],
                "score": [point(i) for i in some],
                "gained": last.count(1), "lost": last.count(-1), "pairs": len(last), "replayed": (self.folder / "pairs-before.csv").exists(),
                "done": self.maps[0].round(3).tolist(), "taken": self.maps[1].round(3).tolist(), "half": self.HALF,
                "reach": self.REACH, "steer": [self.steer[0].round(1).tolist()] + (self.steer[1:] / n).round(3).tolist()}


class Tuning:
    """What tune.py has written so far: wins for each opponent, and how far along it is.
    Only reads, since the search may still be running."""
    FRESH = 5_000_000       # as in tune.py: matches from this seed up are the final check
    BEFORE = "bar_slow_rpm=2400 top_rpm=0"
    EACH, CHECK = 4200, 1200    # matches an opponent at tune.py's own settings, and how many are the check

    def __init__(self, folder, foes):
        self.file, self.foes, self.pace = folder / "matches.csv", foes, []

    def sum(self):
        if not self.file.exists():
            return None
        got = {f: {"name": f, "played": 0, "old": [0, 0], "new": [0, 0], "tuned": [0, 0]} for f in self.foes}
        for line in self.file.read_text().splitlines()[1:]:
            r = line.split(",")
            if len(r) != 5 or r[0] not in got or not r[4]:      # or it's still being written
                continue
            foe, won, fights = got[r[0]], int(r[3]), int(r[4])
            foe["played"] += fights
            if int(r[1]) >= self.FRESH:
                side = foe[{"": "new", self.BEFORE: "old"}.get(r[2], "tuned")]
                side[0] += won
                side[1] += fights
        played, total = sum(f["played"] for f in got.values()), self.EACH * len(got)
        wrote, now = self.file.stat().st_mtime, time.time()
        if not self.pace or now - self.pace[-1][0] > 15:
            self.pace = [p for p in self.pace if now - p[0] < 1200] + [(now, played)]
        (t0, n0), (t1, n1) = self.pace[0], self.pace[-1]
        left = (total - played) * (t1 - t0) / (n1 - n0) / 60 if n1 > n0 and t1 - t0 > 120 else None
        return {"foes": list(got.values()), "played": played, "total": total, "each": self.EACH, "check": self.CHECK,
                "live": played < total and now - wrote < 300, "minutes": left}


def performer(build, actor, robot, want, stage, always):
    """Play the matches the page asks for and, if `always`, others for the graphs."""
    os.nice(15)
    lib = train.library(build)
    lib.env_film.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int]
    foes, rng = train.opponents(lib), np.random.default_rng()
    most = int(130 * FPS)
    film = np.zeros(most * 100, np.float32)
    parent = os.getppid()
    act, stamp, moments = train.rules, None, None
    turn = list(rng.permutation(list(foes)))
    while os.getppid() == parent:
        study = always and running(actor.parent) and not (actor.parent / "pairs.csv").exists()
        try:
            name = want.get(timeout=0.01 if study else 1.0)
            asked = True
        except queue.Empty:
            if not study:
                continue
            name, asked = str(turn[0]), False
            turn = turn[1:] + turn[:1]
        plain = not asked and rng.random() < 0.5       # the rules, to compare with
        if actor.exists() and actor.stat().st_mtime != stamp:
            stamp, act = actor.stat().st_mtime, train.best(pickle.loads(actor.read_bytes()))
            rows = train.numbers(actor.parent)["rows"]
            moments = rows[-1]["moments"] if rows and actor.name == "actor.pkl" else None
        info = {"ok": False}
        while not info["ok"]:
            lib.env_film(film.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), most)
            ep, info = train.play(lib, train.rules if plain else act, foes[name], int(rng.integers(train.TEST_SEED, 2 * train.TEST_SEED)),
                                 robot=robot)
        n, row = lib.env_filmed(), lib.env_film_row()
        head = {"foe": name, "won": info["won"], "seconds": info["s"], "dealt": info["dealt"], "taken": info["taken"],
                "row": row, "fps": FPS, "moments": moments, "network": stamp is not None}
        frames, seen = film[:n * row].reshape(n, row), (None, None)
        by_rules = plain or stamp is None
        if not by_rules:
            seen = Study.look(ep["o"], ep["a"], frames, (row - 7) // 7, 1)
        note = (None if by_rules else moments or 0, name, info["won"], *seen)
        stage.put((name, json.dumps(head).encode(), frames.tobytes(), note) if asked else (None, None, None, note))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("run", help="the folder train.py is writing")
    a.add_argument("--beside", metavar="RUN", nargs="+", default=[],
                   help="one or two older runs' folders, to draw on the same graphs")
    a.add_argument("--tune", metavar="RUN", help="a folder tune.py is writing, to show at the top")
    a.add_argument("--tune-foes", default="viper_bar,helix,forked_vert,viper_drum,vertical", help="as given to tune.py --foe")
    a.add_argument("--build", default="build-sim3d")
    a.add_argument("--players", type=int, default=1, help="cores to play on")
    a.add_argument("--port", type=int, default=8008)
    a.add_argument("--rock", type=float, default=0.0, help="as given to train.py")
    a.add_argument("--flat", type=float, default=-1.0, help="as given to train.py")
    a.add_argument("--spin", type=float, default=-1.0, help="as given to train.py")
    args = a.parse_args()
    folder = Path(args.run)
    names = list(train.opponents(train.library(args.build)))
    foes = json.dumps({n: bodies(n) for n in names})

    ctx = mp.get_context("spawn")
    want, stage = ctx.Queue(), ctx.Queue()
    for k in range(args.players):
        ctx.Process(target=performer, daemon=True, args=(args.build, folder / "actor.pkl", (args.rock, args.flat, args.spin),
                                                         want, stage, k == 0)).start()
    ready, asked, lock, study = {}, set(), threading.Lock(), Study(folder, names)
    tuning = args.tune and Tuning(Path(args.tune), args.tune_foes.split(","))
    beside = [Study(Path(b), names) for b in args.beside]

    def run(at):
        """Its graphs, and the result of `train.py test --final` once there is one."""
        final = at / "final.json"
        return train.numbers(at) | {"name": at.name, "final": json.loads(final.read_text()) if final.exists() else None}

    def data():
        others = [run(b.folder) for b in beside]
        page = max((train.HERE / n).stat().st_mtime for n in ("graphs.html", "matches.html"))
        return run(folder) | {"live": running(folder), "others": others, "page": page,
                                       "tune": tuning.sum() if tuning else None}

    def keep_up():
        while True:             # train.py adds to pairs.csv all the time
            for s in (study, *beside):
                if s.folder.exists():
                    with lock:
                        s.save(watching=s is study)
            time.sleep(20)

    def collect():
        while True:
            name, head, frames, note = stage.get()
            with lock:
                study.add(*note)
            if name is None:
                continue
            with lock:
                ready[name] = (head, frames)
                asked.discard(name)

    threading.Thread(target=collect, daemon=True).start()
    threading.Thread(target=keep_up, daemon=True).start()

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
            if len(body) > 2000 and "gzip" in self.headers.get("Accept-Encoding", ""):       # for a phone
                body = gzip.compress(body, 4)
                self.send_header("Content-Encoding", "gzip")
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            for k, v in ({"Cache-Control": "no-store"} | headers).items():
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            path = self.path.split("?")[0]
            if path == "/":
                first = json.dumps(data() | {"served": True})
                page = (train.HERE / "graphs.html").read_text().replace("/*DATA*/null", first)
                page = page.replace("<!--MATCHES-->", (train.HERE / "matches.html").read_text())
                self.answer(page.replace("/*FOES*/null", foes).encode(), "text/html; charset=utf-8")
            elif path == "/data.json":
                self.answer(json.dumps(data()).encode(), "application/json")
            elif path == "/three.js":
                self.answer(THREE.read_bytes(), "text/javascript", **{"Cache-Control": "max-age=86400"})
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
