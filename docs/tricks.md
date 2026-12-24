# Tricks

Two moves for showing off. **Neither has run on the real robot, and both are off by
default.** Matches in the 3D simulator showed no gain from using car mode in fights.
Every number here is from that simulator.

![Up on its rim, edge on, lying down again, and driving like a car](tricks.png)

| | What it does | In the simulator |
|---|---|---|
| **Coin spin** | brakes to 700 rpm, rocks itself over with its own wheels, and spins standing on the ring's rim. Later it lies down and spins up again | stood up in 96 of 100 tries |
| **Car mode** | stops, reverses one motor, and drives on both wheels to where the stick points | about 2.3 m/s, and 1.7 m in 1.0 s once stopped |

Stopping from full speed takes about 2.5 s before car mode can start. The weapon does
not spin in car mode.

It waits for the stick before it picks which end goes first. A motor can only be turned
round while it is stopped, so pulling the stick the other way makes it brake, turn both
motors round and back up in a straight line. That takes about 0.6 s, plus the time to pick
up speed again. In the simulator it went where the stick pointed, within 4 degrees, on all
96 legs of 24 back-and-forth runs: upright, upside down, with low grip and with soft tread.

When something blocks its wheels it shoves with 75% throttle, two seconds at a time. That
got it out of 68 of 120 pins against a wall or in a corner, up from 38: see "Pinned" in
[driving.md](driving.md). After a coin spin it waits until it lies flat before it stops.

The code is `firmware/src/app/tricks.c`, and the simulator runs the same file.

## Trying them in the simulator

On the match page, press <kbd>C</kbd> or **Coin spin**, and <kbd>V</kbd> or **Car mode**.
Pressing again ends it. Turn on **Practice** in Settings for an opponent that stands still.
Hold the stick during the coin spin to choose which way it slides: it goes about a metre.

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
3. **Car mode first**, weapon ring off, with small stick movements. If it spins on the
   spot, the motor did not reverse: the firmware should cut the motors within 0.1 s.
4. **Coin spin** after that.

Grip matters most for the coin. With tyre grip of 0.7 it stood up in 17 of 20 tries. With
every surface half as grippy, the ring's rim included, it managed only 3 of 20.

## How it stays safe

- The reversing command is not saved in the ESC, so unplugging the battery clears it.
- Disarming in car mode cuts the motors. Before it can spin up again, the motor is turned
  back.
- After car mode it spins up gently and checks that it is really turning. If not, it tries
  to turn the motor back twice more, then keeps the motors off until disarmed.
- If the controller restarts, it sends both ESCs their usual direction whenever it is
  disarmed and still.
