#!/usr/bin/env python3
"""Does mlx_learner.py learn the same as learner() in train.py?

    python3 sim3d/learn/check_mlx.py                       # from new networks
    python3 sim3d/learn/check_mlx.py runs/a/state.pkl      # from a run's
    ... --device cpu                                       # without a Mac's GPU

Both start from the same state and get the same batches and random numbers. They round
differently, so they can't agree exactly. Instead JAX also does the sums in double
precision, and both are measured from that: MLX should be about as close as JAX is.
What should not move has to be exactly equal. Two states are pushed on purpose to where
the clipped gradients and the limits on the noise come into play. The random numbers MLX
draws for itself can't match JAX's, so those are checked for being fresh and normal.
"""

import argparse
import pickle
from pathlib import Path

import jax
import numpy as np

import mlx_learner
import train

# Differences grow with every update, by luck: over six new networks both MLX and JAX came
# out anywhere from 3e-5 to 2e-2 off after 50. One update is the strict test.
ROOM = {1: 1e-4, 10: 1e-3, 50: 2e-2}
JUMP = 0.05
NAMES = ("actor", "critic", "target", "log_alpha")


def apart(a, b, start):
    """Biggest difference in any array, as a part of how far that array has moved.
    Infinite for any difference at all in one that should not have moved."""
    worst = 0.0
    for x, y, z in zip(*(jax.tree.leaves(t) for t in (a, b, start))):
        x, y, z = (np.asarray(v, np.float64) for v in (x, y, z))
        moved = np.sqrt(((x - z) ** 2).mean())
        off = np.sqrt(((x - y) ** 2).mean())
        if not np.isfinite(off) or (moved == 0 and off > 0):
            return np.inf
        if moved > 0:
            worst = max(worst, off / moved)
    return worst


def pushed(state, log_std, mean, loud):
    """With this log_std, give or take a lot, so that part of it is past a limit, and
    critics that care loud times as much, so that the actor's gradient is clipped too."""
    W, b = (np.array(x) for x in state["actor"]["out"])
    W[:, train.ACTIONS:] = np.random.default_rng(7).normal(size=W[:, train.ACTIONS:].shape) * 2 / np.sqrt(len(W))
    b[:train.ACTIONS], b[train.ACTIONS:] = mean, log_std
    louder = [np.asarray(x) * np.float32(loud) for x in state["critic"]["out"]]
    return state | {"actor": state["actor"] | {"out": [W, b]}, "critic": state["critic"] | {"out": louder}}


def own_noise(fast, state, at):
    """many() draws its own noise and picks its own batches. Is that all it does?"""
    used, updates = [], fast.updates

    def spy(s, batches, noise, on):
        used.append(np.array(noise))
        return updates(s, batches, noise, on)

    fast.updates = spy
    try:
        end, log = fast.many(fast.load(state), at, jax.random.key(1), 1.0)
        fast.many(fast.load(state), at, jax.random.key(2), 1.0)
        fast.many(fast.load(state), at, jax.random.key(1), 1.0)
    finally:
        fast.updates = updates
    x, other, again = used
    flat = x.reshape(-1, x.shape[-2] * x.shape[-1])         # a row for each time noise is needed
    near = np.abs(np.corrcoef(np.concatenate([flat, other.reshape(flat.shape)]))
                  - np.eye(2 * len(flat))).max()
    sides = np.abs(np.corrcoef(x.reshape(-1, x.shape[-1]).T) - np.eye(x.shape[-1])).max()
    n = x.size
    fine = {"mean 0": abs(x.mean()) < 5 / np.sqrt(n), "spread 1": abs(x.std() - 1) < 5 / np.sqrt(2 * n),
            "normal tails": abs((x ** 4).mean() - 3) < 5 * np.sqrt(96 / n),
            "never repeated": near < 6 / np.sqrt(flat.shape[1]) and sides < 6 * np.sqrt(x.shape[-1] / n),
            "the same from the same key": np.array_equal(x, again)}
    return end, log, x, fine


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("state", nargs="?")
    a.add_argument("--device", default="gpu", choices=("gpu", "cpu"))
    a.add_argument("--judge", choices=("mean", "min"), default="mean", help="as given to train.py")
    a.add_argument("--batch", type=int, default=1024)
    a.add_argument("--width", type=int, default=256)
    args = a.parse_args()
    n_obs, n_priv, rng, key = 38, 47, np.random.default_rng(1), jax.random.key(5)
    if args.state:
        state = pickle.loads(Path(args.state).read_bytes())[0]
        n_obs, args.width = state["actor"]["layers"][0][0].shape
        n_priv = state["critic"]["layers"][0][0].shape[1] - n_obs - train.ACTIONS
    init, many = train.learner(n_obs, n_priv, args.width, 3e-4, 0.01, args.judge)
    if not args.state:
        state = init(jax.random.key(0))
    state = jax.device_get(state)
    normal = jax.random.normal

    exact = []

    def exactly(state, b, on, key):
        jax.config.update("jax_enable_x64", True)
        jax.random.normal = lambda k, shape: normal(k, shape, np.float32)     # the same numbers
        try:
            up = lambda t: jax.tree.map(lambda x: np.asarray(x, np.float64) if np.asarray(x).dtype == np.float32
                                        else np.asarray(x), t)
            exact or exact.append(train.learner(n_obs, n_priv, args.width, 3e-4, 0.01, args.judge)[1])
            return jax.device_get(exact[0](up(state), up(b), key, on))[0]
        finally:
            jax.random.normal = normal
            jax.config.update("jax_enable_x64", False)

    fast = mlx_learner.Learner(n_obs, n_priv, 3e-4, 0.01, args.judge, args.device)
    back = fast.save(fast.load(state))
    assert jax.tree.structure(back) == jax.tree.structure(state)
    assert all(np.array_equal(x, y) and np.asarray(x).dtype == np.asarray(y).dtype
               for x, y in zip(jax.tree.leaves(back), jax.tree.leaves(state)))
    print("state: the same after going there and back")

    # Picking and scaling a batch, from a memory that has wrapped round.
    x = lambda *s: rng.normal(size=s).astype(np.float32)
    here, there = (train.Memory(20_000, n_obs, n_priv, 0.99, 3, f) for f in (None, fast))
    for _ in range(3):
        ep = {"o": x(9001, n_obs) * 3, "p": x(9001, n_priv), "a": np.tanh(x(9000, 3)), "r": x(9000) * 0.1}
        here.add(ep), there.add(ep)
    mean, std = x(n_obs + n_priv), 0.5 + np.abs(x(n_obs + n_priv))
    rows = here.draw(np.random.default_rng(3), 50, args.batch, mean, std)
    at = there.draw(np.random.default_rng(3), 50, args.batch, mean, std)
    got = fast.pick(fast.shared, *(mlx_learner.mx.array(at[k]) for k in ("at", "mean", "std")))
    gap = max(np.abs(rows[k] - np.array(got[k])).max() for k in rows)
    print(f"batches: at most {gap:.1e} apart")
    bad = gap > 1e-5

    # The way train.py calls it, against the same batches and noise handed over ready made.
    few = at | {"at": at["at"][:5]}
    end, log, noise, fine = own_noise(fast, state, few)
    same, log2 = fast.updates(fast.load(state), {k: v[:5] for k, v in rows.items()}, mlx_learner.mx.array(noise), 1.0)
    gap = apart(fast.save(same), fast.save(end), state)
    fine["used as drawn"] = gap < ROOM[10] and all(abs(log[k] - log2[k]) <= 1e-3 * abs(log2[k]) + 1e-6 for k in log)
    print("its own noise: " + ", ".join(k if v else f"NOT {k}" for k, v in fine.items()))
    bad |= not all(fine.values())

    # A state that has learned a little, so Adam remembers something, with rewards big enough to clip.
    big = rows | {"r": rows["r"] * 300}
    warm = jax.device_get(many(state, {k: v[-10:] for k, v in rows.items()}, jax.random.key(9), 1.0))[0]
    # (Critics this loud can't store so small a step exactly, so there Adam's mean is the test of them.)
    mx, hard = mlx_learner.mx, {}
    for name, log_std, mean in (("high", 1.0, 0.0), ("low", -5.0, 2.0)):
        for loud in 10.0 ** np.arange(1, 7):
            st = pushed(warm, log_std, mean, loud)
            g = fast.grads(fast.load(st), {k: mx.array(v[0]) for k, v in big.items()}, *mx.array(noise[:, 0]))
            size = {k: float(mx.sqrt(sum((x * x).sum() for x in part))) for k, part in zip(("critic", "actor"), g)}
            size["alpha"] = abs(g[2]["logp"].item() - 0.5 * train.ACTIONS)
            if size["actor"] > 20:
                break
        hard[name] = st
        y = train.np_actor({"mean": 0, "std": 1} | st["actor"], rows["o"][0])[1]
        edge = np.mean(y == (1 if name == "high" else -5))
        print(f"{name} noise: {edge:.0%} of it at the limit, gradients (clipped at 10) of "
              + ", ".join(f"{v:.3g} for {k}" for k, v in size.items()))
        assert (0.02 < edge < 0.98 and min(size["critic"], size["actor"]) > 10
                and (name == "high" or size["alpha"] > 10)), "this no longer tests what it should"

    print(f"{'':33s}{'MLX off by':>12s}{'JAX off by':>12s}   as a part of the distance moved, at worst")
    for case, start, n, on in (("", state, 1, 1.0), ("", state, 10, 0.0), ("", state, 10, 1.0), ("", state, 50, 1.0),
                               ("high", hard["high"], 1, 1.0), ("low", hard["low"], 1, 1.0), ("low", hard["low"], 1, 0.0)):
        # Now and then rounding puts one of a batch on the other side of a bend, in either
        # learner, and the gradient jumps. So the hard cases need four batches of five to
        # match, and the other to be a small jump at most.
        tries, offs, logs = 5 if case else 1, [], []
        for t in range(tries):
            b, k1 = {k: v[t * n:t * n + n] for k, v in (big if case else rows).items()}, jax.random.fold_in(key, t)
            noise = np.stack([[normal(k, (args.batch, train.ACTIONS)) for k in jax.random.split(k2)]
                              for k2 in jax.random.split(k1, n)], 1)
            s1, log1 = jax.device_get(many(start, b, k1, on))
            s2, log2 = fast.updates(fast.load(start), b, mx.array(noise), on)
            s2, true = fast.save(s2), exactly(start, b, on, k1)
            assert all(p[1][0].count == q[1][0].count for p, q in zip(s1["opt"], s2["opt"]))
            offs.append([[apart(true[k], s[k], start[k]) for k in NAMES]
                         + [apart(*([getattr(o[1][0], v) for o in t["opt"]] for t in (true, s, start))) for v in ("mu", "nu")]
                         for s in (s2, s1)])
            logs.append(np.max([abs(log1[k] - log2[k]) / (abs(log1[k]) + 1e-6) for k in log1]))
        offs, logs = np.array(offs), np.max(logs)        # numpy's max keeps a NaN
        label = f"{case:4s} {n:3d} updates{'' if on else '*':1s}"
        for name, m, j in zip(NAMES + ("Adam's mean", "Adam's square"), *offs.transpose(1, 2, 0)):
            fine = m <= np.maximum(5 * j, ROOM[n])
            wrong = not (np.isfinite(m).all() and fine.sum() >= tries - (tries > 1) and m[~fine].max(initial=0) < JUMP)
            bad |= wrong
            print(f"{label} {name:14s}  {m.max():12.1e}{j.max():12.1e}{'' if fine.all() or wrong else '   one jumped'}{'   <- WRONG' if wrong else ''}")
        bad |= not logs <= 1e-2
        print(f"{label} losses         {logs:12.1e} from JAX")
    print("* while the actor is held still\n" + ("NOT the same" if bad else "They match."))
    raise SystemExit(int(bad))


if __name__ == "__main__":
    main()
