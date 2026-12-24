# Tricks

Three moves for showing off. **None has run on the real robot, and all are off by
default.** Matches in the 3D simulator showed no gain from using car mode in fights.
Every number here is from that simulator.

![Up on its rim, edge on, lying down again, and driving like a car](tricks.png)

| | What it does | In the simulator |
|---|---|---|
| **Coin spin** | brakes to 700 rpm, rocks itself over with its own wheels, and spins standing on the ring's rim. When it falls it gets up again | up about half of the time |
| **Hop** | steers hard for 30 ms, feeds the rocking with its own wheels for 0.27 s, then damps it | about 3 cm up, landing flat 96 times out of 96 |
| **Car mode** | stops, reverses one motor, and drives on both wheels to where the stick points | about 2.3 m/s, and 1.7 m in 1.0 s once stopped |

Stopping from full speed takes about 2.5 s before car mode can start. The weapon does
not spin in car mode.

It waits for the stick before it picks which end goes first. A motor can only be turned
round while it is stopped, so pulling the stick the other way makes it brake, turn both
motors round and back up in a straight line. That takes about 0.5 s, plus the time to pick
up speed again. In the simulator it went where the stick pointed, within 4 degrees, on all
96 legs of 24 back-and-forth runs: upright, upside down, with low grip and with soft tread.

When something blocks its wheels it shoves with 75% throttle, two seconds at a time. That
got it out of 68 of 120 pins against a wall or in a corner, up from 38: see "Pinned" in
[driving.md](driving.md).

It can go straight from the coin spin to car mode. Up on the rim the wheels turn about the
same upright axle as the robot, so speeding one up and braking the other pushes back on the
spin and then rocks it off its edge. In 24 simulated switches it was driving after 1.1 s on
average and 3.6 s at worst, without spinning up in between. Before, it spun up to 1,500 rpm
first, or was still on its edge when it tried to drive.

Not spinning, it tells which way up it is from gravity: the up-and-down accelerometer reads
2 g less on its back than it did at power-up.

The code is `firmware/src/app/tricks.c`, and the simulator runs the same file.

## The hop

It needs 2,600 rpm: slower than that it does nothing. It keeps its spin, and moves 6 to
21 cm while it does it, further with the stick held. Hops one after another, 1 to 2 s
apart, with and without walls, went 2 to 6 cm up. On its back and with 0.7 of the grip it
landed flat as well, 8 of 8 each. It has not been tried next to another robot or with the
real tread.

## Trying them in the simulator

On the match page, press <kbd>Space</kbd> or **Hop**, <kbd>C</kbd> or **Coin spin**, and
<kbd>V</kbd> or **Car mode**. Pressing again ends the last two. Turn on **Practice** in Settings for an opponent that stands still.

## How well the coin stands

Up on the rim the wheels are clear of the floor and turn about the vertical, so nothing
can push or tip the robot: it rolls along like a leaning top until it slows down or meets a
wall. So the firmware tips it up on the spot, and tries again whenever it falls. Start it
near the middle.

In the arena, over the 25 s after pressing the button, 12 tries each:

| | Up, before | Up, now | Longest stand, now (average) |
|---|---|---|---|
| No stick | 21% | 54% | 10.4 s |
| Stick held | 7% | 49% | 7.2 s |
| Stick wandering | 26% | 50% | 9.0 s |

Before, 15 of those 36 tries never stood up at all. Now every one did. An older figure
here, 96 of 100, came from a floor without walls. Twisting it upright with the wheels was
tried and made it fall more.

The driver keeps the heading light on the far side, whichever way up the robot is, and car
mode then goes where the stick points. Nothing trims it on the real robot after a coin spin
or a hit except the driver. The match page has no trim stick on a phone, so there it lines
the heading up by itself when car mode starts.

## Turning them on

Set `ROBOT_TRICKS` to `true` in `firmware/src/main.c`. Then, with SF up:

| SC | |
|---|---|
| STOP | motors off, as always |
| SPIN | coin spin |
| DRIFT | car mode |

With SF down, flick SC from DRIFT to SPIN and back within 0.4 s to hop. STOP never does
anything but stop.

SF down goes back to normal. SF has to be seen down after arming before a trick will
start. SF is assumed to be on channel 6, from the notes in `sim/zorro_detect.c`: check
it with `chanmon`. SB must not be up, because that is calibration.

## Before the first try

Use a closed test box. The coin spin threw the robot up to 0.42 m high in the simulator.

1. **Signs.** Do steps 1 and 2 of "Rock damping" in [calibration.md](calibration.md). The
   coin spin pushes with the same wheels and gyro axes. Also turn the robot
   counter-clockwise by hand, seen from above: `imu_gyro_z()` must be positive.
2. **Telemetry.** Both motors have to report their speed. A stopped one reads about
   131 rpm. Car mode won't start without it, because AM32 only takes the reversing command
   while the motor is stopped.
3. **Power up the right way up**, lying still for a second before arming. That is when it
   learns what the right way up reads like. The check only runs in car mode.
4. **Car mode first**, weapon ring off, with small stick movements. If it spins on the
   spot, the motor did not reverse: the firmware should cut the motors within 0.1 s.
5. **Hop** next, with the lid on.
6. **Coin spin** after that, and then switching from it to car mode.

Grip matters most for the coin. With every surface at 0.7 of the grip it was up 43% of the
time. At half the grip it stood up in only 1 of 12 tries.

## How it stays safe

- The reversing command is not saved in the ESC, so unplugging the battery clears it.
- Disarming in car mode cuts the motors. Before it can spin up again, the motor is turned
  back.
- After car mode it spins up gently and checks that it is really turning. If not, it tries
  to turn the motor back twice more, then keeps the motors off until disarmed. While
  something holds it still it keeps trying instead.
- If the controller restarts, it sends both ESCs their usual direction whenever it is
  disarmed and still.
