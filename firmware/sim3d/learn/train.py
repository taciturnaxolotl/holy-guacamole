#!/usr/bin/env python3
"""Teach a small network to correct the all-in-one driver, in the 3D simulator.

    pip install mujoco "jax[cpu]" optax numpy
    cmake -B build-sim3d -S sim3d -DCMAKE_BUILD_TYPE=Release && cmake --build build-sim3d
    python3 sim3d/learn/train.py speed                      # how fast is this computer?
    python3 sim3d/learn/train.py train runs/a --hours 8     # stop and start as you like
    open runs/a/graphs.html                                 # updates as it trains
    python3 sim3d/learn/train.py test runs/a --fights 40    # against each opponent

Run from firmware/. Soft actor-critic, off policy, because a core only plays about
ten seconds of match per second: every moment has to be learned from many times.
The network adds to the rule-based driver's stick and starts by adding nothing, so
it starts as good as the rules. The critics, used only in training, also see what
only the simulator knows. Each core plays whole matches; one process learns.
"""

import argparse
import csv
import ctypes
import json
import multiprocessing as mp
import os
import pickle
import queue
import re
import signal
import sys
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ACTIONS = 3
LOOKS = 10              # hundredths of a second between decisions
SCALE = 1.5             # most it can add to the stick: enough to turn the rules right round
PAIRS = 0.1             # of the time, check the network against the rules on one match
FLIP = [2, 4, 6, 18, 28, 30, 36]        # what env.c's look() gives as sideways or an angle
LEFT_RIGHT = [13, 14]                   # and the walls to each side
TEST_SEED = 1_000_000   # training never uses seeds from here up
LEARNERS = ("jax", "mlx", "mlx-cpu")


# ---- the simulator ----

def library(build):
    for name in ("libguac_env.so", "libguac_env.dylib"):
        if (Path(build) / name).exists():
            lib = ctypes.CDLL(str(Path(build).resolve() / name))
            break
    else:
        sys.exit(f"no guac_env library in {build}: build sim3d first")
    lib.env_foe.restype = ctypes.c_char_p
    for f in ("env_time", "env_dealt", "env_taken"):
        getattr(lib, f).restype = ctypes.c_double
    lib.env_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_uint, ctypes.c_int, ctypes.c_int,
                             *[ctypes.c_float] * 6] + [
                                 np.ctypeslib.ndpointer(np.float32)] * 2
    lib.env_step.argtypes = [np.ctypeslib.ndpointer(np.float32), ctypes.c_int, ctypes.c_float,
                             np.ctypeslib.ndpointer(np.float32), np.ctypeslib.ndpointer(np.float32),
                             ctypes.POINTER(ctypes.c_float)]
    return lib


def opponents(lib):
    """{name: number} of every opponent with a body."""
    out, k = {}, 0
    while True:
        name = lib.env_foe(k)
        if name == b"":
            return out
        if name:
            out[name.decode()] = k
        k += 1


def play(lib, act, foe, seed, quick=1, camera=1, mu=1.0, strength=1.0, robot=(0.0, -1.0, -1.0), ease=1.0):
    """One match. act(obs) gives an action. Returns arrays and a summary."""
    obs, priv = np.zeros(lib.env_obs(), np.float32), np.zeros(lib.env_priv(), np.float32)
    if not lib.env_open(str(HERE.parent / "foes").encode(), foe, seed, quick, camera, mu, strength, *robot, ease,
                        obs, priv):
        raise RuntimeError("the simulator did not start")
    O, P, A, R, end = [obs.copy()], [priv.copy()], [], [], 0
    reward = ctypes.c_float()
    while not end:
        a = np.asarray(act(obs), np.float32)
        end = lib.env_step(a, LOOKS, SCALE, obs, priv, ctypes.byref(reward))
        O.append(obs.copy()); P.append(priv.copy()); A.append(a); R.append(reward.value)
    ep = {"o": np.array(O), "p": np.array(P), "a": np.array(A), "r": np.array(R, np.float32)}
    ok = end != 3 and all(np.isfinite(x).all() for x in ep.values())
    return ep, {"foe": foe, "won": end == 1, "ok": ok, "s": lib.env_time(),
                "dealt": lib.env_dealt(), "taken": lib.env_taken()}


# ---- the network, in numpy for the players ----

def np_actor(w, o):
    """Mean and log standard deviation before the tanh."""
    x = np.clip((o - w["mean"]) / w["std"], -8, 8)
    for W, b, g, c in w["layers"]:
        x = x @ W + b
        x = (x - x.mean(-1, keepdims=True)) / np.sqrt(x.var(-1, keepdims=True) + 1e-6) * g + c
        x = np.maximum(x, 0)
    y = x @ w["out"][0] + w["out"][1]
    return y[..., :ACTIONS], np.clip(y[..., ACTIONS:], -5, 1)


def rules(_):
    return np.zeros(ACTIONS, np.float32)


def best(w):
    return lambda o: np.tanh(np_actor(w, o)[0])


def mirrored(act):
    """Drive a robot that spins the other way from the one `act` learned on, by swapping
    left and right in what it sees and does."""
    def flipped(o):
        o = o.copy()
        o[FLIP] *= -1
        o[LEFT_RIGHT] = o[LEFT_RIGHT[::-1]]
        return act(o) * (1, -1, 1)
    return flipped


def player(k, build, foes, robot, focus, ease, weights, out, stop):
    """Play matches for ever. Early ones are the rules, plain or with slow noise.
    With `ease`, an opponent that keeps beating it gets weaker until that stops."""
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    lib, rng = library(build), np.random.default_rng([k, time.time_ns()])
    w, lost = None, np.full(len(foes), 0.5)         # how often each has beaten us lately
    level = np.ones(len(foes))
    while not stop.is_set():
        while True:
            try:
                w = weights.get_nowait()
            except queue.Empty:
                break
        foe, seed = int(rng.choice(foes)), int(rng.integers(1, TEST_SEED))
        luck = {"mu": rng.uniform(0.8, 1.2), "strength": rng.uniform(0.7, 1.4), "robot": robot}
        if w is not None and rng.random() < PAIRS:
            pair = [play(lib, act, foe, seed, **luck) for act in (rules, best(w))]
            if all(i["ok"] for _, i in pair):
                for (ep, info), who in zip(pair, ("rules", "network")):
                    out.put((ep, info | {"who": who, "lead": pair[1][1]["won"] - pair[0][1]["won"]}))
            continue
        # Practise more on the close ones, where it matters what it does. The pairs above
        # stay even and at full strength, to judge by.
        close = 4 * lost * (1 - lost)
        if ease:
            close[(lost > 0.7) & (level > 0.3)] = 1       # soon close, once it's weaker
        odds = 1 - focus + focus * (0.1 + close)
        which = int(rng.choice(len(foes), p=odds / odds.sum()))
        foe = int(foes[which])
        drift = np.zeros(ACTIONS)
        amount = rng.choice([0.0, 0.3, 0.7])

        def act(o):
            if w is None:
                drift[:] = 0.8 * drift + 0.6 * rng.normal(size=ACTIONS)
                return np.clip(amount * drift, -1, 1)
            # Noise that lasts about half a second, or it averages out before guac has moved.
            drift[:] = 0.7 * drift + 0.714 * rng.normal(size=ACTIONS)
            mean, log_std = np_actor(w, o)
            return np.tanh(mean + np.exp(log_std) * drift)

        # Before there is a network, any level, so the critics' input is scaled for all of them.
        now = level[which] if w is not None or not ease else rng.uniform(0.3, 1.0)
        ep, info = play(lib, act, foe, seed, **luck, ease=now)
        info["who"] = "warm" if w is None else "practice"
        if info["ok"]:
            if w is not None:
                lost[which] += 0.1 * (1 - info["won"] - lost[which])
                if ease:        # at full strength it stays, unless guac loses about two in three
                    level[which] = np.clip(level[which] + 0.02 * (float(lost[which] < 0.55) - float(lost[which] > 0.7)), 0.3, 1.0)
            out.put((ep, info))


# ---- learning ----

def learner(n_obs, n_priv, width, lr, stay, judge="mean"):
    import jax
    import jax.numpy as jnp
    import optax

    def dense(key, a, b, scale=1.0):
        return [scale * jax.nn.initializers.orthogonal(np.sqrt(2))(key, (a, b)), jnp.zeros(b)]

    def mlp(key, n, out, scale):
        ks = jax.random.split(key, 3)
        return {"layers": [dense(ks[0], n, width) + [jnp.ones(width), jnp.zeros(width)],
                           dense(ks[1], width, width) + [jnp.ones(width), jnp.zeros(width)]],
                "out": dense(ks[2], width, out, scale)}

    def run(p, x):
        for W, b, g, c in p["layers"]:
            x = x @ W + b
            x = (x - x.mean(-1, keepdims=True)) / jnp.sqrt(x.var(-1, keepdims=True) + 1e-6) * g + c
            x = jax.nn.relu(x)
        return x @ p["out"][0] + p["out"][1]

    def init(key):
        a, c1, c2 = jax.random.split(key, 3)
        actor = mlp(a, n_obs, 2 * ACTIONS, 0.01)
        actor["out"][1] = actor["out"][1].at[ACTIONS:].set(-1.9)
        n = n_obs + n_priv + ACTIONS
        critic = jax.vmap(lambda k: mlp(k, n, 1, 1.0))(jnp.stack([c1, c2]))
        s = {"actor": actor, "critic": critic, "target": critic, "log_alpha": jnp.log(0.02)}
        s["opt"] = (opt.init(actor), opt.init(critic), opt.init(s["log_alpha"]))
        return s

    opt = optax.chain(optax.clip_by_global_norm(10.0), optax.adam(lr))
    qs = jax.vmap(run, (0, None))
    both = jnp.mean if judge == "mean" else jnp.min       # how two critics make one

    def sample(p, o, key):
        y = run(p, o)
        mean, log_std = y[..., :ACTIONS], jnp.clip(y[..., ACTIONS:], -5, 1)
        eps = jax.random.normal(key, mean.shape)
        u = mean + jnp.exp(log_std) * eps
        logp = (-0.5 * eps ** 2 - log_std - 0.919 - 2 * (0.6931 - u - jax.nn.softplus(-2 * u))).sum(-1)
        return jnp.tanh(u), logp

    def update(s, batch, key, learn_actor):
        k1, k2 = jax.random.split(key)
        alpha = jnp.exp(s["log_alpha"])
        full = jnp.concatenate([batch["o"], batch["p"]], -1)
        full2 = jnp.concatenate([batch["o2"], batch["p2"]], -1)
        a2, logp2 = sample(s["actor"], batch["o2"], k1)
        q2 = both(qs(s["target"], jnp.concatenate([full2, a2], -1))[..., 0], 0) - alpha * logp2
        goal = batch["r"] + batch["left"] * q2

        def critic_loss(c):
            q = qs(c, jnp.concatenate([full, batch["a"]], -1))[..., 0]
            return ((q - goal) ** 2).mean(-1).sum(), q.mean()

        def actor_loss(p):
            a, logp = sample(p, batch["o"], k2)
            q = both(qs(s["critic"], jnp.concatenate([full, a], -1))[..., 0], 0)
            away = (a ** 2).sum(-1)       # leaving the rules has to pay
            return (alpha * logp + stay * away - q).mean(), (logp.mean(), jnp.abs(a).mean())

        (lc, q), g = jax.value_and_grad(critic_loss, has_aux=True)(s["critic"])
        d, oc = opt.update(g, s["opt"][1])
        critic = optax.apply_updates(s["critic"], d)
        (_, (logp, size)), g = jax.value_and_grad(actor_loss, has_aux=True)(s["actor"])
        d, oa = opt.update(g, s["opt"][0])
        d = jax.tree.map(lambda x: x * learn_actor, d)
        actor = optax.apply_updates(s["actor"], d)
        # Aim for noise of about 0.15 on each stick.
        d, ol = opt.update(-(logp - 0.5 * ACTIONS) * learn_actor, s["opt"][2])
        d = d * learn_actor
        new = {"actor": actor, "critic": critic, "log_alpha": optax.apply_updates(s["log_alpha"], d),
               "target": jax.tree.map(lambda t, c: t + 0.005 * (c - t), s["target"], critic),
               "opt": (oa, oc, ol)}
        return new, {"critic": lc, "q": q, "size": size, "alpha": alpha, "logp": logp}

    @jax.jit
    def many(s, batches, key, learn_actor):
        def one(s, x):
            return update(s, x[0], x[1], learn_actor)
        n = batches["r"].shape[0]
        s, log = jax.lax.scan(one, s, (batches, jax.random.split(key, n)))
        return s, jax.tree.map(lambda x: x.mean(), log)

    return init, many


def mlx_learner(kind, n_obs, n_priv, args):
    """The same learner on a Mac's GPU, or on its CPU with Apple's own matrix code. None for JAX."""
    if kind == "jax":
        return None
    try:
        import mlx_learner as m
    except ImportError as e:
        sys.exit(f"--learner {kind} needs MLX: pip install mlx ({e})")
    return m.Learner(n_obs, n_priv, args.lr, args.stay, args.judge, "cpu" if kind == "mlx-cpu" else "gpu")


class Memory:
    def __init__(self, size, n_obs, n_priv, gamma, ahead, fast=None):
        self.size, self.n, self.i, self.gamma, self.ahead = size, 0, 0, gamma, ahead
        shapes = {"o": n_obs, "p": n_priv, "a": ACTIONS, "r": 0, "left": 0, "o2": n_obs, "p2": n_priv}
        shapes = {k: (size, v) if v else (size,) for k, v in shapes.items()}
        self.fast = fast is not None        # then batches are picked and scaled over there
        self.d = {k: fast.zeros(k, v) if self.fast else np.zeros(v, np.float32) for k, v in shapes.items()}

    def add(self, ep):
        T = len(ep["r"])
        j = np.minimum(np.arange(T) + self.ahead, T)
        r = np.zeros(T, np.float32)
        for k in range(self.ahead):
            r[:T - k] += self.gamma ** k * ep["r"][k:]
        row = {"o": ep["o"][:T], "p": ep["p"][:T], "a": ep["a"], "r": r, "o2": ep["o"][j], "p2": ep["p"][j],
               "left": np.where(np.arange(T) + self.ahead >= T, 0.0, self.gamma ** self.ahead)}
        at = (self.i + np.arange(T)) % self.size
        for k, v in row.items():
            self.d[k][at] = v
        self.i, self.n = (self.i + T) % self.size, min(self.size, self.n + T)

    def draw(self, rng, count, batch, mean, std):
        at = rng.integers(self.n, size=(count, batch))
        if self.fast:
            return {"at": at.astype(np.int32), "mean": mean, "std": std}
        b = {k: v[at] for k, v in self.d.items()}
        no = len(mean) - self.d["p"].shape[1]
        for k, m, s in (("o", mean[:no], std[:no]), ("p", mean[no:], std[no:])):
            for x in (k, k + "2"):
                b[x] = np.clip((b[x] - m) / s, -8, 8)
        return b


def to_numpy(actor, mean, std, n_obs):
    return {"layers": [[np.asarray(x) for x in l] for l in actor["layers"]],
            "out": [np.asarray(x) for x in actor["out"]], "mean": mean[:n_obs], "std": std[:n_obs]}


def train(args):
    lib = library(args.build)
    names = {k: n for n, k in opponents(lib).items()}
    foes, n_obs, n_priv = list(names), lib.env_obs(), lib.env_priv()
    ctx = mp.get_context("spawn")
    out, stop = ctx.Queue(maxsize=200), ctx.Event()
    inbox = [ctx.Queue() for _ in range(args.players)]
    crew = [ctx.Process(target=player, args=(k, args.build, foes, (args.rock, args.flat, args.spin), args.focus, not args.no_ease, inbox[k], out, stop), daemon=True)
            for k in range(args.players)]
    for c in crew:
        c.start()

    import jax
    init, many = learner(n_obs, n_priv, args.width, args.lr, args.stay, args.judge)
    fast = mlx_learner(args.learner, n_obs, n_priv, args)
    plain = fast.save if fast else lambda s: s       # the state as JAX has it, and as it is saved
    rng, key = np.random.default_rng(args.seed), jax.random.key(args.seed)
    memory = Memory(args.memory, n_obs, n_priv, args.gamma, args.ahead, fast)
    folder = Path(args.run)
    folder.mkdir(parents=True, exist_ok=True)
    state, mean, std, updates, seen, before = init(key), None, None, 0, 0, 0.0
    save = folder / "state.pkl"
    if save.exists():
        state, mean, std, updates, seen, before = pickle.loads(save.read_bytes())
        for q in inbox:
            q.put(to_numpy(state["actor"], mean, std, n_obs))
        print(f"carrying on from {seen:,} moments, {before:.1f} h")
    if fast:
        state, many = fast.load(state), fast.many
    start = told = time.time()
    recent, pairs, log = [], [], open(folder / "log.csv", "a")
    if log.tell() == 0:
        log.write("hours,moments,updates,won,dealt,taken,critic,q,size,alpha,won_range,lead,range\n")
    book = open(folder / "pairs.csv", "a", buffering=1)
    if book.tell() == 0:
        book.write("moments,foe,rules,network\n")
    began, failed = None, False
    try:
        while time.time() - start < args.hours * 3600:
            if not all(c.is_alive() for c in crew):
                failed = True
                break
            fresh = 0
            while True:
                try:
                    ep, info = out.get(timeout=1.0 if memory.n < args.warm else 0.001)
                except queue.Empty:
                    break
                memory.add(ep)
                if info["who"] == "network":
                    book.write(f'{seen + fresh},{names[info["foe"]]},{info["won"] - info["lead"]:d},{info["won"]:d}\n')
                    pairs = (pairs + [info["lead"]])[-300:]
                elif info["who"] != "rules":
                    recent = (recent + [info])[-300:]
                fresh += len(ep["r"])
                if fresh > 5000:
                    break
            seen += fresh
            if memory.n < args.warm:
                continue
            if mean is None:
                x = np.concatenate([memory.d["o"][:memory.n], memory.d["p"][:memory.n]], 1)
                mean, std = x.mean(0), x.std(0) + 1e-2
                print(f"{memory.n:,} moments of the rules to start from, {(time.time() - start) / 60:.0f} min",
                      flush=True)
            # The critics learn what the rules are worth before the actor may move.
            settle = updates < args.settle
            if began is None and not settle:
                began = seen - (updates - args.settle) / args.reuse
            if not settle and updates - args.settle > (seen - began) * args.reuse:
                time.sleep(0.2)
                continue
            key, k = jax.random.split(key)
            state, info = many(state, memory.draw(rng, 50, args.batch, mean, std), k, 0.0 if settle else 1.0)
            updates += 50
            if updates >= args.settle and updates % 1000 == 0:
                w = to_numpy(plain(state)["actor"], mean, std, n_obs)
                for q in inbox:
                    q.put(w)
            if time.time() - told > args.every:
                told = time.time()
                mine = [i for i in recent if i["who"] != "warm"] or recent
                row = [np.mean([i[k] for i in mine]) for k in ("won", "dealt", "taken")]
                nums = [float(info[k]) for k in ("critic", "q", "size", "alpha")]
                nums += [1.96 * np.sqrt(row[0] * (1 - row[0]) / len(mine))]
                nums += [np.mean(pairs), 1.96 * np.std(pairs) / np.sqrt(len(pairs))] if len(pairs) >= 20 else [np.nan] * 2
                hours = before + (told - start) / 3600
                log.write(",".join(f"{x:.5g}" for x in [hours, seen, updates] + row + nums) + "\n")
                log.flush()
                print(f"{hours:5.2f} h  {seen:9,} moments  {updates:8,} updates  won {row[0]:.0%} of last "
                      f"{len(mine)}  dealt {row[1]:.0f} J took {row[2]:.0f} J  corrections {nums[2]:.2f}"
                      + (f"  ahead of the rules {nums[5]:+.0%} ± {nums[6]:.0%}" if len(pairs) >= 20 else ""), flush=True)
                graphs(folder, live=True)
                keep(folder, save, plain(state), mean, std, updates, seen, hours, n_obs)
    except KeyboardInterrupt:
        print("stopping")
    stop.set()
    graphs(folder)
    if mean is not None:
        keep(folder, save, plain(state), mean, std, updates, seen, before + (time.time() - start) / 3600, n_obs)
    for c in crew:
        c.terminate()
    for q in inbox:              # nobody is left to read these
        q.cancel_join_thread()
    if failed:
        sys.exit("a player died, see above. Everything up to then is saved.")


def numbers(folder):
    """What log.csv and tests.csv hold, for graphs.html."""
    def table(name):
        if not (folder / name).exists():
            return []
        rows = [{k: float(v) for k, v in r.items() if v and v != "nan"} for r in csv.DictReader(open(folder / name))]
        return sorted(rows, key=lambda r: r["moments"])
    study = folder / "study.json"           # from dashboard.py
    return {"rows": table("log.csv"), "tests": table("tests.csv"),
            "study": json.loads(study.read_text()) if study.exists() else None}


def graphs(folder, live=False):
    """Draw log.csv and tests.csv as a page that needs nothing else."""
    data = json.dumps(numbers(folder) | {"live": live})
    page = (HERE / "graphs.html").read_text().replace("/*DATA*/null", data)
    tmp = folder / "graphs.tmp"
    tmp.write_text(page)
    os.replace(tmp, folder / "graphs.html")


def keep(folder, save, state, mean, std, updates, seen, hours, n_obs):
    import jax
    tmp = save.with_suffix(".tmp")
    tmp.write_bytes(pickle.dumps((jax.device_get(state), mean, std, updates, seen, hours)))
    os.replace(tmp, save)
    w = pickle.dumps(to_numpy(state["actor"], mean, std, n_obs))
    (folder / "actor.pkl").write_bytes(w)
    step = folder / f"actor-{seen // 200_000 * 200}k.pkl"
    if not step.exists():           # the first after each 200,000 moments, as its name says
        step.write_bytes(w)


# ---- testing ----

def _one(job):
    build, path, foe, seed, exact, mu, strength, robot, mirror = job
    lib = library(build)
    if path is None:
        act = rules
    else:
        act = best(pickle.loads(Path(path).read_bytes()))
        act = mirrored(act) if mirror else act
    _, info = play(lib, act, foe, seed, quick=not exact, mu=mu, strength=strength, robot=robot)
    return info


def test(args):
    """The same matches with and without the network."""
    names = opponents(library(args.build))
    foes = {n: k for n, k in names.items() if not args.foe or n in args.foe.split(",")}
    path = args.run if args.run.endswith(".pkl") else str(Path(args.run) / "actor.pkl")
    if not Path(path).exists():
        sys.exit(f"no {path}")
    seeds = [TEST_SEED + args.first + i for i in range(args.fights)]

    def grip_and_strength(foe, seed):
        """The same for the rules and the network in the same match."""
        if not args.vary:
            return args.mu, args.strength
        rng = np.random.default_rng([seed, foe])
        return float(rng.uniform(0.8, 1.2)), float(rng.uniform(0.7, 1.4))

    jobs = [(args.build, p, k, s, args.exact, *grip_and_strength(k, s), (args.rock, args.flat, args.spin), args.mirror)
            for s in seeds for k in foes.values() for p in (None, path)]
    with mp.get_context("spawn").Pool(args.players) as pool:
        got = pool.map(_one, jobs, chunksize=1)
    r, n = got[0::2], got[1::2]
    good = [i for i in range(len(r)) if r[i]["ok"] and n[i]["ok"]]
    print(f"{'opponent':12s} {'rules':>9s} {'network':>9s}   dealt less taken, J")
    for name, k in list(foes.items()) + [("all", None)]:
        at = [i for i in good if k is None or r[i]["foe"] == k]
        won = [sum(x[i]["won"] for i in at) for x in (r, n)]
        net = [np.mean([x[i]["dealt"] - x[i]["taken"] for i in at]) for x in (r, n)]
        print(f"{name:12s} {won[0]:4d}/{len(at):<4d} {won[1]:4d}/{len(at):<4d}   {net[0]:5.0f} -> {net[1]:5.0f}")
    up = sum(n[i]["won"] and not r[i]["won"] for i in good)
    down = sum(r[i]["won"] and not n[i]["won"] for i in good)
    se = np.sqrt(up + down) / len(good)
    print(f"won {up} the rules lost, lost {down} the rules won: "
          f"{(up - down) / len(good):+.1%}, give or take {1.96 * se:.1%} (95%)")
    if args.final:
        how = [args.exact and "exact physics" or "fast physics (which may flatter networks)", args.vary and "varied grip and strength", args.mirror and "mirrored"]
        (Path(path).parent / "final.json").write_text(json.dumps(
            {"pairs": len(good), "gained": int(up), "lost": int(down), "how": ", ".join(h for h in how if h)}))
    usual = not (args.foe or args.exact or args.mirror or args.vary) and args.mu == args.strength == 1.0
    if usual and (name := re.fullmatch(r"actor-(\d+)k.pkl", Path(path).name)):
        book = Path(path).parent / "tests.csv"
        new = not book.exists()
        with open(book, "a") as f:
            f.write("moments,fights,rules,network,lead,range\n" * new)
            f.write(f"{name[1]}000,{len(good)},{won[0]},{won[1]},{(up - down) / len(good):.5g},{1.96 * se:.5g}\n")
        graphs(book.parent)


def _speed(job):
    build, seconds, seed = job
    lib, t0, t = library(build), time.time(), 0.0
    foes = list(opponents(lib).values())
    while time.time() - t0 < seconds:
        t += play(lib, rules, foes[seed % len(foes)], TEST_SEED - 1 - seed)[1]["s"]
        seed += 7
    return t / (time.time() - t0)


def speed(args):
    print(f"{os.cpu_count()} cores")
    for n in sorted({1, args.players, os.cpu_count()}):
        with mp.get_context("spawn").Pool(n) as pool:
            x = sum(pool.map(_speed, [(args.build, 20, i) for i in range(n)], chunksize=1))
        print(f"{n:3d} players: {x:6.1f} s of match a second, {x * 3600 * 100 / LOOKS / 1e6:.2f} million moments an hour",
              flush=True)


def learning(args):
    """How fast the network learns, with nothing else running, picking batches included."""
    import jax
    lib = library(args.build)
    n_obs, n_priv, rng = lib.env_obs(), lib.env_priv(), np.random.default_rng(0)
    fast = mlx_learner(args.learner, n_obs, n_priv, args)
    memory = Memory(args.memory, n_obs, n_priv, 0.99, 3, fast)
    x = lambda *s: rng.normal(size=s).astype(np.float32)
    ep = {"o": x(20_001, n_obs), "p": x(20_001, n_priv), "a": np.tanh(x(20_000, ACTIONS)), "r": x(20_000)}
    for _ in range(-(-args.memory // 20_000)):
        memory.add(ep)
    zero, one = np.zeros(n_obs + n_priv, np.float32), np.ones(n_obs + n_priv, np.float32)
    whole = lambda text: [int(v) for v in text.split(",")]
    for width in whole(args.widths):
        for batch in whole(args.batches):
            init, many = learner(n_obs, n_priv, width, args.lr, args.stay, args.judge)
            state, n = init(jax.random.key(0)), 0
            if fast:
                state, many = fast.load(state), fast.many
            for k in range(100_000):
                if k == 1:
                    t0 = time.time()
                elif k > 1 and time.time() - t0 > args.seconds:
                    break
                state, info = many(state, memory.draw(rng, 50, batch, zero, one), jax.random.key(k), 1.0)
                float(info["q"])
                n += 50 * (k > 0)
            rate = n / (time.time() - t0)
            print(f"{args.learner}, width {width}, batch {batch:4d}: {rate:5.0f} updates a second, "
                  f"{rate * batch / 1e3:5.0f}k moments", flush=True)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--build", default="build-sim3d")
    a.add_argument("--rock", type=float, default=0.0, help="rock_damp: use the same to train and test")
    a.add_argument("--flat", type=float, default=-1.0, help="steer_flat_rpm: the same")
    a.add_argument("--spin", type=float, choices=(-1.0, 1.0), default=-1.0,
                   help="-1 clockwise from above, like the real guac, or 1")
    sub = a.add_subparsers(dest="do", required=True)
    n = max(1, (os.cpu_count() or 2) - 2)
    t = sub.add_parser("train")
    t.add_argument("run")
    t.add_argument("--hours", type=float, default=8)
    t.add_argument("--players", type=int, default=n)
    t.add_argument("--reuse", type=float, default=1.0, help="updates per moment played")
    t.add_argument("--batch", type=int, default=256)
    t.add_argument("--width", type=int, default=256)
    t.add_argument("--lr", type=float, default=3e-4)
    t.add_argument("--stay", type=float, default=0.001, help="cost of correcting the rules")
    t.add_argument("--focus", type=float, default=0.0,
                   help="1: practise mostly against opponents it is close to. 0: all alike")
    t.add_argument("--no-ease", action="store_true", help="never weaken an opponent it can't beat")
    t.add_argument("--gamma", type=float, default=0.995, help="0.995 looks about 20 s ahead")
    t.add_argument("--ahead", type=int, default=3, help="steps of real reward in each target")
    t.add_argument("--judge", choices=("mean", "min"), default="mean",
                   help="of the two critics, trust the average or the lower one")
    t.add_argument("--memory", type=int, default=3_000_000)
    t.add_argument("--warm", type=int, default=60_000, help="moments of the rules first")
    t.add_argument("--settle", type=int, default=10_000, help="updates before the actor may move")
    t.add_argument("--every", type=float, default=60)
    t.add_argument("--learner", choices=LEARNERS, default="jax", help="mlx uses a Mac's GPU")
    t.add_argument("--seed", type=int, default=0)
    t = sub.add_parser("test")
    t.add_argument("run", help="a run's folder, or one actor .pkl")
    t.add_argument("--fights", type=int, default=20, help="against each opponent")
    t.add_argument("--first", type=int, default=0)
    t.add_argument("--foe", help="only these, with commas between")
    t.add_argument("--exact", action="store_true", help="the slow physics results are quoted from")
    t.add_argument("--final", action="store_true", help="put this result on the run's card in dashboard.py")
    t.add_argument("--vary", action="store_true", help="grip 0.8 to 1.2 and part strength 0.7 to 1.4, as in training")
    t.add_argument("--mirror", action="store_true", help="for a network that learned with the other --spin")
    t.add_argument("--mu", type=float, default=1.0)
    t.add_argument("--strength", type=float, default=1.0)
    t.add_argument("--players", type=int, default=os.cpu_count())
    t = sub.add_parser("graphs")
    t.add_argument("run")
    t = sub.add_parser("learning")
    t.add_argument("--learner", choices=LEARNERS, default="jax")
    t.add_argument("--widths", default="128,256")
    t.add_argument("--batches", default="256,512,1024,2048")
    t.add_argument("--seconds", type=float, default=4, help="for each line")
    t.add_argument("--memory", type=int, default=20_000, help="moments to pick from; a run has 3,000,000")
    t.add_argument("--lr", type=float, default=3e-4)
    t.add_argument("--stay", type=float, default=0.01)
    t.add_argument("--judge", choices=("mean", "min"), default="mean")
    t = sub.add_parser("speed")
    t.add_argument("--players", type=int, default=n)
    args = a.parse_args()
    {"train": train, "test": test, "speed": speed, "learning": learning,
     "graphs": lambda a: graphs(Path(a.run))}[args.do](args)


if __name__ == "__main__":
    main()
