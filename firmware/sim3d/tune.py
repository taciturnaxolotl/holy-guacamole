#!/usr/bin/env python3
"""Search the all-in-one driver's settings against one opponent at a time.

    cmake -B build-sim3d -S sim3d -DCMAKE_BUILD_TYPE=Release && cmake --build build-sim3d
    python3 sim3d/tune.py runs/tune --foe viper_bar,helix --cores 12

Run from firmware/. Luck decides many matches, so a good result in a few of them means
little. It starts with many random changes to the settings, plays a few matches with each,
keeps the better half, and plays more with those until a few are left. Then the best one
and the defaults play fresh matches, and only that comparison counts.

It uses the full time step. With the coarse one the trainer uses, guac wins more often and
the gain from top_rpm disappears.

Every batch is written to matches.csv as it ends. The same command carries on after a stop.
"""

import argparse
import csv
import math
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
FIGHTS = 5                      # in one run of fights3d
BEFORE = "top_rpm=0"            # the driver as it was without the spin limit
RANGES = {"swing": (0.0, 1.5), "swing_room": (0.8, 1.8), "top_rpm": (2300.0, 3200.0)}
FRESH = 5_000_000               # seeds from here up are only for the last comparison


def defaults():
    """{setting: value} from brain.c, so that this never has its own copy."""
    text = (HERE.parent / "brain" / "brain.c").read_text()
    body = re.search(r"brain_tuning_default = \{(.*?)\};", text, re.S)[1]
    return {k: float(v) for k, v in re.findall(r"\.(\w+) = (-?[\d.]+)f", body)}


def change(base, rng, spread):
    """Move about a third of the settings."""
    new = dict(base)
    for k, v in base.items():
        if k in RANGES:
            if rng.random() < 0.5:
                new[k] = round(rng.uniform(*RANGES[k]), 4)
        elif rng.random() < 0.35:
            x = v * math.exp(spread * rng.normal()) if v > 0 else v + spread * rng.normal()
            if k.endswith("_stick"):
                x = min(x, 1.0)
            new[k] = round(x, 4)
    # Above the spin limit it would never count as ready, and hang back all match. Against
    # a flat bar it is ready 400 rpm above bar_slow_rpm.
    new["ready_rpm"] = min(new["ready_rpm"], new["top_rpm"] - 100)
    new["slow_rpm"] = min(new["slow_rpm"], new["ready_rpm"])
    if new["bar_slow_rpm"] != base["bar_slow_rpm"]:
        new["bar_slow_rpm"] = min(new["bar_slow_rpm"], new["top_rpm"] - 500)
    return new


class Book:
    """Results so far, on disk, so that a restart repeats nothing."""

    def __init__(self, path):
        self.done = {}
        fresh = not path.exists()
        if not fresh:
            for r in csv.DictReader(open(path)):
                self.done[r["foe"], int(r["seed"]), r["settings"]] = int(r["won"])
        self.file = open(path, "a", buffering=1)
        if fresh:
            self.file.write("foe,seed,settings,won,fights\n")


def words(tune, base):
    return " ".join(f"{k}={v:g}" for k, v in tune.items() if v != base[k])


def batch(book, args, foe, seed, text):
    key = (foe, seed, text)
    if key not in book.done:
        cmd = [f"{args.build}/fights3d", "run", str(FIGHTS), f"opponent={foe}", f"seed={seed}", "camera=1",
               "spin=-1", "flat=4000", *text.split()]
        got = subprocess.run(cmd, capture_output=True, text=True)
        won = re.search(r"won\s+(\d+) of", got.stdout)
        if got.returncode or not won:
            raise RuntimeError(f"{' '.join(cmd)}\n{got.stdout}{got.stderr}")
        book.file.write(f"{foe},{seed},{text},{won[1]},{FIGHTS}\n")
        book.done[key] = int(won[1])
    return book.done[key]


def play(pool, book, args, foe, texts, first, fights):
    """Wins of each, all on the same seeds."""
    seeds = range(first, first + fights, FIGHTS)
    jobs = [[pool.submit(batch, book, args, foe, s, t) for s in seeds] for t in texts]
    return [sum(j.result() for j in row) for row in jobs]


def search(pool, book, args, foe, base):
    rng = np.random.default_rng([args.seed, *foe.encode()])
    tries = [change(base, rng, 0.4) for _ in range(args.tries)]
    first, fights, wins = 1, args.first, [0] * len(tries)
    played = 0
    while True:
        got = play(pool, book, args, foe, [words(t, base) for t in tries], first, fights)
        wins = [a + b for a, b in zip(wins, got)]
        first, played = first + fights, played + fights
        order = np.argsort(wins)[::-1]
        print(f"{foe}: {len(tries)} left, best {wins[order[0]]}/{played}", flush=True)
        if len(tries) <= 3:
            break
        keep = order[:max(3, len(tries) // 2)]
        tries, wins = [tries[i] for i in keep], [wins[i] for i in keep]
        fights = min(fights * 2, args.most)
    best = words(tries[order[0]], base)
    new, now, old = play(pool, book, args, foe, [best, "", BEFORE], FRESH, args.check)
    n = args.check
    a, b = new / n, now / n
    give = 1.96 * math.sqrt((a * (1 - a) + b * (1 - b)) / n)
    line = (f"{foe}: tuned {new}/{n}, default {now}/{n}, without the spin limit {old}/{n}; "
            f"tuned leads the default by {a - b:+.1%} give or take {give:.1%}: {best}")
    print(line, flush=True)
    return line


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("run")
    a.add_argument("--foe", default="viper_bar,helix,forked_vert,viper_drum,vertical")
    a.add_argument("--build", default="build-sim3d")
    a.add_argument("--cores", type=int, default=4)
    a.add_argument("--tries", type=int, default=36)
    a.add_argument("--first", type=int, default=20, help="matches each in the first round")
    a.add_argument("--most", type=int, default=120, help="most matches each in a round")
    a.add_argument("--check", type=int, default=400, help="fresh matches each at the end")
    a.add_argument("--seed", type=int, default=0)
    args = a.parse_args()
    if any(n < FIGHTS or n % FIGHTS for n in (args.first, args.most, args.check)):
        sys.exit(f"--first, --most and --check go in steps of {FIGHTS}")
    folder = Path(args.run)
    folder.mkdir(parents=True, exist_ok=True)
    book, base, lines = Book(folder / "matches.csv"), defaults(), []
    with ThreadPoolExecutor(args.cores) as pool:
        for foe in args.foe.split(","):
            lines.append(search(pool, book, args, foe, base))
            (folder / "result.txt").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
