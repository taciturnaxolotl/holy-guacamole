# Driving the melty: what the simulator says

Simulated fights with the robot's own heading filter and drive control, the
v3.4h dimensions, an 8 ft arena and a simulated driver with 0.22 s reactions.
The robot has not spun yet, so the numbers are predictions. The guesses behind
them are marked in [firmware.md](firmware.md) section 5.

## Do this

1. **Spin up before going in.** From rest it takes about 2.5 s to pass
   3,000 rpm if the stick stays centred. With full stick from the start it
   never gets there: it levels off near 2,000 rpm at cruise and 2,500 at attack.
2. **Close in with a light stick, about 40%.** Hits carry about 60% more energy
   than with full stick (below). Above roughly 70% stick, spin falls away
   quickly.
3. **Hold attack; don't save it for the last moment.** Cruise to attack is only
   3,240 to 3,750 rpm, and takes about a second. Pressing it 0.8 m out gave
   weaker hits than holding it (12.0 against 13.8 J on a rammer).
4. **Don't wait for a patient opponent.** Holding the middle never won against
   one that stays away.
5. **After a big hit, expect to be thrown off the walls** at 500–1,500 rpm.
   In winning fights against a rammer with a light stick, this and being shoved
   took about half the time. No getaway tactic tried was clearly better than
   just keeping a light stick on.
6. **Don't trade head-on with a vertical spinner.** Every tactic lost to it in
   the model. The model is crude there, so take the warning, not the odds.

## Light stick against full stick

Attack held, 24 fights per row.

| Opponent | Stick | Energy per hit over 10 J | Speed at the hit | Hits over 20 J per minute | Time to 150 J total |
|---|---|---|---|---|---|
| Parked | 40% | 24.8 J | 3,420 rpm | 6.3 | 46 s |
| Parked | 100% | 15.5 J | 2,420 rpm | 0.9 | 52 s |
| Rammer | 40% | 21.5 J | 2,430 rpm | 4.1 | 57 s |
| Rammer | 100% | 13.8 J | 1,880 rpm | 0.2 | 31 s |

The last column is the case for full stick: against a rammer it lands more,
smaller hits, and wins sooner if damage simply adds up. If only hard hits break
parts, the light stick wins. Which is true depends on the opponent.

The energy advantage held when grip, tyre stiffness, wheel inertia, motor
resistance, wall bounce and the ESC limit were each changed. It shrank to 25%
or less with a 20 A ESC limit. At a grip of 0.6 the light stick struggled
against the rammer, finishing it in only 1 of 6 fights.

## Worth trying on the robot

**Raise the ESC current limit.** At 5 A per motor the limit, not the motor, sets
how fast the robot translates. Steady driving with attack held:

| Limit | 40% stick | Full stick | Battery current, full stick |
|---|---|---|---|
| 5 A | 0.29 m/s, 3,500 rpm | 0.45 m/s, 2,510 rpm | 4.3 A |
| 8 A | 0.40 m/s, 3,640 rpm | 0.62 m/s, 2,780 rpm | 6.0 A |
| 12 A | 0.45 m/s, 3,700 rpm | 0.80 m/s, 3,050 rpm | 7.8 A |

This assumes that the AM32 limit acts within a turn. If it averages over
several turns, the real robot already behaves more like the lower rows. Watch
motor and ESC temperature.

**Set the drive phase.** Expect the robot to slide about 40° toward the spin
direction at any speed. The trim stick hides it; `drift_phase = 0.70` removes
it. See [calibration.md](calibration.md).

**Battery.** Fights of up to two minutes averaged 160 mAh or less of the 380 mAh pack.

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
build-sim/strategy 12 opponent=3 tactic=6 stick=0.3 amps=12
sim/web/build.sh                           # playable page in build-web/
```

`sim/pilot.c` lists the tactics. To drive the fight from other code, fill in a
`pilot_out_t` and call `match_step()`.
