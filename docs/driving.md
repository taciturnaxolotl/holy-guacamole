# Driving the melty: what the simulator says

Simulated fights with the robot's own heading filter and drive control, the
v3.4h dimensions, an 8 ft arena and a simulated driver with 0.22 s reactions.
The robot has not spun yet, so the numbers are predictions. The guesses behind
them are marked in [firmware.md](firmware.md) section 5.

The simulated fights use grip control (below), and the 3D ones also cut the
steering when the wheels slip and hold it back at low spin. All three are
**off** in the firmware until they have been tried on the robot.

## Do this

1. **Spin up before going in.** From rest it takes about 2.3 s to pass
   3,000 rpm with the stick centred.
2. **Don't bother holding attack.** 65% throttle does as well as 75% in whole
   matches. See the next section.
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

Not clearly. In the flat sim 75% hits harder than 65%, but whole matches in the 3D sim
don't show a gain. Flat sim, full stick, 16 fights per opponent and speed:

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

Whole matches in the 3D sim, where hits also wear out our own parts: seven opponents,
the same seeds for each speed, no spin cap, clockwise, full time step.

| Throttle | Steady spin | Clumsy person | All-in-one driver |
|---|---|---|---|
| 55% | not measured | 40 of 56 | 36 of 55 |
| **65% (normal)** | about 2,950 rpm | 42 of 56 | 39 of 55 |
| 75% (attack) | about 3,400 rpm | 35 of 56 | 41 of 55 |

None of these differences is clear of luck (65% against 75% for the person: p = 0.14).
So 65% stays the normal speed, and holding attack is optional. In a match the spin
averages only 2,100 to 2,300 rpm at those two, because hits keep taking it away.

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
- Cut the motors above 2,600 rpm: see "Slower spin wins more".
- **Wait** a couple of seconds for them to come, then **circle** round them.
- Against a horizontal bar, press straight in on a light stick, but let the spin
  come back first when it is below 2,000 rpm.

Its numbers were tuned by a cross-entropy search in the flat sim: try many random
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
  ring and wheels to suit the opponent. [DeepMelt](https://wiki.nhrl.io/wiki/index.php/DeepMelt)
  is 4-6 and lost mostly on judges' decisions.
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

Match results in this section from before "What would make a better robot" were run
before the tyre, part strength, judging and wedge fixes. Take them as history.

**Whole matches.** `fights3d` puts the all-in-one driver and the opponents'
drivers in the 3D arena for two minutes. A robot loses when its frame, its
electronics or both its wheels break, when it is counted out after 10 s, or when time runs out and the judges prefer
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
Then film it from the side at full stick while it is still spinning up. If it
tips, set `steer_flat_rpm` to 4000.

**Damage by part.** Rebuilt on 2026-12-23, when both a fight's length and what broke
looked wrong. Four things decide it now.

*A hit's energy goes to the softer side.* Both robots feel the same force, so the one
that gives way more takes more of the energy, whoever was moving. Each shape has a
yield strength in its model (`user` in the XML), and its mounts add some give of their
own. A steel drum against our nylon shell leaves us 87%; tooth against titanium
bar is about even. Before, the slower robot
took most of it even if it was struck on steel.

*Parts bend, then break.* A hit is split into its separate blows, a few milliseconds
each. A blow below a part's limit springs back; only what is past it wears the part
out. That follows
[the RioBotz tutorial](https://issuu.com/coldteck/docs/riobotz_combot_tutorial/164),
where damage comes from the energy an impact loses to bending and breaking. A worn
part works worse on the way: just before breaking, a motor gives half its torque, a
weapon runs at 65% speed and an opponent's wheel at half speed.

| Part | Limit per blow | Breaks after this much past it |
|---|---|---|
| Our motors | 4 J | 45 J |
| Their wheels | 5 J | 75 J |
| Their weapon | 10 J | 180 J |
| Our frame, struck on the steel ring | 12 J | 270 J |
| Our frame, struck on bare nylon by something blunt | each joule counts 2.5 times | |
| Their frame | 8 J | 210 J |

*Steel slices into nylon.* A tooth does not bounce off nylon. It pushes through against
40 MPa times the area it is cutting, and the sim remembers what is gone. One pass of the
Viper bar 1.5 to 6 mm deep takes 2 to 20 J and moves us well under 1 m/s, where the rigid
frame took about 50 J and moved us 5.7. A
separate, much more detailed simulation of that hit gave 1.4 to 22 J and 0.05 to 0.5 m/s.
Cuts wear a frame without any limit per blow, but slowly: ours takes 1,300 J of them and
an opponent's 600 J. That is a guess that a robot can lose a twentieth of its nylon, at the
5 mm³ per joule of the detailed simulation, and it decides the horizontal spinners: at
270 J the Viper bar won 16 of 16, at 1,300 J it won 10.

A push can stop a tooth within one step of the sim but not throw it back, and the energy
counted is exactly what the robots lose; `run3d check` tests that. Before this, deep cuts
counted for up to 1.6 times what the blade gave up, most of all at coarse time steps.

Our frame's top and bottom edges are domed as in the CAD. That alone changed nothing.

*Electronics are shaken to death.* Each robot's boards are weights on springs that
swing when their robot is knocked, by the other robot, a wall, the floor or the roof.
A swing's speed is its size times its rate, the usual measure of how badly a shock
strains something; [100 inches per second](https://blog.vibrationdata.com/?p=5604),
2.5 m/s, is a common limit below which electronics need no shock test. Life goes as speed
to the power 6.4, and Steinberg allows six times the 20-million-cycle bend for a shock
([summary](https://www.vibrationdata.com/tutorials2/electronic_rd_n.pdf)), which
makes one full swing at 2.3 times the shock limit fatal:

| Board | Swings at | One full swing breaks it |
|---|---|---|
| Our main board, up and down | 550 Hz | 7.2 m/s |
| Our main board, sideways | 1,500 Hz | 22 m/s |
| Our ESC | 1,500 Hz | 22 m/s |
| Theirs, small boards in tape or foam | 250 Hz | 22 m/s |

7.2 is worked out for the XIAO, 21 mm long and soldered at its edges, 13 mm from the
middle of a 1.6 mm board held 69 mm apart. A 28 mm ESC
board works out at 17 to 23, swinging at 1,500 to 2,000 Hz, and the rest borrow its 22. The rates are estimates. So a kick from below is what
our electronics mind most.

![Share of fights that end within two minutes, real and simulated](damage-early.png)

*How tough parts are* is set from real fights. At
[NHRL's October 2026 event](https://brettzone.nhrl.io/brettZone/v2/t/nhrl_oct26_3lb/fights)
59 of 128 fights, 46%, were won by knockout or tap-out within two minutes. Those are 3 lb robots
in three-minute fights, the nearest record found. The old model ended 97% of its matches by
then, so the breaking points above were tripled. The chart has the six opponents run on both
models; the seeds, judging and driver settings differ. New matches, seeds 9000 to 9015,
`play_out=1`, 16 each:

| Opponent | Wins | Ended early | Average | What broke on us |
|---|---|---|---|---|
| Drum | 12 | 7 | 93 s | electronics 4 |
| Viper drum | 13 | 10 | 106 s | electronics 3 |
| Vertical spinner | 13 | 16 | 82 s | electronics 3 |
| Forked vertical | 13 | 15 | 72 s | electronics 3 |
| Viper wedge | 15 | 8 | 106 s | electronics 1 |
| Viper lifter | 15 | 1 | 116 s | electronics 1 |
| Horizontal bar | 12 | 12 | 78 s | electronics 4 |
| Viper bar | 6 | 13 | 90 s | electronics 7, frame 3 |
| Helix | 6 | 10 | 91 s | electronics 5, frame 3 |
| All | 105 of 144 | 92 (64%) | 92 s | |

Sixteen matches a row is too few to compare opponents or settings. The other three, on
the same seeds but where tap-outs and counts end a match for good: rammer 16 of 16, DDT 0,
made-up wedge 0. DDT's blade passes under our frame and into the wheels, so motors and
electronics go first. The bar, Viper
bar, Helix and DDT were rerun after a fix to how cuts are counted: 12, 10, 6 and 0 wins.
The rest of the table is from before it.

About 40% of the wear on our electronics came from walls, floor and roof, which used to
do none.

Still guesses: how the limits compare between parts, the 2.5, the twentieth, the boards' rates, and that
hard contacts take about 0.2 ms. A cut frame gets no weaker and keeps its shape for
everything but teeth. Each part is up to a quarter stronger or weaker per match, and
`strength` scales them all.

The bar robot's driver was also at fault. After a hit it often stood on its edge,
held up by its own spinning bar like a gyroscope, and faced us only 10% of the
time. It now stops the bar until it falls flat, and waits for the bar to spin
up before it comes in. It sees that it is tipped up after 0.15 s and brakes the bar
as hard as its motor drives it, which some ESCs do and others don't. Letting it coast
left the three bar robots standing on their sides for 13 to 16% of a match; braking
makes that 4 to 6% (12 to 14 matches each).

**One dead motor does not stop us.** The body still turns the good wheel all the way
round, so it can push the same way once a turn. In the sim it crosses the floor at
about half the speed and takes 3.3 s instead of 1.8 to reach 3,000 rpm at cruise
throttle. The dead motor is taken to turn freely; one that is shorted would drag.

Older results, from before that rebuild. All-in-one driver, steering cut and limit on, `play_out=1`, 8
matches each:

| Vertical spinner | Wedge | Rammer | Drum | Horizontal bar | All |
|---|---|---|---|---|---|
| 8 | 3 | 8 | 8 | 2 | 29 of 40 |

The wedge used to be beaten by many small hits adding up. Now most of them do
nothing, and it wins on points by shoving us about.

**The made-up wedge always wins, and it isn't a bug.** 0 of 12, against 12 of 12 for
the Viper wedge. It is steel, 30 degrees and the full 454 g; Viper's is plastic, 52
degrees and 313 g. Small batches of 4 to 6, changing the made-up one towards the Viper:

| Wedge | Wins |
|---|---|
| Lighter, plastic or slower, one at a time | 0 of 18 |
| Steeper | 1 of 6 |
| Steeper and slower | 0 of 4 |
| Steeper, lighter and slower | 1 of 4 |
| Steeper and plastic | 2 of 4 |
| Steeper, plastic and lighter | 9 of 10 |

Its floor friction (0.05, 0.2 or 0.35) and the page's finer time step (0 of 4) change
nothing. The judges have it right: the wedge has our robot spun down, tipped or thrown
for 43 to 59 s of a match. Batches this small only show the pattern.

With the older damage, where every joule counted, the bar was beaten in 31 of 80
matches at the faster settings. A lighter stick (11 of 40 against 12) and waiting for 3,000 rpm before steering (35
of 80 against 31) made no clear difference. Batches of 40 gave 12 and 19 wins for
the same driver, so smaller ones say little.

**Steering too hard at low spin tips it over.** Steering rocks a robot on two
wheels, and only its spin holds it flat. Past a limit it runs on the edge of its
ring, off the floor nearly all the time, and goes 80 to 90° from where the stick
points. That is much of why its driving looks random. The most steering that
keeps it flat, as `max_authority`:

| Spin held, rpm | 1,580 | 2,020 | 2,480 | 2,920 | 3,130 |
|---|---|---|---|---|---|
| Steering | 0.06 | 0.11 | 0.20 | 0.33 | 0.58 |

A tread a quarter as stiff gives nearly the same numbers. `steer_flat_rpm` in
`app_config_t` caps the steering at `max_authority * (rpm / steer_flat_rpm)^3`.
It is off in the firmware and 3,500 in the 3D matches. In matches it made no
clear difference: 35 of 40 against 31, 21 of 30 against 21, and 23 of 30 against
20 for a clumsy driver.

**Driving barely decides a match yet.** 32 matches each against the wedge, bar,
drum and vertical spinner, faster settings:

| Who steers | Won | Damage done | Average match |
|---|---|---|---|
| All-in-one driver | 20 | 156 J | 60 s |
| Nobody, stick centred | 19 | 110 J | 75 s |
| At random | 17 | 116 J | 80 s |
| The driver, plus an unreal extra push of 0.1 g | 22 | 168 J | 57 s |
| The driver, plus 0.3 g | 26 | 173 J | 48 s |

At about 0.5 m/s against opponents that do 2 or more, it cannot choose which
clashes to have. Getting across the floor faster is worth more than cleverer
steering. Wheels with half the inertia were not enough: 7 of 30 against the
wedge and bar, where the standard ones won 16 of 40.

**What wins a clash with the horizontal bar.** 404 clashes, J dealt less J taken:

| Where or when | Net |
|---|---|
| Its front, within 30° | -8 |
| Its side or back, more than 90° round | +10 |
| Blade at full speed | -7 |
| Blade below three quarters | +8 |
| It comes in faster than 2 m/s | -16 |
| We spin below 2,400 rpm | -9 |
| Above 3,000 rpm | -3 |

So get round it, or hit it again while its blade is slow. The robot rarely can: a driver that
tried 25 sticks a second ahead in a rough model and took the best one won 16 of
40 against the wedge and bar, the same as the rules. With the extra 0.3 g it did
worse, 7 of 30 against 20. It is not in the code.

**Attacking a guarded front.** The all-in-one driver used to strike a vertical spinner,
drum or wedge head on only above 3,890 rpm, which it hardly ever reached, so it hung back
next to them. It now strikes as soon as it has spun back up, 2,180 rpm. That won 108 of
112 matches against 104 over seven such opponents, so it is bolder and no worse. With
the newer damage model it won 49 of 72 against 47. Going
back in even earlier, at 1,700 rpm, won 101.

**Assists for a person driving.** Measured before "Damage by part"; rerun
with an earlier version of that, 30 matches each, the steering cut won 21 against
8 without. These need nothing the board doesn't have. The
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
leaves 25° to 36° round from straight out, in the direction it spins (clockwise
seen from above on the real robot), whatever way it came in. That angle comes from
the wall's friction, which is a guess. It costs 1,300 to 1,900 rpm.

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
They count driving at the other robot as aggression, but not being thrown at it.
Control is leaving the other one helpless within 2 s of touching it: thrown, tipped up,
stopped, or on its back and unable to drive. Getting a weapon back up to
speed after a hit counts too. A full-body spinner like ours gets at least 2 of the 5
points for aggression, because nobody can attack it without driving into its weapon. If both robots break together, or the
clock runs out during a count, the judges or the count decide it at once. How the
points are split beyond that, and when an opponent taps out, are made up.

![The page: picking a fight on a computer and a phone, the settings, and a match](match-page.png)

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

**Travel.** The tyres are springs, 40 kN/m each, which is roughly what 2.5 mm of
VytaFlex 40 works out at. Full stick from 3,400 rpm gives 0.74 m/s towards where the
stick points, with `drift_phase` 0.70, as in the flat sim. A tread from a quarter to
four times as stiff gives the same speed and direction. Until 2026-12-23 the tyres
were a hard contact that carried no load two thirds of the time, so ignore older
speeds, and the older `drift_phase` of -0.15.

**Steering below about 3,000 rpm can throw it.** With `steer_slip_max` and
`steer_flat_rpm` both off, full stick at 2,000 rpm tips the rim into the floor, which
turns spin into height: over a metre. With both on it stays down. On the robot, spin
up before steering, and try those two settings early.

### What would make a better robot

Bench runs in the sim, attack held:

| Change | Top spin energy | 0 to 60 J | Full stick |
|---|---|---|---|
| Today's guac | 108 J | 1.6 s | 0.70 m/s |
| Wheels and rotors with half the inertia | 108 J | 1.6 s | 1.46 m/s |
| Wheels 20% bigger | 151 J | 1.6 s | 0.71 m/s |
| Both, with 30% more grip | 153 J | 1.3 s | 1.44 m/s |
| 30% more grip | 108 J | 1.3 s | 0.70 m/s |
| 30% less grip | 105 J | 2.3 s | 0.71 m/s |
| Motors with 25% more kv | 166 J | 1.6 s | 0.50 m/s |
| Attack throttle 100% | 185 J | 1.6 s | 0.37 m/s |
| Everything 15% smaller across | 107 J | 1.6 s | 0.58 m/s |

Whole matches, against the wedge, bar and drum and three real robots (Viper with its
wedge and with its bar, and DDT), same seeds for every row:

| Change | Won | Score against today's |
|---|---|---|
| Today's guac | 60 of 120 | |
| 30% more grip | 64 of 120 | +0.05 ± 0.04 |
| Half the wheel and rotor inertia | 72 of 120 | +0.15 ± 0.05 |
| Half the inertia, wheels 20% bigger, 30% more grip | 75 of 120 | +0.14 ± 0.05 |

The score is damage dealt less damage taken, over 150 J, plus half a point for a win.
On 84 new matches each the inertia gain shrank: 37 for today's guac, 35 with a
quarter less, 40 with half (+0.05 ± 0.05). Together that is 97 against 112 of 204, which
could be luck. So lighter wheels double the floor speed, but nothing tried here
clearly wins more matches. Half the inertia also needs lighter motor bells, not
only lighter hubs and treads. Its present value is an estimate.

![Floor speed and matches won for four builds](better-guac.png)

### Lighter wheels or grippier wheels?

Grip first. Lighter wheels make it drive faster, but win no more matches.

The wheel is only about half of what spins. From the CAD, the tread is 1.66e-6 kg·m² and
the hub 1.06e-6, out of the 5.7e-6 estimated for wheel and rotor together. The motor's
rotor is the other 3.0e-6 or so, so a wheel that weighed nothing would still not halve it.

| Wheel | Wheel + rotor | Full stick | Catch |
|---|---|---|---|
| Today | 5.7e-6 | 0.70 m/s | |
| 8 mm wide instead of 12 | 4.8e-6 | about 0.85 | narrow treads have shredded on other ant melties |
| Foam tread, 0.4 g/cm³ | 4.7e-6 | about 0.87 | foam grips poorly bare, and tears |
| Weightless | 3.0e-6 | about 1.3 | |

Matches against the forked spinner and the Viper's drum, bar and lifter, clockwise, on
exact positions. `floor=0.5` halves the grip of both robots' tyres; "lighter" is 18% less
wheel and rotor inertia, about the foam tread:

| | Won | Average spin |
|---|---|---|
| Normal floor, today | 50 of 60 | 1,770 rpm |
| Normal floor, lighter | 47 of 60 | 1,760 rpm |
| Slippery floor, today | 16 of 72 | 1,090 rpm |
| Slippery floor, lighter | 13 of 72 | 1,130 rpm |
| Slippery floor, our tyres 40% grippier | 54 of 72 | 1,660 rpm |

![What spins with each wheel, and matches won](wheel-grip.png)

Grip hardly changes driving speed, but at 0.5 it takes 3.0 s to reach 2,600 rpm
instead of 1.5, and at 0.3 it never gets there. After each hit it has to do that again.

**A wider wheel, 16 mm instead of 12,** is not worth a new frame by itself. It would fill
the 4 mm between the motor's bell and the tread, with the wheel wells 4 mm further in.

| | 12 mm | 16 mm |
|---|---|---|
| Wheel | 10.4 g | 13.5 g; the pair adds 6.2 g and the bigger wells save about 4.8 g |
| Wheel + rotor | 5.7e-6 kg·m² | 6.7e-6 |
| Full stick | 0.70 m/s | 0.60 m/s |
| 0 to 2,600 rpm | 1.5 s | 1.5 s |
| Hub stress, 100 N on the side of the rim | 36 MPa | 27 MPa |
| Tread lean at 4,000 rpm | 0.35 mm | 0.35 mm |
| Won, normal floor | 50 of 60 | 45 of 60 |
| Won, slippery floor | 16 of 72 | 16 of 72, or 24 if width gives 10% more grip |

Those win counts are within luck of each other. Width barely changes grip on a clean rough
floor, because [rubber's friction hardly depends on pressure there](https://arxiv.org/abs/1512.01359);
on a dusty floor it is not known. The gain is a third more rubber to wear through and a hub
that takes side hits better. So it belongs in the next frame if treads wear out or
shred too soon. Its frame has not been drawn or stress tested.

What is not known: the real grip of any of these rubbers on an arena floor, and so whether
40% more can be had. The rotor's share is a difference between an estimate and the CAD.

- **Measure it.** Lock the wheels and drag the robot sideways with a luggage scale, on a
  dusty floor and again after wiping the treads with alcohol. A pull of about 0.7 of its
  weight (320 g) is where the sim is comfortable, and 0.5 (230 g) is trouble.
- **Try VytaFlex 30.** It fits the same hub and mould. See
  [the tread sims](../cad/scripts/wheel_sim/README.md).
- **Cleats** are the other known answer: the 3 lb melty
  [Project LiftOff](https://wiki.nhrl.io/wiki/index.php/Project_LiftOff) runs titanium
  cleat wheels, now with moulded rubber too, for grip once the cleats wear. Check that an event allows them.

### Taking turns: better opponents, then a better guac

The opponents' drivers used to stand still turning about half the time, and bounced
on their own blade for seconds after a hit. Now they steer while they drive, add stick
when their weapon's motor twists them round, back out when stuck, and let the weapon
slow down when they are not flat on the floor. The drums and the vertical spinner blip their
weapon to flip themselves back over.

Over 180 matches each, at grip 1.0 and 0.8 and with parts 0.6 and 1.6 times as strong, the
new drivers did 18% more damage to our robot. It won about as often: 101 against
103 before.

Then our side, against the new drivers. These are wins with the change against wins
without, on the same matches:

| Tried | First | On new matches |
|---|---|---|
| Full throttle and more spin first, against bars | 11 against 3 of 36 | 5 against 4 of 18 |
| More spin before attacking (2,800 rpm) | 32 against 29 of 45 | 41 against 41 of 72 |
| Rush a bar while its blade is slow, else back off | 15 against 8 of 48 | 13 against 16 of 72 |
| Hold the middle and let them come | 29 against 27 of 45 | |
| Faster steering (square wave) | 33 against 32 of 54 | |
| 8 A per motor | 25 against 24 of 36 | |

Nothing held up, so the auto driver and the default settings are unchanged. Small batches
kept finding gains that were luck. Treat fewer than 100 matches as a hint.

**Speed across the floor follows the motor's peak current.** At full stick, with the
default steering: 0.47 m/s at 12 A, 0.70 at 20 A and 0.71 at 40 A. The simulator assumes 20 A.
Check the ESC's own limit before anything else.

**Square-wave steering pushed 90 degrees off** (`DRIFT_MOD_SQUARE`, not the default). It
is fixed. Full stick now gives 0.81 m/s at 3,220 rpm, against 0.70 at 3,410 for the default.

### Ricochets, and circling after a hit

54 matches with every wall touch logged:

- Guac touches a wall about 32 times a match, which costs it 360 J, more than
  twice what it deals. Over half of the touches come straight after a hit and a
  third after another wall, so 85% are not the driver's doing.
- A touch costs about half the spin, however gentle it is. The ring climbs the
  wall and throws guac off at about 2 m/s per 1,000 rpm, some 25° against the
  spin from straight out.
- Steering does almost nothing to a slide. Cutting the motors does: from 3 m/s
  guac stops in 0.55 m, against more than 1 m while it spins up, because tyres
  busy with one can't do the other.

The all-in-one driver now uses both. `slide()` in `brain.c` predicts its own slides
and bounces, which cuts the error 0.22 s ahead from 28 to 9 cm. It asks for the
motors off (`brake`) when it would slide into a wall within `brake_s`.

| 360 matches, four batches | Wins | Lost to walls |
|---|---|---|
| Braking | 237 | 305 J |
| No braking | 219 | 367 J |

It was ahead in every batch, but the last and largest was only 98 to 93 of 144, so
the gain is small. The first two batches used exact positions, the other two the
driver's own late view. The prediction alone won no more, and letting the bounce
happen when it pointed at the opponent was worse: 37 of 72 against 47.

**Circling after a hit is a wobble, not a lost heading.** Guac tips a few degrees
onto its rim and runs round a circle about 5 cm wide, twice a second, like a
dropped coin. The motors feed it: a 1.4° wobble grows to 8° while spinning up and
dies away with the motors off. It is there about 40% of the match. How long it
lasts depends on the tread's stiffness and damping, which are guesses, and half
the stiffness stopped it in one test. So film the first hits to see if it is real.

`wobble_max` in `app_config_t` feels it with the gyro's x and y and, until it
settles, stops steering and holds the wheelspin to `wobble_slip`. At 0.03 it held
that 8° to about 1° without slowing the spin-up. In matches it cut the wobbling
from 42% to 32% of the time, but won 62 of 108 against 68, as guac can't get away
while it calms down. 0.03 also stops all steering: a held stick alone rocks guac by about
0.06, and by 0.15 at most, so it moved 2 cm in 1.5 s. The switch on the match page uses
0.2, which hits reach and steering doesn't. That setting has not been scored in matches.
It is off in the firmware.
Weaker versions that kept steering did not calm it. "Reaction wheels" below does.

### Pinned

Held against a wall by a wedge, guac used to go still and stay there. Grip control
allows only about 18% throttle at a standstill and `steer_flat_rpm` takes the steering
away, so it had almost nothing left to push with.

With `shake` in `app_config_t`, below 240 rpm for a quarter of a second counts as
jammed. Then it runs the wheels in turn, 0.06 s each, for 0.4 s, pushes with both for
0.4 s, all at 75% throttle, and repeats until it turns faster than 380 rpm. Spinning up
from rest passes 240 rpm too soon to set it off.

Car mode ([tricks.md](tricks.md)) shoves with 75% throttle when a wheel turns at less
than 60% of the speed asked for, and rests the motors for half a second after every two.

Placed against a wall or in a corner with the opponent pushing, and counted as free once
it had moved 0.4 m within 5 s:

| Opponent, tries | Spinning, before | after | Car mode, before | after |
|---|---|---|---|---|
| Wedge, 48 | 28 | 38 | 12 | 26 |
| Viper wedge, 48 | 34 | 34 | 13 | 24 |
| Rammer, 24 | 24 | 24 | 13 | 18 |

A corner is still the worst place to be: against either wedge it gets out of one in
about half of the tries spinning and a third in car mode. The driver in these tries held the stick towards the
middle and knew the heading exactly, which a person does not.

**Before turning it on:** a motor pushing against something that will not move gets hot
fast, and the simulator does not model that. Try it on the bench with short pushes.

### Reaction wheels

**Steering tips the robot with its wheels, not with its push.** To push once a turn,
the wheels and rotors speed up and slow down once a turn, and that twists the body the
other way about the axle. By hand calculation the twist is about ten times what the
push on the floor does. Worse, a flat robot rocks about its axle at nearly one swing
a turn by itself, so each push lands in time with the last one.

How far it tips goes with 1 / (spin² x the sum of mass times height squared). That sum
was a guess in the 3D model, 3.0e-5 kg·m². The CAD parts give 1.9e-5, and about 2.0e-5
with the screws and wires they leave out, so the model now uses 2.0e-5. **Results from
before that show guac steadier than it is.** With it, the old match
setting (`steer_flat_rpm` 3500) makes it hop at full stick from 3,000 rpm up, so matches
now use 4000.

The same twist can hold it flat. `rock_damp` in `app_config_t` drives the two wheels
against each other to oppose the rocking the gyro feels, on top of the steering.
Full stick from the spin shown, average of four directions:

![Height off the floor and distance travelled, with and without](reaction-wheels.png)

| Settings | Off the floor | 1,500 rpm | 2,000 | 2,500 | 3,000 | 3,500 |
|---|---|---|---|---|---|---|
| `steer_flat_rpm` 3500 | about 30% from 3,000 rpm up | 0.42 m | 0.62 m | 0.81 m | 0.61 m | 0.63 m |
| `steer_flat_rpm` 4000, as the matches | never | 0.31 m | 0.46 m | 0.62 m | 0.73 m | 0.77 m |
| `rock_damp` 0.005, `steer_flat_rpm` 3000 | never | 0.47 m | 0.66 m | 0.81 m | 0.85 m | 0.80 m |

Distances are towards the stick in 1.6 s. So the wheels take it about 50% further than
4000 does from 1,500 rpm, and 4% further from 3,500. After a knock at 1,500 rpm it
rocked under 2°, where without it rocked 9° for over a second and did not get back to
3,000 rpm in 1.2 s. With an ESC lag of 3 and 5 ms, and throttle changes limited to 16%
per ms, it stayed on the floor and still went further than 4000 did.

No clear gain in matches. 72 each on the newest sim, same seeds, against the wedge, bar,
vertical spinner, Viper drum, Viper bar and DDT:

| Settings | Won | Damage dealt | Damage taken |
|---|---|---|---|
| `steer_flat_rpm` 3500 | 34 | 265 J | 364 J |
| `steer_flat_rpm` 4000 | 37 | 269 J | 337 J |
| `rock_damp` 0.005, `steer_flat_rpm` 3000 | 34 | 244 J | 312 J |

Both changes come out about 30 J a match better on damage dealt less damage taken, which
is still within luck.

**It is off in the firmware.** With the gyro's axes or the motors the wrong way round it
drives the rocking instead, and in the sim that turned the robot over in about a
second. [calibration.md](calibration.md) has the check to do first. The gyro's x and y
are now turned into the robot's frame, since the chip sits 166° round on the board.
Without the gyro check, set `steer_flat_rpm` to 4000 rather than 3500.

**The ESC's ramp setting can switch steering off.** AM32 limits how fast the throttle
changes, from [0.1 to 25% per ms](https://github.com/am32-firmware/AM32/blob/main/Inc/eeprom.h),
and [16 is its default](https://github.com/am32-firmware/AM32/issues/466). In the flat
sim, full stick with attack held:

| Ramp, % per ms | 1 | 2 | 5 | 10 | 16 | none |
|---|---|---|---|---|---|---|
| Speed, m/s | 0.07 | 0.14 | 0.36 | 0.77 | 0.92 | 0.92 |

So check that both channels are at 16 or more. Below 16 the push also comes later, which
turns the direction.

**Spinning up and steering share the grip.** While the tyres spin it up they have almost
nothing left to push sideways. Holding the spin instead, from 1,500 rpm with
`rock_damp`, moved it 6 cm in the first 0.3 s, against under 1 cm. From 2,000 rpm up it
gained nothing. It is not in the code.

**Hits always throw it back and to its left.** The teeth sweep the same way at every
hit. In 142 simulated hits on two opponents standing still, from behind and from the side,
the average throw was back and to the same side in every group, at 1.2 to 5 m/s, and the
other robot went ahead and to the opposite side. The simulator spun counter-clockwise,
where that side is the right. The real robot spins clockwise, the mirror image, so for it
the side is the left. So come in with open floor behind you and to your left. Teaching the
all-in-one driver to do that made no difference to its matches (31 wins against 33 of 72),
so it is not in the code.

### Slower spin wins more, and where a hit throws guac

![Hits throw guac back and to its left; capping the spin wins more matches](spin-cap.png)

Before this, guac broke in most of its losses, with the electronics gone in about
half, and most of its wins were judges' decisions. So staying alive is worth more
than hitting harder. A board's wear goes with the 6.4th power of how hard it is
shaken, and faster spin means harder knocks.

**The all-in-one driver now cuts the motors above 2,600 rpm** (`top_rpm`). On
matches it had not seen, spinning clockwise at the full time step:

| 132 matches, 10 opponents | Wins |
|---|---|
| No cap | 77 |
| 2,600 rpm | 93 |
| 2,600 rpm, and aiming the recoil | 94 |

A 2,200 rpm cap, with recoil aiming, won 26 of 60, no better than no cap. None of
them beat DDT or the made-up wedge.

The cap makes up for a fragile robot. With every part on both robots 1.6 times as
strong, guac won 62 of 64 without it and 61 of 64 with it. With grip at 0.7 it won
47 of 64 without and 49 of 64 with. At the coarse step (1e-4) the gain does not
show, 39 against 40 of 48, so use the full step for this.

Against flat bars the driver used to wait for 2,800 rpm before going back in, which
the cap puts out of reach. It now waits for 2,400 (`bar_slow_rpm` 2,000): 66 of 84
against 60, which could be luck. The 132 matches above are from before that change.

**The cap depends on how well the driver sees.** Against the Viper lifter, on the same
fresh matches:

| Viper lifter | Capped | No cap |
|---|---|---|
| Exact positions, as on the match page | 39 of 41 | 30 of 41 |
| Through the simulated camera (`camera=1`) | 16 of 32 | 24 of 32 |

A longer camera run agrees, 248 against 322 of 400, and also found the cap worse against
the drum and the forked spinner by 5 or 6 points of 800 and 1,200, but better against
the flat bars. On exact positions the cap was never clearly worse, in 200 fresh matches
a side against each:

| Exact positions | Capped | No cap |
|---|---|---|
| Helix | 177 | 119 |
| Vertical spinner | 167 | 115 |
| Horizontal bar | 147 | 108 |
| Viper drum | 138 | 102 |
| Viper bar | 140 | 109 |
| Viper lifter | 186 | 156 |
| Rammer | 200 | 180 |
| Viper wedge | 200 | 194 |
| Drum | 173 | 172 |
| Forked spinner | 126 | 128 |

So the cap stays on for all of them, since the match page doesn't use the camera. A robot
driven from a camera should have `top_rpm=0` against a lifter. Why the camera turns it
round isn't known.

A 2,350 rpm cap is worse. Over 260 matches a side against each of the same ten, on exact
positions, it lost clearly to 2,600 against five of them and beat it clearly against none.

Wheels a quarter closer in, or with half the inertia, won none of 16 against DDT and
the made-up wedge, the same as today's.

**A hit throws guac the same way almost every time.** The teeth always come round from
one side, so in 91% of 173 hits it went back and to the left of its approach, about
150 degrees round, at some 4 m/s. Counter-clockwise it would be the right. `swing`
uses that: on the way in it goes round the opponent until there is open floor that
way. Alone it won 60 of 71 against 52, but it added nothing to the cap, so it is off.

**A weapon ring off the middle is worse.** `ring_z` moves it. 11.5 mm lower, level
with DDT's blade, it won 17 of 53, and 11.5 mm higher 15 of 53, against about 29. It
gets flipped more than twice as often.

Spinning the other way against the flat spinners made no clear difference: 12 of 33.

### Would a small neural network drive better?

No sign of it. A network with 194 weights saw 13 numbers (distance, spin, speeds, which
way the opponent faces, where the middle is) 0.12 s late, and moved the stick. It was
trained by evolution for 25 rounds of 120 short matches on today's guac and 18 more on
a quicker one, before the tyres were fixed. On the fixed sim with half the wheel
inertia, 75 matches each:

| Driver | Won |
|---|---|
| The rules in `brain/brain.c` | 52 |
| Network | 49 |
| Straight at the opponent | 43 |

It would need to know where the opponent is, so it could not run from the robot's own
sensors.

**Correcting the rules instead, with far more training, gave no clear gain either.** A
larger network adds to the rules' stick and brake
([sim3d/learn](../firmware/sim3d/learn/README.md)). Five versions trained for 1 to 4 hours
each on a Mac's GPU, up to 10 million tenths of a second of match. In the fast physics they
trained in, the four that were tested came out 1.7 to 3.8 points ahead. With the exact physics, new matches,
and grip and part strength varied, the best two were 1.3 ± 1.9 and 1.7 ± 2.0 points ahead
over 1,800 matches each, which luck could explain.

The rules here, in training and in every test, are the driver from before it cut the motors
above 2,600 rpm ("Slower spin wins more", above). The networks haven't been tried on top of
today's driver, and would need training again to correct it.

![Leads over the rules in both tests](ml-driver.png)

- **Test with the exact physics.** Other settings have changed order between the two as well.
- **More hours did not help.** night3 had a quarter of night4's training and did about as well.
- **Nobody beats the made-up wedge or DDT**: 5 wins in 600 for the networks, 2 in 300 for
  the rules. Practising on weaker versions of them did not carry over. Driving at them in
  car mode won 0 of 24.
- **Small tests mislead.** A lead of 3 points needs about 1,700 matches to see.

Guesses: contact hardness and bounce, tyre grip, wheel inertia, the opponent's
shape, and the damage limits. Weapon teeth pass through the floor and walls, where a
plain disc rides instead. The arena has a roof at 1.2 m.

### Driving the page with the Zorro

Plug the Zorro in by USB, pick USB Joystick (HID) on its screen, open the page in Chrome
and press SA. The page then reads it as the robot does: the switches go through the
firmware's own `rc_to_command()` and arming check, so SF has to go up and then down to
arm, SC picks stop, SPIN or DRIFT, holding SD gives 75% throttle, and SE down does the
tricks. SA starts a match and
puts things back in the dojo. SB (calibration and logs) does nothing there.

![The Zorro's channels in Settings](zorro-on-the-page.png)

Settings shows the channels live. The right stick is CH1 sideways and CH2 up and down,
and the left is CH4 sideways and CH3 up and down, as checked on the real one.

Safari and Firefox on a Mac read only six axes from it, going by their source code, so
SC isn't seen and the robot stays in DRIFT. SPIN never steers, there or on the robot.
Pressing a key takes over from the Zorro, and moving the Zorro takes over again.

**Keep the arc on top**, on by default, does the trimming whenever the left stick is
centred, and lines the heading up in car mode. The robot can't do that: it doesn't know
where the driver stands. Without it the heading starts anywhere, and with a pretend Zorro
the robot went up to 119 degrees off the stick; with it, 17 at most.

### Heading creep, and learning it from the trimming

A speed reading that is 0.1% out turns the heading by about 16 degrees a second at
2,700 rpm. The sim has that error on purpose, because the real calibration will have one.

Each time the driver trims the light back, that says how far it had crept. The firmware
divides that by how far the robot turned and cancels the creep from then on
(`learn_creep` in `control_loop.h`). A knock that throws the heading round counts for
little, and calibrating forgets it all. Simulated, with a driver who sees the light
0.25 s late and trims once it is 20 degrees out:

| | Time spent trimming, before | With learning | Heading error, before | With learning |
|---|---|---|---|---|
| Dojo, after the first 7 s | 32% | 4% | 11° | 6° |
| Matches against the vertical spinner | 26% | 14% | 12° | 10° |
| Matches against the drum, on its back 30% of the time | 27% | 15% | 11° | 8° |

Four to six runs a row, so take the match rows as a direction, not a size. It is on in the
firmware and on the page. `fights3d` leaves it off unless given `learn_creep=1`, so older
win counts still compare.

### Keeping the heading through knocks and flips

Creep is slow. The sudden jumps came from tilting: the firmware added up the spin about
the robot's own axis, which is only the heading while it lies flat. Rocked on its rim or
thrown over, it lands with the light somewhere else.

`estimation/attitude.c` now follows the tilt too, from the gyro's x and y (`follow_tilt`,
on in the simulator, off on the robot until its gyro is checked). It also takes the rocking out of the accelerometer readings, where it
looks like spin. On nine recorded runs of 20 to 25 s, creep taken out, checked every half
second:

| | Turned by more than 10° | By more than 30° |
|---|---|---|
| Spin only, as before | 62 of 411 | 38 |
| Following the tilt | 23 | 0 |
| The same, gyro x and y reading 3% low | 25 | 4 |
| The same, reading 5% high | 37 | 4 |

And in live matches, four each, with the driver above and creep learning on:

| Against | Heading error, before | After | Over 30° out, before | After | Spent trimming, before | After |
|---|---|---|---|---|---|---|
| Rammer | 9° | 9° | 1% | 0% | 15% | 14% |
| Vertical spinner | 10° | 9° | 3% | 1% | 14% | 11% |
| Wedge | 12° | 9° | 4% | 0% | 25% | 10% |
| Horizontal bar | 13° | 10° | 5% | 1% | 27% | 17% |
| Drum | 9° | 9° | 2% | 1% | 18% | 14% |

While it stays flat nothing changes: 5 of 267 checks were over 10° either way. Nothing
measures the tilt itself, so the firmware eases its idea of it back to level over about a
second. A coin spin that lasts longer than that can still turn the heading.

It doesn't change how often the auto driver wins, which trims for itself all the time: 83 of
112 matches with it and 82 without, against seven opponents (±8 points).

Not run on the robot. It trusts the gyro's x and y, so do the gyro check under "Rock
damping" in [calibration.md](calibration.md) first. With one of them the wrong way round
the heading is useless even on the flat. Then set `ROBOT_FOLLOW_TILT` to `true` in `main.c`.
`ignore_tilt=1` turns it off in `fights3d`.

### The dojo, and what the referee does about pins

![Gates and Pins, two of the dojo's four drills](dojo.png)

The dojo has no opponent, nothing breaks, and it has four drills against the clock:

| Drill | What to do |
|---|---|
| Gates | drive through the lit rings, in order, round the posts |
| Follow | stay in a moving ring for 10 s in all |
| Pins | knock down all six |
| Block | hit it until the hits add up to 150 J |

Drive into the white ring to start, and again for another go. R, Retry, B on a gamepad
or SA on the Zorro starts over, and 1 to 5 pick a drill. The page keeps the best time for
each. Free, the fifth button, has everything out and no clock. The things are in
`sim3d/foes/dojo.xml`, and `world3d_lay()` puts away what a drill does not use. A test
script steering straight at each goal took 14 s for Gates, 13 for Follow, 3 for Pins and 25
for Block. How much the things weigh, grip and bounce is a guess.

After 5 s of holding guac still, the opponent has to back off for 2 s, and neither
robot is counted out while held. If they are still stuck after 8 s, both go back to
their squares. Before this they went back after 5 s without a word, which looked like
the match had started again.

## Not in the model

The flat sim, which every result outside "In 3D" comes from, has nothing out of
plane, and a robot breaks after 150 J in it. In the 3D sim a worn part works
worse and then breaks, but its shape never changes. A wedge lifts us only as lost
grip for a moment. The opponents' weapon energies are typical figures, not
measurements of a real robot.

## Running it

```sh
cd firmware
cmake -B build-sim -S sim && cmake --build build-sim
build-sim/drive                            # drive the flat sim by hand

pip install mujoco                         # the 3D sim
cmake -B build-sim3d -S sim3d && cmake --build build-sim3d
build-sim3d/run3d check
build-sim3d/run3d hit 3500 1 40
build-sim3d/fights3d run 8 opponent=drum tactic=13
pip install trimesh fast-simplification    # packs the robot's CAD into the page
nix develop .#web --command sim3d/web/build.sh   # playable matches in build-web/
```

The flat-sim tables came from two tools, `strategy` and `tune`, that are gone now that
matches run in 3D. They are in git history up to 4d13a44.

On a device too slow for its fine physics steps, the page uses `step=1e-4 contact=5e-4`,
the settings most win counts here use, and draws fewer pixels.

`sim/pilot.c` lists the tactics, `sim/opponent.h` the opponents, and [opponents.md](opponents.md)
the ones modelled on real robots. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
