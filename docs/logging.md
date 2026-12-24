# Flight logs

The robot records every run in memory and saves it to flash once it is disarmed
and has stopped. Logs show what happened in a fight, and tune the simulator to
the real robot.

Checked on simulated runs, simulated flash and a simulated USB port. Not yet
tried on the robot.

## Choosing the rate

The SB switch picks the rate at any time, even while spinning:

| SB | Rate | Memory holds | Use it for |
|---|---|---|---|
| Down | 50 a second | 3.4 minutes | Fights |
| Middle | 1,000 a second while armed, 50 otherwise | about 10 s armed | Tests and tuning |
| Up | 50 a second, and [calibration](calibration.md) in SPIN | | Calibrating |

When memory is full the oldest samples go first. Check with the `chanmon` image
that SB is on channel 7 and reads below 640, about 992 and above 1360.

## Saving

A log runs from 2 s before arming until the robot stops. After you disarm:

1. Let it spin down. Saving starts 0.3 s after it stops.
2. **Wait for groups of five quick blinks.** Expect about 2 s. Then it is safe to
   cut the power.

- Cutting the power first loses that log, but never an older one.
- Arming during a save cancels it. The run stays in memory and is saved with the
  next one.
- Runs armed for less than 2 s are not saved.
- If the IMU has failed, the robot can't tell that it has stopped. Saving starts
  10 s after disarming.
- The three newest logs are kept. The fourth slot is erased ready for the next
  one, which takes about 6 s after each save. Arming during that is fine.

Writing flash stops both processor cores for a moment, so nothing is written
while the robot is armed or moving.

## Downloading

Open `tools/dashboard/index.html` in Chrome or Edge, connect, and go to
**Flight log**. Pick a log and press **Download**, then **Save .guac**. USB power
is enough, so the battery can be out. **Save CSV** is for spreadsheets, and
**Open file** shows a saved log without the robot.

![The dashboard showing a simulated test log](log-dashboard.png)

## First logging session

Do this in a closed box that can hold the robot. Take the safety steps you would
for a fight. Three logs, which is as many as the robot keeps.

**Before:** weigh the robot, charge the battery, and film from straight above if
you can. The robot can't measure how fast it travels, and the video can.

For every log: SB in the middle, SC in DRIFT, sticks centred. Set the robot down
and leave it still for 3 s. Arm, do the run, disarm, let it coast to a stop
without touching anything, and wait for the five blinks.

| Log | Run (keep it under 9 s) | What it gives |
|---|---|---|
| 1 | 4 s with the sticks centred | Grip, motor strength, wheel weight, battery sag, drag |
| 2 | SD held from the start: 3 s to spin up, then a short full push right, up, left and down | Motor delay and slide angle |
| 3 | As log 2, without SD | The same at normal speed |

Look at log 1 on the dashboard before going on. The spin, both motor speeds and
the "towards the middle" acceleration should rise together. If that acceleration
goes negative, an IMU axis is mapped wrong: stop there, because heading won't
work either. Skip log 3 if anything sounded or looked wrong.

Hitting a wall is fine for the tuning. It skips 0.4 s after each hit.

## Tuning the simulator

From `firmware/`, in the Nix shell:

```bash
cmake -B build-sim -S sim && cmake --build build-sim
./build-sim/logfit --mass 0.452 guac-log-1.guac guac-log-2.guac guac-log-3.guac
```

It replays the logged throttles through the simulated robot and adjusts these
until the wheel speeds, spin, battery voltage and inner accelerometer match:

- tyre grip and stiffness
- motor speed constant, resistance and no-load current
- wheel inertia, battery resistance and ESC delay
- rolling and air drag

It prints the lines to paste into `plant_params_default()`, and the
`drift_phase` that should cancel the slide. A value that the logs can't pin down
is marked "not measured" and stays near the old guess. `--csv FILE` writes the
logged and fitted curves.

![Log, simulator before tuning and simulator after tuning](log-fit.png)

On a simulated robot with every value changed, one test log gave back grip, motor
and battery values within 2%, drag and ESC delay within 5%, and tyre stiffness
within 8%. **Expect worse from the real robot:** there the simulator itself is
only roughly right, and the printed +/- does not cover that. How well the curves
match is the better guide.

- **Mass and inertia are not fitted.** Grip comes out in proportion to the
  inertia, so an inertia that is 10% off makes the grip 10% off.
- **Fight logs give less.** 50 a second is too slow to see the motors pulse
  within a turn, so driving is skipped and motor delay is not measured. Spinning
  up and coasting still count.
- **The accelerometer's own delay is a guess** (0.6 ms), and the fit can't fully
  separate it from the motor delay. Check the slide angle against the video.

To try it without a robot: `logfit --simulate test.guac`, then `logfit test.guac`.

## Format

A `.guac` file is a 16-byte header (`GUAC`, version 2, sample size 40, number of
events, number of samples), the events (8 bytes: ms, code, argument) and the
samples. `firmware/src/safety/log_record.h` defines a sample.

Over USB, `BBEGIN n` sends the header and events of saved log n (1 is the newest,
0 is memory), `BREAD start count` sends up to 128 samples, and `BEND` ends.
Recording is held in between. Each answer ends in a CRC-32. `LOGS` lists the
saved logs and `DUMP` prints memory as text.

In flash, logs take 0x6A000 to 0x1FE000: four slots of 101 sectors, each with the
header and events in its first sector, written last. The build fails if the
firmware ever grows into them.
