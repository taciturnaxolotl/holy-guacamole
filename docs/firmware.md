# Holy Guacamole: Firmware & Simulator (running doc)

**Document type:** Running engineering doc for the *as-built* firmware and the
SITL digital twin. Updated as code lands.
**Scope:** What is actually implemented in `firmware/`, how to build/test it,
and the simulator fidelity model. For hardware see `spec.md` (carrier PCB) and
`braindump.md` (design research / rationale).

> `spec.md` is the Rev B 2.2 system and carrier-PCB spec (chassis v3.4h, rev 2
> carrier). Section 9 below tracks which rev 2 changes the code has absorbed.
> `braindump.md` is the design/research record and describes *intended* designs
> (some ahead of the code). This doc tracks *what the code does today* and the
> numbers the twin is anchored to.

---

## 0. System layout (one MCU + the ELRS link)

```
                          RF (2.4 GHz ELRS)
   pilot's radio  )))  ------------------------->  ELRS receiver
                                                      |  CRSF @ 420000, full duplex
                                                      |  ELRS TX -> XIAO D7/RX (GPIO1)
                                                      |  ELRS RX -> XIAO D6/TX (GPIO0)
                                                      v
                                              [ RP2350  (XIAO RP2350) ]
                                               main flight controller
                                                - estimation + control + safety
                                                - DSHOT to ESCs
                                                - TinySLED heading/status LED
```

| Unit | Board | Job | Wiring |
|---|---|---|---|
| Flight controller | Seeed XIAO RP2350 (`firmware/`) | EKF + drift control + safety + DSHOT + LED | Pins in `firmware/include/hw_pins.h`, matching the `spec.md` pin table |
| RC receiver | ELRS RX | Pilot control link via CRSF | uart0 @ 420000 |

### Configuring / flashing the ELRS receiver

Because the ELRS RX sits on the RP2350's UART, the RP2350 is where a Betaflight
"serial passthrough" bridge would have to live if you wanted to flash over the
wire. **You don't need that.** Use the receiver's built-in WiFi instead:

1. Power the receiver and leave it ~60 s with no bound TX active.
2. It self-hosts an access point (`ExpressLRS RX`).
3. Connect and browse to `10.0.0.1`.
4. The web UI covers binding phrase, packet rate, TX power, telemetry ratio,
   **and** OTA firmware updates.

That covers every setting a meltybrain build touches. If WiFi is not an
option, the `passthrough` bench tool (section 2.1) bridges the receiver to
the ExpressLRS Configurator over USB.

---

## 1. Status snapshot

| Area | State |
|---|---|
| Math (`linalg`) | implemented, unit-tested |
| Estimation (`ekf`, `meas_model`, `imu_geom`, `imu_convert`) | implemented, tested; **reduced 3-state filter** (see §4) |
| `accel_cal` | **wired** into the shared SI path (`heading_ekf_step` → `accel_cal_apply`, outer H3LIS channels); unit-tested + validated end-to-end. No-op until a table is loaded |
| Calibration (`bias_cal`, `spin_cal`, `cal_store`) | implemented, tested; zero offsets while disarmed, spin speed from the heading LED, saved to flash ([calibration.md](calibration.md)) |
| Control (`pid`, `drift`) | implemented; sinusoidal + square modulation |
| Safety (`watchdog`, `rc_health`, `battery`) | implemented; dual-core spinlock watchdog |
| App glue (`control_loop`) | implemented; shared by firmware and sim |
| SITL sim | **hand-rolled plant (Box2D dropped), realistic IMU, scenario harness**, see §7 |
| Drivers (`imu_spi`, `dshot`, `crsf`, `latch`) | implemented; `imu_spi` and `latch` are also tested on the host against a fake SDK |
| Heading/status LED (`head_led`) | implemented; PIO one-shot pulses, strobe + status codes (see section 3.1). Not yet bench-verified |
| Rev 2 hardware match | IMU angles and per-chip axes done; the sim uses the v3.4h numbers (section 5) |

---

## 2. Build & test quickref

All commands run inside the Nix dev shell.

```bash
# Firmware (Seeed XIAO RP2350; the board is the CMake default)
nix develop --command bash -c \
  'cmake -B build -DPICO_BOARD=seeed_xiao_rp2350 && cmake --build build -j'

# Unit tests (host)
nix develop --command bash -c \
  'cmake -B build-tests -S tests && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure'

# Interactive SITL sim (raylib window)
nix develop --command bash -c \
  'cmake -B build-sim -S sim && cmake --build build-sim'
```

Run these from `firmware/`. A build directory configured before the board
switch still caches `PICO_BOARD=pico2`; delete it or pass the flag.

### 2.1 Bench tools

Standalone images for bring-up. Each is its own CMake project under
`firmware/`, never runs the flight loop, and is flashed with
`picotool load -x <uf2>`. Reflash `build/holy_guacamole.uf2` when done.

| Tool | Purpose |
|---|---|
| `chanmon` | Prints all 16 CRSF channels live over USB CDC, to verify the `rc_map.h` channel map |
| `motortest` | Spins each ESC over DSHOT at a capped throttle from keyboard commands on USB CDC, with a dead-man timeout. Remove the weapon first |
| `passthrough` | Betaflight-style serial passthrough so the ExpressLRS Configurator can flash/configure the receiver (see `passthrough/README.md`) |

```bash
nix develop --command bash -c \
  'cmake -B chanmon/build -S chanmon && cmake --build chanmon/build -j'
nix develop --command bash -c \
  'cmake -B motortest/build -S motortest && cmake --build motortest/build -j'
nix develop --command bash -c \
  'cmake -B passthrough/build -S passthrough && cmake --build passthrough/build -j'
```

Tests live in `firmware/tests/`, one `test_*.c` per module, plus
`test_scenarios` (closed-loop digital-twin scenarios) and `test_speed_sweep`
(heading tracking against RPM). All build with the host compiler under `-Wall -Wextra -Werror`.

---

## 3. Repo / module map

```
firmware/src/
  main.c                 app entry, dual-core bringup, arming logic
  app/control_loop.{c,h} HW-free per-tick control logic shared by firmware AND sim:
                         app_control_tick (pid + drift)
  app/rc_command.{c,h}   pure CRSF channel -> command mapping
  app/tricks.{c,h}       coin spin and car mode, off by default (see tricks.md)
  estimation/
    ekf.{c,h}            reduced 3-state EKF (theta, omega, alpha)
    heading_ekf.{c,h}    one estimator tick on an SI vector (firmware AND sim)
    attitude.{c,h}       keeps the heading through tilting and flips, from the gyro's x and y
    meas_model.{c,h}     7-row measurement model + saturation flags
    imu_geom.{c,h}       sensor positions + shared physical constants
    imu_convert.{c,h}    raw counts -> SI
    accel_cal.{c,h}      accel correction tables, one per chip
    bias_cal.{c,h}       zero offsets, measured while disarmed and still
    spin_cal.{c,h}       spin-speed calibration from the heading LED (calibration.md)
    cal_store.{c,h}      keeps that calibration in flash; cal_image.h is its format
  control/
    drift.{c,h}          sinusoidal/square thrust modulation (drift_mod_t)
    pid.{c,h}            RPM PID
  safety/
    watchdog.{c,h}       dual-core spinlock watchdog
    rc_health.{c,h}      link-alive tracking
    battery.{c,h}        VBAT EMA; battery_monitor.h has the warn/halt decisions
    arming.h             arm switch interlock
    motor_fault.h        latch for dropped ESC commands
    log_record.h         one flight-log sample and its units
    fault_log.{c,h}      RAM flight recorder: samples, events, sessions
    log_store.{c,h}      saves finished sessions to flash (see logging.md)
    log_flash.{c,h}      the flash writes behind it
    usb_log.{c,h}        single-owner TinyUSB port: STATUS / log download
  imu/    imu_spi, latch     SPI + SN74HC595 chip-select latch
  dshot/  dshot + PIO        bidir DSHOT600
  crsf/   crsf               ELRS RC input
  led/    head_led + PIO     TinySLED heading strobe + status codes
          head_led_sched     pure blink/strobe schedule
  usb/    USB descriptors and TinyUSB config (passthrough shares the config)
  math/   linalg, angle.h, crc32.h

firmware/sim/
  plant.{c,h}            physics plant (rigid disc, arena)
  imu_synth.{c,h}        truth-state -> noisy/saturated measurement vector
  logfit.c, log_fit.{c,h}  tunes the plant from flight logs (see logging.md)
  log_sim.{c,h}          simulated logging session; log_file.{c,h} reads files
  robot_sim.{c,h}        headless pure-angular kinematic sim
  match.{c,h}            a whole fight: plant, opponent and simulated driver
  opponent.{c,h}         the opponent's body, weapon and tactics
  pilot.{c,h}            the simulated driver
  camera.{c,h}           what an overhead camera would see
  drive.c                interactive raylib test-drive harness
  zorro_input.{c,h}      RadioMaster Zorro stick input for drive (raw HID on macOS)
  pad_test.c             gamepad test harness (raw axes and buttons)
  zorro_mapper.c         visual Zorro axis/button mapper (macOS only)
  zorro_detect.c         terminal Zorro HID detector (macOS only)

firmware/brain/
  brain.{c,h}            all-in-one fighting driver (plain C, no dependencies)

firmware/sim3d/          MuJoCo simulator, needs `pip install mujoco` (section 7.1)
  world3d.{c,h}          the robot and arena in 3D, on the firmware's control code
  run3d.c                single experiments: hits, flips, driving upside down
  match3d.{c,h}          whole matches; fights3d.c runs them from the command line
  foes/                  opponent models (opponents.md)
  web/                   the match page; build.sh makes it

firmware/tests/          one test_*.c per module
  test_scenarios.c       closed-loop scenarios (section 7.6)
  fake_pico/, fake_usb/  stand-ins for the Pico SDK and TinyUSB

firmware/chanmon/ motortest/ passthrough/   bench tools (section 2.1)
```

**Key architectural rule:** the estimator + controller live in
`app/control_loop.c` and are called *identically* by the firmware (`main.c`,
split across two cores) and the sim. The sim never reimplements control logic;
it only supplies sensor readings and consumes motor throttles. This is what
makes the twin meaningful.

### 3.1 Heading and status LED (`led/head_led`)

The two TinySLEDs hang off `PIN_HEAD_LED` (XIAO D1/GPIO27) through the AO3402
`Q1`. Firmware never drives the pin directly: `head_led.pio` runs on `pio1`
and turns each FIFO word (`on << 16 | delay`, 10 us ticks) into one pulse.
After every pulse the state machine holds the pin low for three times the
on-time before it pulls the next word, so the hardware caps duty at 25% and
any single pulse at about 655 ms (16-bit counter). If either core hangs the
FIFO drains and the LED stays dark; `R17` keeps the gate low before init.

- **Spinning** (fresh estimate, `|omega| > 10 rad/s`): one 400 us strobe
  per revolution, centred on the reference heading. Core 1 extrapolates the
  heading and queues the strobe with a PIO delay up to 2 ms ahead, so jitter
  in the 0.5 ms control loop does not smear the dot.
- **Stationary**: the spec's status codes, picked in `main.c`
  (`led_status`, highest priority first):

| Status | Condition | Pattern |
|---|---|---|
| IMU fault | `sensor_primary.init()` failed (arming is locked out) | 400 ms on every 2 s (matches the spec; the old 1 s on / 1 s off broke the 25% duty cap) |
| RC failsafe | link timed out or `rc_health` stale after a good frame | 3 x 50 ms, 200 ms apart, every 1.5 s |
| No link | no valid CRSF frame since boot | 50 ms every 2 s |
| Low battery | `battery_low()` | 40 ms at 5 Hz |
| Log saved | the flight log reached flash; shown for 4.5 s | 5 x 50 ms, 200 ms apart, every 1.5 s |
| Armed | `is_safe_to_arm()` true | 2 x 50 ms, 200 ms apart, at 1 Hz |
| Disarmed | link up, arm switch off | 50 ms at 1 Hz |

Other modules can override with `head_led_set_status()`; the main loop sets
it every iteration. On USB power with no pack, `battery_low()` is true, so
an idle linked board shows the low-battery code.

---

### 3.2 Battery voltage on the radio

While the robot spins, the LED only shows heading. So the firmware also sends the
pack voltage to the radio five times a second, as CRSF battery telemetry. To have
an EdgeTX radio such as the Zorro call it out:

1. In the ExpressLRS menu, check that the telemetry ratio is not Off.
2. With the robot on, Telemetry page: discover sensors. `RxBt` should appear. `Curr`,
   `Capa` and `Bat%` read 0, because the robot doesn't measure them.
3. Logical switches: `a<x`, `RxBt`, 11.2 V.
4. Special functions: on that switch, play a low-battery track, repeated.

11.2 V is where the robot's own low-battery warning starts (3.75 V a cell). It stops
the motors after 1.5 s under 10.8 V.

---

## 4. Estimation: as-built vs aspirational

**As-built (code today):** a reduced EKF with state `x = [theta, omega, alpha]`
(`meas_model.h`). Heading is dead-reckoned from `omega`; it is *not* directly
observable from body-frame accelerometers in steady spin (the fundamental
meltybrain observability limit). Measurement is a fixed 7-row set:

```
per IMU:  a_radial = omega^2 * r      (centripetal, outward +)
          a_tangential = alpha * r    (Euler term)
IMU-A only: gyro_z = omega
```

**Aspirational (braindump §11.3):** a 7-state angular-momentum filter
`[H_z, theta, omega, alpha, jerk, cor_x, cor_y]` with CoR estimation, jerk
augmentation, and eRPM fusion. Not yet implemented. Tracked as future work; the
twin is being built so the jump from 3-state to 7-state can be validated
against ground truth.

---

## 5. Anchored physical parameters (single source of truth)

Real numbers for this build. The sim `plant_params_t` defaults derive from
this table; change here and in the struct together.

| Parameter | Value | Source |
|---|---|---|
| Mass | 0.454 kg | 1 lb limit; CAD is about 452 g |
| Ring radius | 0.078 m | v3.4h CAD: smooth body contact |
| Weapon-tip radius | 0.090 m | v3.4h CAD, Ø180 over the two teeth |
| Moment of inertia | 1.39e-3 kg·m² | CAD; the 126 g ring dominates |
| Wheel centre `r_w` | 0.05745 m | v3.4h CAD |
| Wheel | Ø42 × 12 mm | chassis rpm = 0.366 × motor rpm without slip |
| Wheel + rotor inertia | 5.7e-6 kg·m² | **estimate** from part masses; the wheel is 2.7e-6 of it by the CAD |
| Motor | 1100 KV | datasheet |
| Motor + ESC resistance | 0.20 Ω | **guess**; no maker publishes it |
| No-load current | 0.6 A | **guess** |
| ESC limit | 5 A per motor, battery side, averaged over 50 ms | `spec.md` (4–5 A); averaging from AM32's source |
| ESC lag | 1 ms | **guess**, DSHOT + ESC only |
| Battery | 3S HV 380 mAh, 12.9 to 11.1 V, 0.08 Ω | voltages from the pack; resistance is a **guess** |
| Tyre grip | 0.8 | **guess** for urethane on painted wood |
| Tyre stiffness | 25 per unit slip | **estimate**: rolling contact of a 40A tread, 2.2 N on 12 mm |
| Motor winding current limit | 20 A | **guess** |
| Rolling resistance | 0.03 of the wheel load | **guess** |
| Air drag | 7.0e-8 N·m per (rad/s)² | **guess** |
| Friction, ring or teeth on a wall | 0.3 | **guess** |
| Friction, teeth on the opponent | 0.6 | **guess** |
| Arena | 8 ft (2.44 m) square | the size of the 1 lb events looked at so far |

At the fixed cruise throttle (0.65) this settles near 3,240 rpm, not the
2,750 the speed level is named for, and at the 0.75 attack ceiling near
3,750. Nothing regulates speed while the PID is off.

### IMU array

| IMU | Part | Radius | Angle | Gyro |
|---|---|---|---|---|
| A (inner) | LSM6DSV320X (`U4`) | 12 mm | 0° nominal / **166°** as placed | yes |
| B (outer) | H3LIS331DL (`U5`) | 18 mm | 90° nominal / **256°** as placed | no |
| C (outer) | H3LIS331DL (`U6`) | 18 mm | 210° nominal / **16°** as placed | no |

Rev 2 rotates the whole array 166° CCW to clear the XIAO. Board positions:
U4 (−11.64, 2.90), U5 (−4.35, −17.47), U6 (17.30, 4.96) mm. **Radial-outward
axis from the footprints: +X on U4, +Y on U5, −X on U6** (see section 9).

### Sensor characteristics (from datasheets)

| Channel | Range | Quant (LSB) | Noise σ (est.) | Rails at |
|---|---|---|---|---|
| LSM6 hi-g accel | ±320 g | 9.77 mg = 0.096 m/s² | ~0.25–0.5 m/s² | 313 g |
| H3LIS accel | ±400 g | 195 mg = **1.91 m/s²** | **~2.5 m/s²** | 392 g |
| LSM6 gyro | ±4000 dps | 140 mdps = 0.0024 rad/s | ~0.001 rad/s | **69.8 rad/s** |

ODR / bus: H3LIS ≤ 1 kHz, LPF cutoffs 37/74/292/780 Hz, **no FIFO, INT
unconnected → must poll**. LSM6 ≤ 7.68 kHz. Shared SPI ≤ 10 MHz, one CS at a
time.

### Centripetal load at the sensors (a = ω²·r)

| Sensor | r | normal (2700 rpm) | burst (4000 rpm) | headroom |
|---|---|---|---|---|
| LSM6 inner | 12 mm | 98 g | 215 g | fits ±320 g |
| H3LIS outer | 18 mm | 147 g | 322 g | fits ±400 g (0.98·400=392) |

The mounting radii are chosen so the **accelerometers never rail during normal
play**: saturation only bites on impact spikes or overspin.

---

## 6. Twin findings (why the sim was rebuilt)

1. **The gyro is pinned to its rail during every combat spin.** Spin is
   272–419 rad/s; the LSM6 gyro saturates at 69.8 rad/s (±4000 dps). Above
   ~670 rpm the gyro is railed by 4–6×. The old sim modeled the gyro as *never*
   saturating, feeding the EKF a perfect gyro that will not exist on hardware.
   Reality: `omega` comes from the accel centripetal channel at speed; the gyro
   only lives during spin-up start and shutdown, and as an impact anchor.
2. **The two accel families are very different.** Outer H3LIS are ~6–8× noisier
   and quantize in ~2 m/s² steps; the inner LSM6 is clean. The EKF's R matrix
   (and the sim's per-channel noise) should reflect that, not use one flat σ.
3. **ODR mismatch.** Outer sensors sample-and-hold at ≤1 kHz through a 292–780 Hz
   LPF with no FIFO (polled), giving ~15–22 samples/rev at speed and smearing
   transients. The inner sensor runs much faster.
4. **Wall rebound was black-box.** The old plant used Box2D's generic contact
   solver at RPMs and per-step rotations it was never designed for, with
   untuned restitution and no explicit spin↔translation coupling.
5. **Uncorrected H3LIS nonlinearity loses heading within ~3 s at combat RPM.**
   With the realistic sensor model, the ~5% full-scale droop biases omega
   enough that heading walks a full 180° in 3 s (2700 rpm). Noise alone
   (nonlinearity removed) gives ~13° drift at 2700 rpm, ~54° at 4500 rpm over
   the same window. So `accel_cal` is not optional: the nonlinearity curve is
   the single biggest determinant of heading hold. Wired: the sim rails the
   gyro at ±4000 dps and `meas_saturation_flags` now drops a railed gyro
   (inflates R), so the EKF leans on the accel centripetal channel at speed
   exactly as the hardware must; steady-state tests spin up from rest so the
   gyro can bootstrap omega's sign below 670 rpm before it rails.

---

## 7. SITL simulator

### 7.1 Architecture

The sim composes the **real** `app_` estimator/controller with a physics plant
and a synthetic IMU. Two front-ends share one plant + one sensor model:

- `robot_sim.c`: headless pure-angular kinematics (deterministic filter tests).
- `drive.c`: interactive raylib top-down view (hand-driving, watch heading lock).
- `match.c`: a whole fight, with `opponent.c` and a simulated driver, `pilot.c`.
  Any code can drive it through `match_step()`. The tests run it; to compare
  tactics, use `fights3d` in `sim3d/`.
- `../brain/`: that driver. It includes nothing from the sim or the firmware, so
  a laptop with a camera can run it too; `camera.c` models what it would see.
- `tests/test_scenarios.c`, `tests/test_match.c`: assert-based regression → CTest.

`sim3d/` is a separate MuJoCo simulator for lifting, flipping and driving upside
down, and for whole matches with the flat sim's drivers. `sim3d/web/` runs those
matches live in a browser: MuJoCo's own WebAssembly build steps the physics, and
the C code, compiled separately, shares its memory. `game.js` is the page: the
scene, the controls and what the referee calls. `sound.js` makes every sound, and
`robot.py` packs the CAD.

What the simulators say about driving is in [driving.md](driving.md).

### 7.2 Decision: hand-rolled plant (Box2D dropped)

The disc is a circle whose Box2D orientation is deliberately ignored (heading is
`∫omega`), so Box2D earned little and fought us at high RPM. The rebuilt plant is
a hand-rolled 2D rigid body: state `{x, y, vx, vy, theta, omega}`, semi-implicit
integration, heading integrated trapezoidally to match the EKF's midpoint
predict. Analytic circle-vs-square collision. Fully deterministic; removes the
high-RPM solver artifacts. The one opponent is a box, also collided analytically.

All plant constants move into a `plant_params_t` struct so tuning lives in one
place and the harness can sweep it.

### 7.3 Contact model

The ring is a smooth circle and the two teeth are points at the tip radius.
Each contact with a wall or the opponent is one rigid impulse with restitution
(0.35) and friction, through the full lever arm, so spin turns into sliding and
back. The plant reports the kinetic energy each contact destroyed.

How deep a tooth bites is not a parameter. It comes from how far the robot
closed in since the last tooth passed, in 50 µs physics steps.

### 7.4 Motor + drivetrain model

Battery sag → ESC (lag, current limit) → motor (KV, resistance) → wheel with
its own inertia → tyre with slip and a grip limit → chassis. Earlier versions
set top speed, spin-up time and floor drag directly; now they come out of the
chain.

- **Wheel scrub is the drag.** A translating melty drags its wheels sideways
  twice a turn. There is no separate floor friction.
- **Grip is shared.** What the tyres spend on spinning up or scrubbing is not
  available for pushing.
- **The simulators spin counter-clockwise** unless told otherwise, and the 3D match
  page and the real robot clockwise (`spin_dir`, [calibration.md](calibration.md)). One is the mirror
  image of the other, so only an opponent with a horizontal weapon can tell.
- **Grip control** (`slip_margin`) is on in simulated fights and off in the
  firmware's defaults. See [driving.md](driving.md).
- **Steering cut** (`steer_slip_max`) is on in 3D matches and off in the
  firmware's defaults. It reads both motors' telemetry in `app_wheels_step()`.
- **Steering hold** (`hold_below`) keeps the stick off until the robot has spun
  back up. Off everywhere by default; `hold=0.45` turns it on in `fights3d`.
- **Wobble calming** (`wobble_max`) reads the gyro's x and y in
  `app_wobble_step()`. Off everywhere by default; `wobble=0.2` turns it
  on; much less than that and steering sets it off.
- **Rock damping** (`rock_damp`) opposes the same rocking with the wheels, in
  `app_control_tick()`. Off everywhere by default; `rock=0.005 flat=3000` turns it on.
- **Shaking loose** (`shake`) rocks and shoves the robot free when something holds it
  still, in `app_jam_step()`. On in 3D matches, off in the firmware's defaults;
  `shake=0` turns it off in `fights3d`. See [driving.md](driving.md), "Pinned".
- **Constant asymmetric throttle produces no translation**, as before.
- **The push arrives late.** ESC, wheel inertia and tyre slip delay it more
  than the firmware's lead assumes, by a nearly constant 40° extra at cruise
  and attack speed.

### 7.5 Sensor realism (`imu_synth`, datasheet-anchored)

- **Gyro saturation at ±4000 dps** (shared `GYRO_FULL_SCALE`), so the EKF
  faces a railed gyro during spin.
- **Gyro bias + in-run random walk**: the heading killer; stresses the filter.
- **Per-sensor accel noise + quantization** (outer ≈2.5 m/s² + 1.91 LSB, inner
  ≈0.3 m/s² + 0.096 LSB) instead of one flat σ.
- **H3LIS nonlinearity and accel gain error**, so `accel_cal` has something real
  to solve.
- **Spin-synchronous vibration** (once-per-rev + harmonics) on top of white noise.
- Everything behind flags with a seeded PRNG so tests stay deterministic.

Not modelled yet: misalignment, zero-g offsets, mounting errors, and the outer
chips' 1 kHz sample-and-hold and dropped samples.

The interactive `drive` tool uses a **calibrated** sensor (nonlinearity off),
because the real robot removes it with `accel_cal` and `drive` loads no
correction table. Left on, the uncorrected bias walks heading and noticeably
worse while translating (the drift modulation ripples omega, so the
amplitude-dependent bias no longer trims out).

### 7.6 Scenario harness

`tests/test_scenarios.c` composes the plant + the real `app_` estimator and
controller, runs headless, and asserts on emergent behaviour. Wired into CTest
(`test_scenarios`), deterministic (seeded). Current scenarios, all passing:

1. **Spin-up**: 0.65 throttle reaches 3000–3500 rpm, EKF omega tracks within
   5%, and the gyro is confirmed pinned at its rail.
2. **Cruise drift**: commanding a stick direction at ~2700 rpm translates the
   robot (>0.1 m) while omega stays locked within 3% (calibrated sensor).
3. **Wall skitter**: a spinning disc coasted into a wall bounces (v_n reverses),
   skitters along it (tangential velocity appears from spin with motors off),
   and bleeds RPM.
4. **Nonlinearity matters**: uncorrected H3LIS nonlinearity walks heading far
   worse than the calibrated case; guards that `accel_cal` is mandatory.
5. **Burst saturation**: at overspeed the gyro and both outer H3LIS radials
   rail while the inner LSM6 accel stays in-spec (the mixed-radius payoff).
6. **IMU feels a shove**: a sideways hit shows up on the accelerometers.
7. **Hit keeps spin direction**: hard shoves from every side must not leave the
   estimator believing that the robot spins backwards.
8. **Tooth hits opponent**: momentum is conserved and the reported energy is
   what the motion lost.

### 7.7 Decisions in effect

- **Gyro-rail: expose-first.** The sim models the real ±4000 dps rail even
  though it stresses the current EKF. That is the sim doing its job;
  any EKF changes are tracked as follow-up, not bundled into the sim work.
- **Starting tuning guesses:** `e_wall=0.35`; the old floor friction guesses were
  replaced by the tyre model (section 7.4). All one-line tunable in `plant_params_t`.
- **Drift modulation mode is a build-time flag.** Change `DRIFT_DEFAULT_MODE` in
  `control_loop.h` or pass `-DDRIFT_DEFAULT_MODE=DRIFT_MOD_SQUARE`. No runtime
  toggle, by request.

---

## 8. Open discrepancies / TODO

- [ ] EKF is 3-state as-built vs 7-state in braindump §11.3. Reconcile or
      re-scope the braindump when the augmented filter lands.
- [ ] Fill the accelerometer tables on the real robot, with the LED procedure in
      [calibration.md](calibration.md).
- [ ] Core 0 reads the IMUs with blocking SPI in a `busy_wait`-paced 2 kHz loop.
      The DMA bursts in braindump §11.2 are not built.
- [ ] ESC eRPM is decoded, logged and used by the steering cut (section 7.4), but the
      EKF has no eRPM measurement row.
- [ ] Sim ODR fidelity: per-sensor sample-and-hold + dropped samples for the
      1 kHz, FIFO-less H3LIS outer accels (deferred from §7.5).

### Idea: traction control via eRPM slip detection

The steering cut (section 7.4) already compares wheel speed with spin and drops the
steering when they disagree. This goes further, and cuts the slipping motor's own throttle:

1. Calculate expected wheel RPM from bot angular velocity (omega) and known geometry (wheel radius, track width).
2. Compare expected wheel RPM to actual eRPM from each motor.
3. If a motor's eRPM exceeds expected (wheel spinning faster than the surface speed implies), it's slipping. Reduce that motor's throttle until eRPM converges with expected.

This would improve drift consistency on low-grip surfaces and prevent spin-out during aggressive drift corrections. Requires reliable bidirectional DShot telemetry at control loop rate.

eRPM also gives per-motor ground truth that could complement the existing accelerometer+gyro EKF.

---

## 9. Rev 2 hardware deltas

Checked against `spec.md` Rev B 2.2 and the routed board.

| Item | Code today | Rev 2 / v3.4g | Change |
|---|---|---|---|
| Pack (`battery.h`) | `BATTERY_CELLS 3`, warn 3.75 / halt 3.60 V/cell | 3S HV 380, 13.05 V full | Done. The hardware UVLO is 3S-only and cuts at about 7.96 V (2.65 V/cell), well under the 10.8 V firmware halt |
| IMU angles (`imu_geom.c`) | 166 / 256 / 16° | 166 / 256 / 16° | Done. Replace with measured positions after bring-up |
| IMU axes (`imu_convert.c`) | Per-chip axis and sign map | Radial is **+X on U4, +Y on U5, −X on U6** | Done in code. Confirm on the bench spin (braindump §11.6 step 1) |
