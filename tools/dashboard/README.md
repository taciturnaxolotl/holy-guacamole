# Guac dashboard

Single-file Web Serial console for the Holy Guacamole flight firmware. No
server, no dependencies: open `index.html` in Chrome or Edge and click
**Connect**, then pick the `Holy Guacamole Flight` port.

Four tabs:

- **Live**: state/mode, heading, spin, pack voltage (and per-cell), RC
  link age, uptime, fault chips, and a per-ESC panel (frames sent/dropped,
  telemetry frames/errors/age, RPM, temperature/voltage/current when the
  ESC reports extended telemetry).
- **Board health**: bottom-side board image with per-component markers,
  an IMU table (part, reported vs expected WHO_AM_I), and per-ESC detail
  (frames sent/dropped, telemetry count/errors/age, RPM, and AM32 extended
  telemetry temperature/voltage/current when the ESC reports it).
- **Calibration**: checks that the gyro reads the right way round. It asks for three
  moves by hand and says whether `ROBOT_FOLLOW_TILT` can be turned on.
- **Flight log**: downloads a saved log or the one still in memory, draws it,
  and saves it as `.guac` (for `logfit`) or CSV. **Open file** shows a saved
  `.guac` without the robot. Every chart has a hover crosshair and tooltip, and an
  event table lists arm/disarm/fault changes. See
  [docs/logging.md](../../docs/logging.md).

**BOOTSEL** reopens the port at 1200 baud to reboot into BOOTSEL for
flashing; the firmware ignores it while armed. Close any other program
holding the port first.

The page speaks the same ASCII protocol as `cat /dev/cu.usbmodem*`:
`STATUS`, `ESC`, `IMU`, `GYRO`, `CAL`, `LOGS`, `DUMP`, `HELP`. ESC lines are `ESC A|B init
sent drop tele err age rpm temp volt curr`. Log downloads are binary;
docs/logging.md has the format.
