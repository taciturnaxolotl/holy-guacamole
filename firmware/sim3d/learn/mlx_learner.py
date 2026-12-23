"""The learner from train.py on a Mac's GPU, with Apple's MLX (pip install mlx).

It does the same sums as learner() in train.py, which is the one to change first:
check_mlx.py compares the two. Three things are different, all for speed. Each
network's numbers sit in one long array, so that Adam is one operation on the GPU and
not ten. The memory of past matches is in memory the GPU can read, so batches are
picked and scaled there. And the random numbers for a call are drawn all at once.
"""

import math

import mlx.core as mx
import numpy as np

ACTIONS = 3
RATE1, RATE2, TINY = 0.9, 0.999, 1e-8     # optax.adam's own
CLIP, FOLLOW = 10.0, 0.005


class Learner:
    def __init__(self, n_obs, n_priv, lr, stay, judge="mean", device="gpu"):
        mx.set_default_device(mx.Device(getattr(mx, device)))
        self.n_obs, self.lr, self.stay, self.shared = n_obs, lr, stay, {}
        self.both = mx.mean if judge == "mean" else mx.min       # how two critics make one
        self.pick, self.step = mx.compile(self._pick), None

    # ---- between here and train.py ----

    def zeros(self, name, shape):
        """A numpy array that the GPU can read too."""
        a = mx.zeros(shape, mx.float32)
        mx.eval(a)
        self.shared[name] = a
        return np.array(a, copy=False)

    def load(self, state):
        """From the state train.py saves."""
        import jax
        leaves, self.tree = jax.tree.flatten(state)
        self.kinds = [(np.shape(x), np.asarray(x).dtype) for x in leaves]
        part = jax.tree.unflatten(self.tree, range(len(leaves)))
        adam = [o[1][0] for o in part["opt"]]
        self.where = {"actor": part["actor"], "critic": part["critic"], "target": part["target"],
                      "alpha": part["log_alpha"]}
        for name, a in zip(("actor", "critic", "alpha"), adam):
            self.where |= {name + "_m": a.mu, name + "_v": a.nu}
        self.where = {k: jax.tree.leaves(v) for k, v in self.where.items()}
        self.counts = [a.count for a in adam]
        s = {k: mx.array(np.concatenate([np.ravel(leaves[i]) for i in v]).astype(np.float32))
             for k, v in self.where.items()}
        shapes = lambda name: [self.kinds[i][0] for i in self.where[name]]
        self.actor_shapes, self.critic_shapes = shapes("actor"), shapes("critic")
        mx.eval(s)
        self.step = mx.compile(self._update)
        # The three always move together. Kept with the rest, so that a Ctrl-C can't part them.
        return s | {"count": int(leaves[self.counts[0]])}

    def save(self, s):
        """Back to what load() took, in numpy."""
        import jax
        leaves = [None] * len(self.kinds)
        for name, at in self.where.items():
            flat, i = np.array(s[name]), 0
            for k in at:
                shape, dtype = self.kinds[k]
                n = math.prod(shape)
                leaves[k] = flat[i:i + n].reshape(shape).astype(dtype)
                i += n
        for k in self.counts:
            leaves[k] = np.asarray(s["count"], self.kinds[k][1])
        return jax.tree.unflatten(self.tree, leaves)

    def many(self, s, batches, key, learn_actor):
        """One update for each row of batches: arrays, or what Memory.draw gives."""
        import jax
        n, size = batches["r"].shape if "r" in batches else batches["at"].shape
        noise = mx.random.normal((2, n, size, ACTIONS), key=mx.array(np.asarray(jax.random.key_data(key))))
        return self.updates(s, batches, noise, learn_actor)

    def updates(self, s, batches, noise, learn_actor):
        if "at" in batches:
            b = self.pick(self.shared, *(mx.array(batches[k]) for k in ("at", "mean", "std")))
        else:
            b = {k: mx.array(v) for k, v in batches.items()}
        n, logs, count = b["r"].shape[0], [], s["count"]
        s = {k: v for k, v in s.items() if k != "count"}
        learn_actor = mx.array(learn_actor, mx.float32)
        for i in range(n):
            count += 1
            # Adam's correction for having started from zero.
            fix = mx.array([1 / (1 - RATE1 ** count), 1 / (1 - RATE2 ** count)], mx.float32)
            s, log = self.step(s, {k: v[i] for k, v in b.items()}, noise[0, i], noise[1, i], fix, learn_actor)
            logs.append(log)
            mx.async_eval(s, log)       # start on this one while the next is lined up
        log = mx.stack(logs).mean(0)
        mx.eval(s, log)
        return s | {"count": count}, dict(zip(("critic", "q", "size", "alpha", "logp"), log.tolist()))

    # ---- the sums ----

    def _pick(self, memory, at, mean, std):
        b = {k: v[at] for k, v in memory.items()}
        for k, m, d in (("o", mean[:self.n_obs], std[:self.n_obs]), ("p", mean[self.n_obs:], std[self.n_obs:])):
            for x in (k, k + "2"):
                b[x] = mx.clip((b[x] - m) / d, -8, 8)
        return b

    @staticmethod
    def _split(flat, shapes):
        ends = np.cumsum([math.prod(s) for s in shapes])
        return [x.reshape(s) for x, s in zip(mx.split(flat, ends[:-1].tolist()), shapes)]

    @staticmethod
    def _run(p, x):
        """One network, or with a first axis of two on every array, both critics."""
        row = (lambda v: v[:, None]) if p[0].ndim == 3 else (lambda v: v)
        for W, b, g, c in (p[0:4], p[4:8]):
            x = mx.fast.layer_norm(x @ W + row(b), None, None, 1e-6) * row(g) + row(c)
            x = mx.maximum(x, 0)
        return x @ p[8] + row(p[9])

    def _sample(self, p, o, eps):
        y = self._run(p, o)
        mean, log_std = y[..., :ACTIONS], mx.clip(y[..., ACTIONS:], -5, 1)
        u = mean + mx.exp(log_std) * eps
        logp = (-0.5 * eps ** 2 - log_std - 0.919 - 2 * (0.6931 - u - mx.logaddexp(-2 * u, mx.array(0.0)))).sum(-1)
        return mx.tanh(u), logp

    def _adam(self, s, name, g, fix, on=1.0):
        """Clipped and stepped as optax does. With on=0 it stays put, but Adam still remembers."""
        g = g.reshape(-1)
        # Summed in rows: one long sum of singles was off by a part in 20,000 on a CPU.
        size = mx.sqrt(mx.pad(g * g, (0, -g.size % 512)).reshape(-1, 512).sum(1).sum())
        g = g * mx.where(size < CLIP, 1.0, CLIP / size)
        m = RATE1 * s[name + "_m"] + (1 - RATE1) * g
        v = RATE2 * s[name + "_v"] + (1 - RATE2) * g * g
        step = self.lr * m * fix[0] / (mx.sqrt(v * fix[1]) + TINY)
        return {name: s[name] - step * on, name + "_m": m, name + "_v": v}

    def grads(self, s, b, eps1, eps2):
        """Losses and gradients, each network's as a list."""
        actor, critic = self._split(s["actor"], self.actor_shapes), self._split(s["critic"], self.critic_shapes)
        alpha = mx.exp(s["alpha"][0])
        full = mx.concatenate([b["o"], b["p"]], -1)
        a2, logp2 = self._sample(actor, b["o2"], eps1)
        q2 = self._run(self._split(s["target"], self.critic_shapes), mx.concatenate([b["o2"], b["p2"], a2], -1))
        goal = mx.stop_gradient(b["r"] + b["left"] * (self.both(q2[..., 0], 0) - alpha * logp2))

        def critic_loss(c):
            q = self._run(c, mx.concatenate([full, b["a"]], -1))[..., 0]
            return ((q - goal) ** 2).mean(-1).sum(), q.mean()

        def actor_loss(p):
            a, logp = self._sample(p, b["o"], eps2)
            q = self.both(self._run(critic, mx.concatenate([full, a], -1))[..., 0], 0)
            return (alpha * logp + self.stay * (a ** 2).sum(-1) - q).mean(), logp.mean(), mx.abs(a).mean()

        (lc, q), gc = mx.value_and_grad(critic_loss)(critic)
        (la, logp, size), ga = mx.value_and_grad(actor_loss)(actor)
        return gc, ga, {"critic": lc, "q": q, "size": size, "alpha": alpha, "logp": logp, "actor": la}

    def _update(self, s, b, eps1, eps2, fix, learn_actor):
        gc, ga, log = self.grads(s, b, eps1, eps2)
        flat = lambda g: mx.concatenate([x.reshape(-1) for x in g])
        new = self._adam(s, "critic", flat(gc), fix)
        new |= self._adam(s, "actor", flat(ga), fix, learn_actor)
        new |= self._adam(s, "alpha", -(log["logp"] - 0.5 * ACTIONS) * learn_actor, fix, learn_actor)
        new["target"] = s["target"] + FOLLOW * (new["critic"] - s["target"])
        return new, mx.stack([log[k] for k in ("critic", "q", "size", "alpha", "logp")])
