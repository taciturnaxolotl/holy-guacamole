# Calibrating heading from the LED

The robot measures spin speed from its accelerometers. A 0.1% speed error at
2750 rpm turns the heading by about 16° every second, so each robot needs its
own correction. The heading LED shows the error directly: if the dot stands
still, the measured speed is right.

Simulated only so far. Do the first run in a closed arena or test box.

## Controls

| Control | Normal | Calibrating (SB up and SC in SPIN, armed) |
|---|---|---|
| Left stick X | turns the heading reference | trims measured speed |
| Right stick Y | drive | raises or lowers throttle, 15–75%, starts at 25% |
| Attack button | attack speed | saves a point |

SB is assumed to be on channel 7, from the notes in `sim/zorro_detect.c`. Check
with the `chanmon` image that SB up reads above 1360 there, and that it rests
below that. The middle position only changes the [log rate](logging.md). Calibration has to be selected before arming:
SB moved up while armed does nothing, and after leaving SPIN you have to disarm to
calibrate again.

## Which way it spins

The robot spins **clockwise seen from above**, the way `cad/parts/ring` is drawn:
each tooth's steep face leads. Fit the ring as in the CAD, and set the direction
of both motors in the AM32 configurator so that they turn the robot that way.
Check on the first slow spin, weapon off.

To spin it the other way, turn the ring over, reverse both motors and set
`ROBOT_SPIN` in `firmware/src/main.c` to `SPIN_CCW`. All three have to agree. If
the firmware is the odd one out, it takes the robot to be upside down when it is
not: the trim stick moves the light the wrong way and the steering is mirrored.

## Procedure

1. Set the robot down still for a second after power-up, so the sensor offsets
   lock. Put SC in SPIN and SB up, then arm.
2. Let the speed settle, then trim until the dot stops moving. If the dot
   creeps the same way the robot spins, push left stick X right. If it creeps
   against the spin, push left. Small pushes are very fine adjustments.
3. Let go of the stick and press attack. The robot averages for half a second.
   One long gap in the dot means saved. Two short gaps mean rejected: too
   slow (under about 760 rpm), speed still changing, a sensor reading that is
   more than 30–40% off, or sensor offsets not locked. For the last one, disarm
   and let the robot sit still for a second.
4. Raise the throttle and repeat. Up to 8 points are kept. Aim for five or six
   up to your fastest speed. Saving again near a speed (within 8%) replaces it.
5. Disarm and let it stop. The points are written to flash once it is still.
   Give it two seconds before pulling the battery.

Over USB, `CAL` lists the points and shows `unsaved=0` once they are in flash.
`CALCLEAR` forgets them. Recalibrate after replacing or moving the board.

## Pointing the light forward

![Where the light shows before and after, and the trim curve](driver-controls.png)

The light shows where stick up drives. Trim it to the far side of the arena, spin, and
nudge the stick up: the robot should go towards the light. A third of a turn or more
off means that the LED angle, the motors or a stick channel is wrong, so don't trim it away.

## Drive timing

The motors answer late, so the robot slides to one side of where it is told to
go, and more so at higher speed. `esc_tau_s` in `app_config_default()` is that
delay, and the firmware leads the command by `atan(omega * esc_tau_s)` plus half
a control period. **The 3 ms default is a guess taken from the simulator.**

After calibrating, drive straight at two speeds:

- Slides toward the spin direction, worse when faster: raise `esc_tau_s`.
- Slides against the spin direction, worse when faster: lower it.
- Same angle at every speed: use the heading trim, or `drift_phase` to keep it.

The simulator expects the last one: a slide of about 40° toward the spin
direction at any speed, which `drift_phase = 0.70` removes.

## Rock damping

`rock_damp` steadies the robot by driving the wheels against each other
([driving.md](driving.md), "Reaction wheels"). The wrong way round it throws the robot
over, so check the signs first:

1. **Motors.** Throttle A must drive the wheel on the robot's -x side and B the one on
   +x, with the switch end pointing away from you and the top up: A left, B right. Use
   `motortest`, weapon off.
2. **Gyro.** The [dashboard](../tools/dashboard/README.md)'s Calibration tab checks this
   one. Lift the switch end by hand: x must go positive. Then lower the right-hand wheel:
   y must go positive. Do it before setting `ROBOT_FOLLOW_TILT` in `main.c`, too: the
   heading then uses it.
3. Spin up with `rock_damp` at 0.002, weapon off and behind a screen, and film it from the
   side while you nudge the stick. The rocking should die sooner than with it off. Then go
   to 0.005, and lower `steer_flat_rpm` from 4000 to 3000.
