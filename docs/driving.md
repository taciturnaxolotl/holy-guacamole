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
   "Attack patterns".
5. **Steer against the slide.** The robot carries on after the stick moves. The
   simulated driver compares where it is going with where it wants to go, and
   steers by the difference.
6. **Don't bother retreating to spin up.** With grip control on, backing off
   after a hit was no better than keeping a light stick on.
7. **Don't wait for a patient opponent.** Holding the middle won 12% of fights
   against one that stays away.

## Does attack mode make sense?

The speed does, the button doesn't. Nothing tried was better with attack
released. Full stick, 16 fights per opponent and speed:

| Spin throttle | Speed at full stick | Spin while moving | Hits over 20 J per minute, rammer / parked |
|---|---|---|---|
| 40% | 1.50 m/s | 2,010 rpm | 0 / 0 |
| 50% | 1.43 m/s | 2,240 rpm | 0 / 0.3 |
| 65% (cruise) | 1.09 m/s | 2,930 rpm | 3.4 / 9.2 |
| **75% (attack)** | 0.93 m/s | 3,320 rpm | 6.2 / 14.5 |
| 85% | 0.77 m/s | 3,630 rpm | 5.9 / 12.1 |
| 100% | about 0.6 m/s | about 4,000 rpm | 5.5 / 11.3 |

Slower spin does move faster, but saving attack for the strike does not pay: it
takes about a second to spin up and the last half metre takes less. Lowering the
throttle automatically with the stick was worse for the same reason. Going above
75% hits harder and less often, for no gain.

So make 75% the normal speed. The button could then select something slower for
testing.

## Attack patterns

A melty can move any way without turning. First pass from full spin, attack held
and a light stick, 80 starts with varied positions, opponent speeds and reaction
times, against a vertical spinner that only cuts at its front:

| Pattern | Its weapon hit us | We landed over 20 J |
|---|---|---|
| Straight in | 100% | 90% |
| Zigzag | 98% | 91% |
| Flank: circle to its side, then in | 90% | 85% |
| Spiral: circle while closing | 56% | 83% |
| **Sidestep: wait, slip aside, hit as it passes** | **28%** | 91% |

This lasts one pass. After the first hit the robot is slow, and the opponent is
back before it has spun up. Over whole fights no pattern beat going straight in
by more than the noise, and the vertical spinner still won most of them: every
fight or nearly so from rest, and 70 to 95% when the melty started spun up.
Waiting to sidestep does nothing against an opponent that also waits.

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
| Parked | 40% | 28.8 J | 11.2 | 27 s |
| Parked | 100% | 26.8 J | 14.4 | 22 s |
| Waits | 40% | 23.4 J | 7.3 | 28 s |
| Waits | 100% | 19.6 J | 6.3 | 28 s |
| Rammer | 40% | 22.0 J | 10.3 | 21 s |
| Rammer | 100% | 18.5 J | 7.1 | 26 s |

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
| Rammer | 53 s | 21 s |
| Waits | 46 s | 28 s |
| Parked | 35 s | 27 s |

The gain comes from more hits; the average hit is slightly weaker against
moving opponents. It still helped with different tyre stiffness, wheel inertia,
motor resistance, wall bounce, reaction time and a 10% error in `omega_free`.
It did not help on a slippery floor (grip 0.6), where it was worse against a
patient opponent.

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

## Not in the model

Anything out of plane: lifting, flipping, riding up a wedge. Damage limits are
150 J each way, picked for comparing tactics. The opponents are simple.

## Running it

```sh
cd firmware
cmake -B build-sim -S sim && cmake --build build-sim
build-sim/strategy 24                      # all tactics, all opponents
build-sim/strategy 12 opponent=1 tactic=12 head_start=3
sim/web/build.sh                           # playable page in build-web/
```

`sim/pilot.c` lists the tactics. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
