#!/usr/bin/env python3
"""Does mlx_learner.py learn the same as learner() in train.py?

    python3 sim3d/learn/check_mlx.py                       # from new networks
    python3 sim3d/learn/check_mlx.py runs/a/state.pkl      # from a run's
    ... --device cpu                                       # without a Mac's GPU

Both start from the same state and get the same batches and random numbers. They round
differently, so they can't agree exactly. Instead JAX also does the sums in double
precision, and both are measured from that: MLX should be about as close as JAX is.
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
NAMES = ("actor", "critic", "target", "log_alpha")


def apart(a, b, start):
    """Biggest difference in any array, as a part of how far that array has moved."""
    worst = 0.0
    for x, y, z in zip(*(jax.tree.leaves(t) for t in (a, b, start))):
        x, y, z = (np.asarray(v, np.float64) for v in (x, y, z))
        moved = np.sqrt(((x - z) ** 2).mean())
        if moved > 0:
            worst = max(worst, np.sqrt(((x - y) ** 2).mean()) / moved)
    return worst


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("state", nargs="?")
    a.add_argument("--device", default="gpu", choices=("gpu", "cpu"))
    a.add_argument("--batch", type=int, default=1024)
    a.add_argument("--width", type=int, default=256)
    args = a.parse_args()
    n_obs, n_priv, rng, key = 38, 33, np.random.default_rng(1), jax.random.key(5)
    if args.state:
        state = pickle.loads(Path(args.state).read_bytes())[0]
        n_obs, args.width = state["actor"]["layers"][0][0].shape
        n_priv = state["critic"]["layers"][0][0].shape[1] - n_obs - train.ACTIONS
    init, many = train.learner(n_obs, n_priv, args.width, 3e-4, 0.01)
    if not args.state:
        state = init(jax.random.key(0))
    state = jax.device_get(state)
    normal = jax.random.normal

    def exactly(b, on):
        jax.config.update("jax_enable_x64", True)
        jax.random.normal = lambda k, shape: normal(k, shape, np.float32)     # the same numbers
        try:
            up = lambda t: jax.tree.map(lambda x: np.asarray(x, np.float64) if np.asarray(x).dtype == np.float32
                                        else np.asarray(x), t)
            return jax.device_get(train.learner(n_obs, n_priv, args.width, 3e-4, 0.01)[1](up(state), up(b), key, on))[0]
        finally:
            jax.random.normal = normal
            jax.config.update("jax_enable_x64", False)

    fast = mlx_learner.Learner(n_obs, n_priv, 3e-4, 0.01, args.device)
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

    print(f"{'':28s}{'MLX off by':>12s}{'JAX off by':>12s}   as a part of the distance moved")
    for n, on in ((1, 1.0), (10, 0.0), (10, 1.0), (50, 1.0)):
        b = {k: v[:n] for k, v in rows.items()}
        noise = np.stack([[normal(k, (args.batch, train.ACTIONS)) for k in jax.random.split(k2)]
                          for k2 in jax.random.split(key, n)], 1)
        s1, log1 = jax.device_get(many(state, b, key, on))
        s2, log2 = fast.updates(fast.load(state), b, mlx_learner.mx.array(noise), on)
        s2, true = fast.save(s2), exactly(b, on)
        assert all(p[1][0].count == q[1][0].count for p, q in zip(s1["opt"], s2["opt"]))
        off = [[apart(true[k], s[k], state[k]) for k in NAMES]
               + [apart(*([getattr(o[1][0], v) for o in t["opt"]] for t in (true, s, state))) for v in ("mu", "nu")]
               for s in (s2, s1)]
        for name, m, j in zip(NAMES + ("Adam's mean", "Adam's square"), *off):
            wrong = m > max(5 * j, ROOM[n])
            bad |= wrong
            print(f"{n:3d} updates{'' if on else '*':1s} {name:14s}  {m:12.1e}{j:12.1e}{'   <- WRONG' if wrong else ''}")
        logs = max(abs(log1[k] - log2[k]) / (abs(log1[k]) + 1e-6) for k in log1)
        bad |= logs > 1e-2
        print(f"{n:3d} updates{'' if on else '*':1s} losses         {logs:12.1e} from JAX")
    print("* while the actor is held still\n" + ("NOT the same" if bad else "They match."))
    raise SystemExit(int(bad))


if __name__ == "__main__":
    main()
