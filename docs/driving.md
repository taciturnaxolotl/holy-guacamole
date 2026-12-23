# Driving the melty: what the simulator says

Simulated fights with the robot's own heading filter and drive control, the
v3.4h dimensions, an 8 ft arena and a simulated driver with 0.22 s reactions.
The robot has not spun yet, so the numbers are predictions. The guesses behind
them are marked in [firmware.md](firmware.md) section 5.

The simulated fights use grip control (below), which is **off** in the firmware
until it has been tried on the robot.

## Do this

1. **Spin up before going in.** From rest it takes about 2.3 s to pass
   3,000 rpm with the stick centred.
2. **Hold attack the whole time.** See the next section.
3. **Cross the arena at full stick, then ease to about 40% for the last half
   metre.** Full stick is twice as fast and costs about 10% of the spin. Against
   opponents that wait or stand still this was slightly quicker than one stick
   setting throughout.
4. **Sidestep a vertical spinner's charge.** Don't meet it head on. See
   "Attack patterns". Press a horizontal bar straight away instead: it is slow
   to spin up, and sidestepping it does nothing.
5. **Steer against the slide.** The robot carries on after the stick moves. The
   simulated driver compares where it is going with where it wants to go, and
   steers by the difference.
6. **Don't bother retreating to spin up.** With grip control on, backing off
   after a hit was no better than keeping a light stick on.
7. **Don't wait for a patient opponent.** Holding the middle won 21% of fights
   against one that stays away.

## Does attack mode make sense?

The speed does, the button doesn't. Nothing tried was better with attack
released. Full stick, 16 fights per opponent and speed:

| Spin throttle | Speed at full stick | Spin while moving | Hits over 20 J per minute, rammer / parked |
|---|---|---|---|
| 40% | 1.50 m/s | 2,010 rpm | 0 / 0 |
| 50% | 1.43 m/s | 2,240 rpm | 0 / 0.5 |
| 65% (cruise) | 1.09 m/s | 2,930 rpm | 4.2 / 11.5 |
| **75% (attack)** | 0.93 m/s | 3,320 rpm | 9.0 / 13.7 |
| 85% | 0.77 m/s | 3,630 rpm | 7.6 / 13.4 |
| 100% | about 0.6 m/s | about 4,000 rpm | 6.8 / 11.3 |

Slower spin does move faster, but saving attack for the strike does not pay: it
takes about a second to spin up and the last half metre takes less. Lowering the
throttle automatically with the stick was worse for the same reason. Going above
75% hits harder and less often, and finished fights no sooner outside the noise.

So make 75% the normal speed. The button could then select something slower for
testing.

## Attack patterns

A melty can move any way without turning. First pass from full spin, attack held
and a light stick, tyre grip 1.0, 80 starts with varied positions, opponent
speeds and reaction times. How often the opponent's weapon hit us:

| Pattern | Vertical spinner that charges | Drum, careful driver | Horizontal bar |
|---|---|---|---|
| Straight in | 97% | 88% | 100% |
| Zigzag | 96% | 52% | 100% |
| Flank: circle to its side, then in | 81% | 80% | 100% |
| Spiral: circle while closing | 52% | 38% | 100% |
| **Sidestep: wait, slip aside, hit as it passes** | **26%** | **33%** | 98% |

Every pattern still landed over 20 J in at least 80% of passes. The advantage
lasts one pass: after the first hit the robot is slow, and the opponent is back
before it has spun up.

## The all-in-one driver

`brain/brain.c` watches both robots and picks a move:

- **Recover** below about 1,700 rpm: spin up near the middle, dodge if chased.
- **Strike** when their front is safe, they are stunned, or we are very fast:
  full stick, easing off for the last half metre.
- **Slip** aside from a charge at a dangerous front.
- **Wait** a couple of seconds for them to come, then **circle** round them.
- Against a horizontal bar, press straight in on a light stick.

Its numbers were tuned by a cross-entropy search (`sim/tune.c`): try many random
settings, keep the best fifth, search closer round those. The bar rule was set
by hand, because the tuned rules did worse there. Wins in 30 fights per case
that the tuning never saw, both robots starting from rest:

| Opponent | Grip 0.8: driver / light stick | Grip 1.0 | Grip 1.2 |
|---|---|---|---|
| Rammer | 100% / 100% | 100% / 100% | 100% / 100% |
| Vertical spinner, charges | 0% / 0% | 50% / 30% | 86% / 63% |
| Wedge | 20% / 3% | 96% / 96% | 100% / 100% |
| Horizontal bar | 33% / 40% | 80% / 73% | 93% / 93% |
| Drum, careful driver | 3% / 3% | 86% / 76% | 100% / 93% |
| **Average** | **31% / 29%** | **82% / 75%** | **96% / 90%** |

With 30 fights, differences under about 20 points in one cell are noise.
**Tyre grip matters far more than tactics.** Grip sets how fast the robot spins
back up, and it spends most of a fight doing that. Most of the losses at 0.8 are
to spinners that come back first; the rest are draws, mostly against the wedge.

### Driving the real robot with it

`brain/` includes nothing from the simulator or the firmware, so a laptop can
load it. It takes positions, their age and our spin, and returns sticks. It
works out speeds, predicts over the delay, notices hits from lost spin, undoes
swapped names, and lets go of the stick when it has seen nothing for 0.4 s.
Give it the angle of the heading LED as well and it works the trim stick.
Without that the robot's idea of forward drifts, and a person has to trim.

`sim/camera.c` models an overhead camera: 50 ms late, 1 cm noise, a fixed 3 cm
offset, blind 5% of the time, touching robots seen as one, 10% of partings with
the names swapped for up to a second, and the opponent reported 0.6 m off for 5%
of the time the robots are close. The gaps and wrong positions follow a colour
tracker tried on NHRL overhead video. The rest are guesses.

Average wins over the five opponents at grip 1.0 and 1.2, 24 fights per case:

| Seen through | Wins |
|---|---|
| A person's eyes (0.22 s late, knows which way they face) | 88% |
| Default camera | 88% |
| Perfect camera | 91% |
| 150 / 250 ms late | 90 / 92% |
| 9 cm noise | 86% |
| 9 cm offset | 91% |
| Blind 40% of the time | 90% |
| Names swapped after every contact | 87% |
| Opponent misplaced 15% of the time when close | 86% |
| **Heading LED not seen, nobody trimming** | **73%** |

Differences under about 5 points are noise, so only the last one matters:
the camera has to see the heading LED, or a person has to keep trimming.

## What real fights say

- **Even good melties lose nearly half.** [Project LiftOff](https://wiki.nhrl.io/wiki/index.php/Project_LiftOff),
  a 3 lb melty, is 55-41 at NHRL. Its fights average 136 s, and it changes its
  ring and wheels to suit the opponent.
- **Get to the middle first.** A [12 lb melty's report](https://scholar.uc.edu/downloads/m326m3309?locale=es)
  puts one loss down to being knocked to the wall with a tooth stuck in it.
- **Check grip on the event's floor.** [Hit 'N Spin](https://www.swallenhardware.io/battlebots/2021/12/10/event-report-robot-ruckus-2021)
  could spin up but not travel on a plastic floor, and was counted out.
- **Reversed steering after a flip loses fights.** It happened in
  [the same robot's 2019 event](https://www.swallenhardware.io/battlebots/2019/11/13/event-report-robot-ruckus-2019),
  where most losses came from broken parts.
- **Waiting costs points.** Under [SPARC judging](https://sparc.tools/SPARC_Judging_Guidelines_v1.3.pdf),
  sitting still until they drive into the weapon earns no aggression.
- **Bite needs speed.** The usual [advice](https://runamok.tech/AskAaron/spinner_FAQ.html)
  is at least 1/4 inch per tooth. At 3,300 rpm with two teeth that takes about
  0.7 m/s of closing speed, so a light stick grazes an opponent that is not
  coming at you.
- **Practice counts most**, according to [Make's rules](https://makezine.com/article/technology/robotics/10-rules-to-win-at-robot-combat/).

No published measurements of antweight tyre grip turned up, so it is worth
measuring: pull the robot sideways with a luggage scale, wheels locked, and
divide the pull by the weight on the wheels.

## What limits movement

The push turns round with the robot, 50 to 60 times a second, and the wheels and
motor rotors must speed up and slow down that often. Their inertia eats most of it.
Full stick with attack held:

| Wheel + rotor inertia | Speed |
|---|---|
| 7.0e-6 kg·m² | 0.76 m/s |
| 5.7e-6 (estimate) | 0.93 m/s |
| 4.0e-6 | 1.30 m/s |
| 3.0e-6 | 1.70 m/s |

Lighter treads and hubs help most, because mass at the rim counts most. Grip
hardly changes travel speed, but it sets the spin-up time: 0 to 3,000 rpm takes
3.1 s at a grip of 0.6, 2.3 s at 0.8 and 1.5 s at 1.2.

## Light stick against full stick

Attack held, 24 fights per row, grip control on. Differences of a few seconds are noise:

| Opponent | Stick | Energy per hit over 10 J | Hits over 20 J per minute | Time to 150 J total |
|---|---|---|---|---|
| Parked | 40% | 28.7 J | 11.3 | 25 s |
| Parked | 100% | 26.8 J | 14.1 | 21 s |
| Waits | 40% | 25.0 J | 7.4 | 27 s |
| Waits | 100% | 19.8 J | 6.7 | 27 s |
| Rammer | 40% | 21.7 J | 8.9 | 24 s |
| Rammer | 100% | 19.0 J | 8.2 | 24 s |

Steady driving with attack held: 40% stick gives 0.45 m/s at 3,700 rpm, full
stick 0.93 m/s at 3,320 rpm.

## Grip control

After a hard hit the robot is at 500 to 1,500 rpm and sliding. The throttle is
open loop, so it stays at 65 to 75% and spins the wheels against the floor.
A spinning tyre has little grip left to stop a sideways slide: 3 m/s takes 2.0 s
to die away, and the robot hits the walls on the way.

`slip_margin` in `app_config_t` holds the spin throttle to at most that much
above the one that matches the present spin speed. At speed it does nothing.
Time to finish the opponent, light stick, 24 fights each:

| Opponent | Off | On (0.18) |
|---|---|---|
| Rammer | 51 s | 24 s |
| Waits | 49 s | 27 s |
| Parked | 36 s | 25 s |

The gain comes from more hits; the average hit is slightly weaker against
moving opponents. It still helped with different tyre stiffness, wheel inertia,
motor resistance, wall bounce, reaction time and a 10% error in `omega_free`.
On a slippery floor (grip 0.6) it helped against a parked opponent and hurt
against moving ones.

**Too small a value is worse than none.** At 0.12, higher motor resistance than
guessed left the robot too weak to spin up. On the bench, start at 0.25 and
lower it while spin-up from rest takes no longer than with it off.

## Worth trying on the robot

**The ESC current limit is not worth raising.** An earlier version of this page
said it was. That model cut the current within each turn. AM32 averages it over
about 50 ms, two or three turns, and with that modelled, 5, 8, 12 and 20 A
drive almost the same.

**Set the drive phase.** Expect the robot to slide about 40° toward the spin
direction at any speed. The trim stick hides it; `drift_phase = 0.70` removes
it. See [calibration.md](calibration.md).

**Battery.** Fights averaged 65 mAh or less of the 380 mAh pack.

## The bug this found

Once the simulated accelerometers felt hits, a hard one could leave the heading
filter at the right speed with the wrong sign, because `omega² r` is the same
both ways round. Heading then ran backwards, and steering was gone until the
robot slowed below about 670 rpm. It happened in 109 of 128 fights. The filter
now takes the direction from the sign of the railed gyro, and it happened in
none.

## In 3D

`firmware/sim3d/` puts the robot in MuJoCo with the real heading filter and
drive code, so it can tilt, leave the floor and land upside down. It is slower
than the flat sim, so use it for those questions and the flat sim for tuning.

![Hit by a vertical spinner in the 3D simulator](sim3d.png)

![A match against a drum, and one against a horizontal bar](match3d.png)

**Whole matches.** `fights3d` puts the all-in-one driver and the opponents'
drivers in the 3D arena for two minutes. A robot loses when it has taken 150 J,
when it is counted out after 10 s, or on damage when time runs out. Wins at
tyre grip 1.0:

| Opponent | 3D, all-in-one driver | 3D, light stick straight in | Flat sim, all-in-one driver |
|---|---|---|---|
| Vertical spinner | 8 of 8 | 5 of 8 | 50% |
| Wedge | 7 of 8 | 6 of 8 | 96% |
| Rammer | 5 of 8 | 5 of 8 | 100% |
| Horizontal bar | 0 of 8 | 0 of 8 | 80% |
| Drum | 0 of 8 | 0 of 8 | 86% |

With 8 matches per box, only large differences mean anything.

- **It spends the match trying to spin up.** Average spin was 430 to 1,210 rpm,
  against 1,190 to 2,200 in the flat sim, so its hits are weak. The flat sim
  stuns an opponent for 0.06 s per joule after a hit. In 3D nothing does, and it
  is back before we have spun up. Which is nearer the truth is not known, but it
  is a reason to distrust the flat sim's win rates.
- **More grip or a head start did not fix it.** Grip 1.2 won 10 of 20, and 3 s to
  spin up before the opponent moves won 9 of 20, against 20 of 40 without.
- **Walls and floor cost more spin than the opponent does.** The body and teeth
  scraping the arena took more energy per match than all the hits either way.
- **The vertical spinner beats itself.** Every one it lost to the all-in-one
  driver was a count-out on its back. This one cannot right itself; many can.

**Hits.** A vertical spinner (25 J) drives in at 2 m/s, 40 runs each, followed
for two seconds:

| Our spin | Thrown, average | Thrown, most | Ends upside down |
|---|---|---|---|
| stopped | 3 cm | 16 cm | 0 of 40 |
| 1,000 rpm | 6 cm | 33 cm | 0 of 40 |
| 2,000 rpm | 8 cm | 39 cm | 1 of 40 |
| 3,500 rpm | 19 cm | 56 cm | 2 of 40 |

An earlier version of this page said that spin keeps the robot from flipping.
That came from an opponent whose skid dragged on the floor, and it did not
survive the fix. In whole matches our robot turned over 9 to 44 times. That is
probably more than a real one would, since the contacts are hard and nothing
bends.

**Upside down, steering has to be mirrored.** The robot still spins the same
way seen from above, but backwards in its own frame. Without a correction the
heading light turns against the trim stick, so trimming it to the front leaves
it 179° off, and steering is mirrored. `app_state_step()` works out which way up
the robot is and swaps the stick, trim and drift phase to match. It then drives
the same way as upright, to within a degree.

![Driving on its back, before and after](upside-down.png)

It goes by the direction of spin, because the motors only push one way. It
changes its mind after 50 ms above 480 rpm the other way; slower than that, the
last answer stands. In 192 simulated hits, 24 for each starting speed and way
up, it was right by the end every time the robot was fast enough to steer, and
wrong for 0.25 s at the longest.

- A hit that really spins the robot backwards while upright fools it until the
  motors turn it round again, about 0.6 s. It is too slow to steer then anyway.
- After a flip the light settles somewhere new, so trim it to the front again.
- To check it on the robot: spin it up on its back, with the weapon guarded, and
  see that the trim stick moves the light the way it does upright.

**Travel depends on the tread's vertical stiffness**, which the flat sim leaves
out. Full stick, upright, with `drift_phase` set so that the default stiffness goes
where the stick points (90°):

| Tread stiffness | 0.25x | 0.5x | 1x | 2x | 4x |
|---|---|---|---|---|---|
| Speed, m/s | 1.25 | 1.06 | 0.53 | 0.15 | 0.18 |
| Direction | 121° | 107° | 91° | 127° | 82° |

The flat sim says 0.93 m/s, and needs `drift_phase` 0.70 where this one needs
-0.15. The real stiffness is not known, so take neither
sim's travel speed or slide angle as a prediction, and set `drift_phase` from
what the robot does.

Guesses: contact hardness and bounce, tread stiffness and grip, the opponent's
shape, and the 150 J. Weapon teeth pass through the floor and walls, where a
plain disc rides instead. The arena has a roof at 0.6 m.

## Not in the model

The flat sim, which every result outside "In 3D" comes from, has nothing out of
plane. Neither sim breaks or bends anything. Damage limits are 150 J each way, picked for comparing tactics. A wedge lifts us only as lost
grip for a moment. The opponents' weapon energies are typical figures, not
measurements of a real robot.

## Running it

```sh
cd firmware
cmake -B build-sim -S sim && cmake --build build-sim
build-sim/strategy 24                      # all tactics, all opponents
build-sim/strategy 12 opponent=1 tactic=12 head_start=3
build-sim/tune 10 40 3                     # search for better driver settings
sim/web/build.sh                           # playable page in build-web/

pip install mujoco                         # the 3D sim
cmake -B build-sim3d -S sim3d && cmake --build build-sim3d
build-sim3d/run3d check
build-sim3d/run3d hit 3500 1 40
build-sim3d/fights3d run 8 opponent=drum tactic=13
python3 sim3d/build_replay.py build-sim3d build-web/replay-3d.html
```

`sim/pilot.c` lists the tactics, `sim/opponent.h` the opponents. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
