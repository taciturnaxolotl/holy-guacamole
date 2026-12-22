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
2. **Hold attack the whole time.** Cruise to attack is only 3,240 to 3,750 rpm
   and takes about a second.
3. **Close in with a light stick, about 40%, once up to speed.** It hits a bit
   harder than full stick and did best against a rammer. Full stick is twice as
   fast and costs about 10% of the spin, so use it to cross the arena or catch
   something parked.
4. **Steer against the slide.** The robot carries on after the stick moves. The
   simulated driver compares where it is going with where it wants to go, and
   steers by the difference.
5. **Don't bother retreating to spin up.** With grip control on, backing off
   after a hit was no better than keeping a light stick on.
6. **Don't wait for a patient opponent.** Holding the middle won 12% of fights
   against one that stays away.
7. **Don't trade head-on with a vertical spinner.** Every tactic lost to it in
   nearly every fight. The model is crude there, so take the warning, not the
   odds.

Attack held, 24 fights per row, grip control on:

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
build-sim/strategy 12 opponent=3 tactic=6 stick=0.3 margin=0
sim/web/build.sh                           # playable page in build-web/
```

`sim/pilot.c` lists the tactics. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
