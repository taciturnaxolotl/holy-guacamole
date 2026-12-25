#!/usr/bin/env python3
"""Play the paired matches an older run didn't write down, with the networks it saved.

    python3 sim3d/learn/backfill.py runs/a --flat 4000

Runs from before train.py wrote pairs.csv have a network for every 200,000 moments.
Each plays the matches train.py would have: against every opponent, with the rules on the
same seeds. They go in pairs-before.csv, which dashboard.py reads along with pairs.csv.
If the simulator or train.py has changed since the run, point --code and --build at the
copy that it ran from. Stopped early, it carries on where it was.
"""

import argparse
import csv
import inspect
import multiprocessing as mp
import os
import pickle
import sys
from collections import Counter
from pathlib import Path

import numpy as np


def setup(code):
    os.nice(15)
    sys.path.insert(0, code)


def pair(job):
    build, path, foe, robot, seed = job
    import train
    lib, rng = train.library(build), np.random.default_rng(seed)
    act = train.best(pickle.loads(Path(path).read_bytes()))
    while True:
        match, luck = int(rng.integers(1, train.TEST_SEED)), {"mu": rng.uniform(0.8, 1.2), "strength": rng.uniform(0.7, 1.4), "robot": robot}
        both = [train.play(lib, a, foe, match, **luck)[1] for a in (train.rules, act)]
        if all(i["ok"] for i in both):
            return [int(i["won"]) for i in both]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("run")
    a.add_argument("--each", type=int, default=2, help="matches for each network against each opponent")
    a.add_argument("--players", type=int, default=2, help="cores to play on")
    a.add_argument("--code", default=str(Path(__file__).resolve().parent), help="the folder train.py ran from")
    a.add_argument("--build", default="build-sim3d")
    a.add_argument("--rock", type=float, default=0.0, help="as given to train.py")
    a.add_argument("--flat", type=float, default=-1.0, help="as given to train.py")
    a.add_argument("--spin", type=float, help="as given to train.py, if it had it")
    args = a.parse_args()
    sys.path.insert(0, args.code)
    import train
    folder = Path(args.run)
    foes = train.opponents(train.library(args.build))
    table = lambda name: list(csv.DictReader(open(folder / name))) if (folder / name).exists() else []
    until = min((float(r["moments"]) for r in table("pairs.csv")), default=np.inf)
    nets = []
    for r in table("log.csv"):      # those runs wrote over each file until the next 200,000
        path = folder / f"actor-{int(float(r['moments'])) // 200_000 * 200}k.pkl"
        if float(r["moments"]) < until and path.exists():
            nets = [n for n in nets if n[1] != path] + [(int(float(r["moments"])), path)]
    rng = np.random.default_rng()
    # A round at a time, so that stopping early leaves every network and opponent even.
    jobs = [(at, foe, path) for _ in range(args.each) for foe in map(str, rng.permutation(list(foes))) for at, path in nets]
    done, left = Counter((int(r["moments"]), r["foe"]) for r in table("pairs-before.csv")), []
    for j in jobs:
        if done[j[:2]]:
            done[j[:2]] -= 1
        else:
            left.append(j)
    jobs = left
    print(f"{len(nets)} networks, {len(jobs)} pairs of matches to play", flush=True)
    book = open(folder / "pairs-before.csv", "a", buffering=1)
    if book.tell() == 0:
        book.write("moments,foe,rules,network\n")
    robot = (args.rock, args.flat) + inspect.signature(train.play).parameters["robot"].default[2:]       # older ones have no spin
    if args.spin:
        robot = robot[:2] + (args.spin,)
    with mp.get_context("spawn").Pool(args.players, setup, (args.code,)) as pool:
        work = [(args.build, str(p), foes[f], robot, int(rng.integers(2 ** 62))) for _, f, p in jobs]
        for k, ((at, foe, _), (rules, network)) in enumerate(zip(jobs, pool.imap(pair, work)), 1):
            book.write(f"{at},{foe},{rules},{network}\n")
            if k % 24 == 0:
                print(f"{k} of {len(jobs)}", flush=True)


if __name__ == "__main__":
    main()
