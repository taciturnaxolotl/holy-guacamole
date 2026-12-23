# Driving the melty: what the simulator says

Simulated fights with the robot's own heading filter and drive control, the
v3.4h dimensions, an 8 ft arena and a simulated driver with 0.22 s reactions.
The robot has not spun yet, so the numbers are predictions. The guesses behind
them are marked in [firmware.md](firmware.md) section 5.

The simulated fights use grip control (below), and the 3D ones also cut the
steering when the wheels slip. Both are **off** in the firmware until they have
been tried on the robot.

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
- Against a horizontal bar, press straight in on a light stick, but let the spin
  come back first when it is below 2,400 rpm.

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

The driver has since learnt to wait for its spin against a bar and to keep further
off walls, tuned in 3D (below). That helps a little here too.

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
| Parked | 37 s | 25 s |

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
when it is counted out after 10 s, or when time runs out and the judges prefer
the other one. Wins at tyre grip 1.0, all-in-one driver, with and without the
steering cut below. These came before the changes to damage and to the bar's
driving in "Damage by part", so compare the columns, not the totals:

| Opponent | Steering cut on | Off |
|---|---|---|
| Vertical spinner | 8 of 8 | 8 of 8 |
| Wedge | 8 of 8 | 8 of 8 |
| Rammer | 8 of 8 | 8 of 8 |
| Drum | 8 of 8 | 4 of 8 |
| Horizontal bar | 3 of 8 | 2 of 8 |
| Average match | 37 s | 102 s |
| Average spin | 1,870 rpm | 910 rpm |

The first run of these matches had 20 wins of 40 and a robot that bounced most
of the time. Two mistakes in the simulator caused that. MuJoCo's `implicitfast`
integrator feeds energy to a body spinning this fast, and the matches' time step
did not divide the control period, so the robot's clock ran 4% off and it steered
the wrong way. Both are fixed, and `run3d check` tests for them.

![How high the robot was in a match, before and after the fixes](hopping.png)

- **Don't steer while the wheels run away.** `steer_slip_max` in `app_config_t`
  stops steering while the motors' telemetry shows the wheels turning that much
  faster than the spin explains, which means they are off the floor or spinning
  on it. Steering a robot that is hopping keeps it hopping. At 0.2 the matches
  end almost three times sooner. At speed it does nothing: full stick from 3,000 rpm
  travels at 0.38 m/s either way. It is off in the firmware until tried.
- **The result does not hang on the guesses tried.** With the cut on, 17 to 20 of
  20 matches were won with half or twice the damage limit, softer contacts, less
  bouncy contacts, and opponents stunned for 0.05 s per joule.
- **Changing the robot made little difference.** Wheels 30% lighter won 18 of
  20, 8 A motors 18, grip 1.2 won 17 and grip 0.8 won 16, against 18 as it is.
- **Tactics made none.** The light stick straight in won 18 of 20 too.
- **The horizontal bar is the opponent to worry about.** The all-in-one driver
  stops steering at it below 2,400 rpm (`bar_slow_rpm`) and keeps further from
  the walls (`wall_room` 0.6). Current results are under "Damage by part".
- **The vertical spinner is flattering.** It cannot right itself; many can.

To try the steering cut on the robot: log both motors' rpm and the spin with it
off. The wheels should turn 2.74 times per turn of the body when gripping. Set
`wheel_per_body` to what you see, then `steer_slip_max` to 0.2.

**Damage by part.** Each robot is hurt by the share of a hit's lost energy that
the other one brought, going by how fast the two surfaces were moving. Before
this, a weapon that met our ring was charged to us in full, our own spin
included, so a 20 J bar hurt as much as a 45 J one. The energy also counts
against what it lands near: our motors, the opponent's wheels or its weapon. A
part breaks at about 30 J (60 J for a weapon), up to a quarter more or less per
match (`part_j`). Without its weapon an opponent rams; with no wheels or motors
left, a robot is counted out.

The bar robot's driver was also at fault. After a hit it often stood on its edge,
held up by its own spinning bar like a gyroscope, and faced us only 10% of the
time. It now lets the bar slow until it falls flat, and waits for the bar to spin
up before it comes in.

All-in-one driver with all of this, steering cut on, `play_out=1`, 8 matches each:

| Vertical spinner | Wedge | Rammer | Drum | Horizontal bar | All |
|---|---|---|---|---|---|
| 8 | 7 | 8 | 8 | 5 | 36 of 40 |

More matches against the bar, with the faster settings, put it at 31 of 80. A
lighter stick (11 of 40 against 12) and waiting for 3,000 rpm before steering (35
of 80 against 31) made no clear difference. Batches of 40 gave 12 and 19 wins for
the same driver, so smaller ones say little.

**Assists for a person driving.** Measured before "Damage by part"; rerun
afterwards with 30 matches each, the steering cut won 21 against 8 without. These need nothing the board doesn't have. The
simulated driver here is clumsy: full stick straight at where the opponent was
0.35 s ago, and it trims only when the light is well off. 90 matches each, 30
against each of the drum, vertical spinner and bar, with the faster settings
`step=1e-4 contact=5e-4`:

| Assist | Matches won |
|---|---|
| None | 28 of 90 |
| Steering cut | 81 of 90 |
| Steering cut, and no steering until spun back up | 85 of 90 |

- **The steering cut is the one that matters.** With the slower, more accurate
  settings it won 12 of 15 against 4 of 15 without. It helps a clumsy driver far more
  than the all-in-one driver, which already eases off by itself.
- **Holding the steering until it has spun up** (`hold_below`, `hold_until` in
  `app_config_t`) adds little: its lead of 4 is within what chance could give, and
  in two smaller batches it gained 3 wins of 20 and lost 1 of 20. It is off in the
  firmware. It lets go after 3 s, so a robot that cannot spin up can still move.
- **Not worth a sensor yet.** Pointing the stick at the opponent, as an infrared
  sensor might allow, and a heading that never drifts made no clear difference in
  20 matches each.

**Ricochets.** From 3,500 rpm, touching a wall gently throws the robot off at 7
to 8 m/s, against roughly 0.4 m/s driving, and 5 to 6 m/s from 2,500 rpm. It
leaves 25° to 36° round from straight out, counter-clockwise seen from above,
whatever way it came in. That angle comes from the wall's friction, which is a guess.
It costs 1,300 to 1,900 rpm.

Bouncing off a wall at a spinning opponent that stands still got there in 0.3 to
0.5 s instead of 1.0 to 1.75, but hit it 8 to 11 times in 16 instead of 14 to 16,
for 2 to 11 J instead of 12 to 14. In whole matches it changed nothing, so the
driver does not use it. Keep off the walls: they take the spin that hits need.

**How a match ends** follows
[MRCA's rules](https://docs.google.com/document/d/1A3H4qUD5gavUpnrbM_T5pSLp5FmKuVVwXHL0bRRfBec/mobilebasic):
two minutes, a ten-second count for a robot that stops moving, and a tap-out at
any time. With `play_out=1`, as on the page, a robot that has taken too much
damage goes dead in the arena and is counted out or taps out. If time runs out, three
judges split 17 points each over damage, control and aggression, as in
[SPARC's guidelines](https://sparc.tools/SPARC_Judging_Guidelines_v1.3.pdf).
How the simulated judges turn a match into points, and when an opponent taps
out, are made up.

![The page: picking a fight, a match, and the result](match-page.png)

**The arena** is 8 x 8 ft with walls 4 ft high, as at
[one Michigan event](https://www.robotcombatevents.com/events/10822).
[Motown Bot Showdown](https://www.robotcombatevents.com/events/10793) lists 8 x 8 ft
with a wood floor. That Michigan arena also has a pit that opens for the last 45 s,
which neither sim has.

**Hits.** A vertical spinner (25 J) drives in at 2 m/s, 40 runs each, followed
for two seconds:

| Our spin | Thrown, average | Thrown, most | Ends upside down |
|---|---|---|---|
| stopped | 3 cm | 31 cm | 3 of 40 |
| 1,000 rpm | 5 cm | 34 cm | 0 of 40 |
| 2,000 rpm | 9 cm | 55 cm | 0 of 40 |
| 3,500 rpm | 20 cm | 56 cm | 0 of 40 |

So spin does seem to keep it upright, though 3 flips is a small number.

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
up, it was never wrong for longer than 0.17 s while fast enough to steer. One
run ended while it was still wrong.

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
| Speed, m/s | 1.19 | 1.01 | 0.47 | 0.19 | 0.37 |
| Direction | 119° | 104° | 89° | 183° | 201° |

The flat sim says 0.93 m/s, and needs `drift_phase` 0.70 where this one needs
-0.15. The real stiffness is not known, so take neither
sim's travel speed or slide angle as a prediction, and set `drift_phase` from
what the robot does.

**What would make it faster across the floor.** Full stick from 3,500 rpm, in 3D:

| Change | Speed, m/s |
|---|---|
| None | 0.47 |
| Wheels and rotors with a third less inertia | 0.60 |
| Half the inertia | 0.81 |
| More steering throttle, `max_authority` 0.75 (0.5 now) | 0.41 |
| 1.0 | 0.22 |
| Square-wave steering | 0.56, but about 90° off |
| Tread a quarter as stiff | 1.21 |

The tread is the big unknown. A 2.5 mm VytaFlex 40 tread works out at very
roughly 37 kN/m, about 20 times softer than this sim's default. At that stiffness
the sim robot bounces at close to its spin rate and spends most of its time off
the floor when it steers, at anything from 0.1 to 1 m/s. Whether the real one
hops is a thing to film at the first drive.

Guesses: contact hardness and bounce, tread stiffness and grip, the opponent's
shape, and the 150 J. Weapon teeth pass through the floor and walls, where a
plain disc rides instead. The arena has a roof at 1.2 m.

## Not in the model

The flat sim, which every result outside "In 3D" comes from, has nothing out of
plane. Parts break in the 3D sim but nothing bends. Damage limits are 150 J for a robot and 30 J for a part, picked for comparing tactics. A wedge lifts us only as lost
grip for a moment. The opponents' weapon energies are typical figures, not
measurements of a real robot.

## Running it

```sh
cd firmware
cmake -B build-sim -S sim && cmake --build build-sim
build-sim/strategy 24                      # all tactics, all opponents
build-sim/strategy 12 opponent=1 tactic=12 head_start=3
build-sim/tune 10 40 3                     # search for better driver settings
nix develop .#web --command sim/web/build.sh   # playable page in build-web/

pip install mujoco                         # the 3D sim
cmake -B build-sim3d -S sim3d && cmake --build build-sim3d
build-sim3d/run3d check
build-sim3d/run3d hit 3500 1 40
build-sim3d/fights3d run 8 opponent=drum tactic=13
pip install trimesh fast-simplification    # packs the robot's CAD into the page
nix develop .#web --command sim3d/web/build.sh   # playable matches in build-web/
```

`sim/pilot.c` lists the tactics, `sim/opponent.h` the opponents. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
