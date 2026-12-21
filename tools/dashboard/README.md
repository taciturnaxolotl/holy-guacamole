# Guac dashboard

Single-file Web Serial console for the Holy Guacamole flight firmware. No
server, no dependencies: open `index.html` in Chrome or Edge and click
**Connect**, then pick the `Holy Guacamole Flight` port.

Three tabs:

- **Live**: state/mode, heading, spin, pack voltage (and per-cell), RC
  link age, uptime, fault chips, and a per-ESC panel (frames sent/dropped,
  telemetry frames/errors/age, RPM, temperature/voltage/current when the
  ESC reports extended telemetry).
- **Board health**: bottom-side board image with per-component markers,
  an IMU table (part, reported vs expected WHO_AM_I), and per-ESC detail
  (frames sent/dropped, telemetry count/errors/age, RPM, and AM32 extended
  telemetry temperature/voltage/current when the ESC reports it).
- **Flight log**: pulls the RAM recorder (`DUMP`) with a progress bar and
  draws heading, omega, motor RPM (A/B), battery, control tick gap,
  estimate age, and a fault/arm-state timeline; every chart has a hover
  crosshair and tooltip. An event table lists arm/disarm/fault changes.

**BOOTSEL** reopens the port at 1200 baud to reboot into BOOTSEL for
flashing; the firmware ignores it while armed. Close any other program
holding the port first.

The page speaks the same ASCII protocol as `cat /dev/cu.usbmodem*`:
`STATUS`, `ESC`, `DUMP`, `HELP`. Sample records are `S t rc_age est_age
batt_mv gap_us faults armed mode`; events are `EV t code arg`; ESC lines
are `ESC A|B init sent drop tele err age rpm temp volt curr`. Sample
records are `S t rc_age est_age batt_mv gap_us faults hdg_cdeg omega_crads
rpm_a rpm_b armed mode`.
