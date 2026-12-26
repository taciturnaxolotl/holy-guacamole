# Teaching the auto driver

`train.py` teaches a small network to correct the all-in-one driver (`brain/brain.c`)
in the 3D simulator. The rules keep driving, and the network adds to their stick and can
hold or release their brake. It starts by adding nothing, so it starts as good as the
rules.

## Run it on a Mac

Once, from `firmware/`:

```sh
python3 -m venv .venv && source .venv/bin/activate
pip install mujoco "jax[cpu]" optax numpy
cmake -B build-sim3d -S sim3d -DCMAKE_BUILD_TYPE=Release && cmake --build build-sim3d
python3 sim3d/learn/train.py speed
```

Then leave it overnight, plugged in with the lid open:

```sh
caffeinate -i python3 sim3d/learn/train.py train runs/night1 --hours 10
open runs/night1/graphs.html      # updates every minute
```

Ctrl-C stops it, and the same command carries on. After a restart it plays a few minutes
before it learns again, as past matches are not kept.

"Ahead of the rules" is the graph to trust: both drivers play the same matches with no
practice noise. When its shading stays above zero, check with matches it has never seen:

```sh
python3 sim3d/learn/train.py --flat 4000 test runs/night1 --fights 150 --exact --vary --first 10000
```

`--exact` matters: training uses faster, coarser physics, and a lead there may not hold.
None has held so far (see "Would a small neural network drive better?" in docs/driving.md).

Guac spins clockwise, as the real one does; `--spin 1`, before `train` or `test`, turns it
the other way. A network from one way drives the other with `test --mirror`, which swaps
left and right. That is exact against robots that are the same on both sides, and a guess
against ones with a weapon that turns flat, like Helix or a bar.

`--rock 0.01 --flat 2000`, before `train` or `test`, turns on the reaction wheel steering
from docs/driving.md. Test with the same settings you trained with. `learning` times the
network alone, to pick `--width`, `--batch` and `--players`.

`--learner mlx`, after `train` or `learning`, does the learning on the Mac's GPU
(`pip install mlx`), and `--learner mlx-cpu` on its CPU with Apple's matrix code. Runs can
change from one to another when restarted, as they save the same files. The learner itself is
`learner()` in `train.py`; `mlx_learner.py` copies it, so after changing either run
`python3 sim3d/learn/check_mlx.py`, which compares them.

Start a new folder when the simulator changes. A network trained on old damage or judging
rules has learned the wrong game. The same goes for a change to what the
network sees or controls in `env.c`, or to `SCALE`: test an older network with the
commit it was trained on.

The driver plays through the simulated camera here, in training and in `test`. Seen that way,
its 2,600 rpm cap (`top_rpm`) costs it matches against the Viper lifter, though it helps when
positions are exact: see "Slower spin wins more" in docs/driving.md. So part of a network's lead
over today's rules could come from working round the cap.

## Why it works this way

A core plays about 10 s of match a second, which is slow for learning. So:

- **Learn from every tenth of a second, several times.** Soft actor-critic keeps old
  moments and reuses them. PPO, the usual choice, throws them away, and evolution gets one
  score from a whole match. [FlashSAC](https://arxiv.org/abs/2604.04539) and
  [SimbaV2](https://arxiv.org/abs/2502.15280) are recent versions of the idea.
- **Correct a driver that already works.**
  [ResFiT](https://arxiv.org/abs/2509.19301) reports needing about 200 times fewer
  steps than PPO this way, on one simulated task. Matches the rules played go in first, as in
  [RLPD](https://arxiv.org/abs/2302.02948).
- **Let only the judge see everything.** The network sees what the driver's camera tracks
  give it, late and noisy. The critics, used only in training, also see true positions
  and damage.
- **Practise what is close.** With `--focus 1`, most practice goes to opponents it beats
  about half the time, where its choices matter. One it loses about two in three to gets weaker parts,
  less push and a slower weapon, down to 0.3 of normal, and stronger again as it starts to
  win (`--no-ease` turns that off). Against the made-up wedge the rules win 9 of 10 at 0.3,
  4 at 0.45 and none at 0.6. Matches that count are always at full strength.
- **Average the two critics** instead of trusting the lower one (`--judge min`), which
  [FastSAC](https://arxiv.org/abs/2512.01996) found better with layer norm.
- **Vary grip and part strength** (0.8 to 1.2 and 0.7 to 1.4 times), as the real ones are guesses.

It uses CPU cores. The one Mac GPU port of MuJoCo we read about,
[metal-mujoco](https://github.com/Ethan-shark/metal-mujoco), does not do cylinders or meshes.

## Not done yet

- **Opponents that learn too.** Ours follow fixed rules, so the network may learn their habits.
  [RoboStriker](https://arxiv.org/abs/2608.16195) trains two boxers against each
  other, and found that it only worked after a warm-up against an easy opponent.
- **Matching the real robot.** [Drone racing](https://pmc.ncbi.nlm.nih.gov/articles/10468397)
  corrected its simulator with about 50 s of real flight. Our flight logs could do the same.
- **Running it on the robot.** It needs an overhead camera, like the rules it corrects.

## Watching it learn

    python3 sim3d/learn/dashboard.py runs/a --flat 4000     # as given to train.py

`--tune runs/tune1` also shows a search by `tune.py` at the top: how far along it is, and
the wins for each opponent in its final check. It only reads that folder.
After `train.py test --final`, a run's card shows that test instead of its training matches.

Then open http://localhost:8008: the run's graphs, and below them a button that plays
one live match against each opponent, driven by the newest saved network. Click a
match to make it bigger. White
arrows are where the rules steer, orange with the network's correction. These are
extra matches, without the noise that practice ones have, and don't change the run.

They also fill three graphs: the latest wins by opponent, what the network
adds to the steering from each place around the opponent, and where the damage is
done. Wins come from the matches train.py plays both ways to compare, in `pairs.csv`.
Runs from before it wrote that keep one core at low priority playing instead.

`--beside` with one or two older runs' folders draws them all on the same graphs.

A run from before `pairs.csv` can have those matches played afterwards, with the networks
it saved: `python3 sim3d/learn/backfill.py runs/a --flat 4000`.

While a run is going, build into another folder (`-B build-watch`, then `--build
build-watch`): replacing the library it has loaded could crash it.
