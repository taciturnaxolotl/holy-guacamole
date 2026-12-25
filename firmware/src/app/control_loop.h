#pragma once

/*
 * Shared per-tick control logic, free of hardware dependencies.
 *
 * Both the firmware (main.c, split across two cores) and the SITL
 * simulator call app_control_tick(), so the real control path is what the
 * sim exercises. Estimation lives in estimation/heading_ekf.h.
 */

#include <stdint.h>
#include <stdbool.h>

#include "estimation/heading_estimate.h"
#include "control/drift.h"

/* rad/s → RPM conversion factor. */
#define RAD_S_TO_RPM 9.5493f

/* Control loop timestep in seconds. Must match the sleep in core 1. */
#define CONTROL_DT 0.0005f

/* Drift modulation mode selected at BUILD time (there is no runtime toggle
 * by design). Flip this line to DRIFT_MOD_SQUARE, or configure the build
 * with -DDRIFT_DEFAULT_MODE=DRIFT_MOD_SQUARE, to ship a square-wave robot. */
#ifndef DRIFT_DEFAULT_MODE
#define DRIFT_DEFAULT_MODE DRIFT_MOD_SINUSOIDAL
#endif

/* Drive mode selected by the safety/mode switch. */
typedef enum {
    DRIVE_MODE_STOP = 0,     /* all stop, motors disabled */
    DRIVE_MODE_SPIN = 1,     /* spin only, no drift translation */
    DRIVE_MODE_DRIFT = 2,    /* full meltybrain drift */
} drive_mode_t;

/* Discrete speed levels (Liftoff-style). */
typedef enum {
    SPEED_OFF   = 0,
    SPEED_LOW   = 1,
    SPEED_MED   = 2,
    SPEED_HIGH  = 3,
} speed_level_t;

/* Show-off moves: see app/tricks.h. */
typedef enum {
    TRICK_NONE = 0,
    TRICK_COIN = 1,          /* stand on the rim and spin like a coin */
    TRICK_CAR  = 2,          /* stop spinning and drive on both wheels */
    TRICK_HOP,           /* rock once and jump: see app/tricks.h */
} trick_t;

/* RC command inputs, normalized. */
typedef struct {
    float base;          /* symmetric throttle [0,1] (analog fallback) */
    float stick_x;       /* drift vector x [-1,1] */
    float stick_y;       /* drift vector y [-1,1] */
    bool  armed;         /* link alive and safe to drive */
    drive_mode_t mode;   /* STOP / SPIN / DRIFT */
    speed_level_t speed; /* OFF / LOW / MED / HIGH */
    bool  attack;        /* momentary attack RPM button held */
    trick_t trick;       /* ignored unless app_config_t.tricks is set */
} app_command_t;

/* Motor outputs. */
typedef struct {
    float throttle_a;
    float throttle_b;
} app_motors_t;

/* Tunables shared by both callers. PID state is intentionally NOT here;
 * it's runtime state managed internally by control_loop.c. */
typedef struct {
    float max_authority;      /* drift authority cap [0,1] */
    float drift_phase;        /* rad; constant residual after the +90 deg
                                 geometry in drift_compute and the speed-dependent
                                 lead below. 0 nominal; bench-tune per robot. */
    float esc_tau_s;          /* s; ESC + motor response time. Thrust lags the
                                 command by atan(omega * tau), so the modulation is
                                 advanced by that much. 3 ms is a guess: measure it. */
    bool  pid_enabled;        /* true = PID regulates RPM from stick; false = direct throttle */
    float target_rpm_max;     /* RPM at full stick deflection when PID enabled */
    drift_mod_t mod_mode;     /* DRIFT_MOD_SINUSOIDAL or DRIFT_MOD_SQUARE */

    /* Grip control: keep the spin throttle within slip_margin of the one that
     * just holds the present spin, omega / omega_free. More than that spins the
     * wheels against the floor, and a spinning tyre barely slows a slide. It
     * matters after a hit and during spin-up; at speed it does nothing.
     * 0 turns it off. */
    float slip_margin;        /* fraction of full throttle */
    float omega_free;         /* rad/s; no-load body speed at full throttle:
                                 KV (rpm/V) * pack volts * 2 pi / 60
                                 * wheel radius / r_w */

    /* Which way the motors turn the robot, seen from above: SPIN_CCW or SPIN_CW.
     * The teeth only bite one way, so it has to suit how the ring is fitted.
     * With it wrong the robot thinks that it is upside down whenever it is not,
     * and steers in a mirror. */
    float spin_dir;

    /* No steering while the wheels turn faster than the spin explains by more
     * than this fraction: they are off the floor or spinning on it, and pushing
     * them in turn then only keeps the robot hopping. See app_wheels_step().
     * 0 turns it off. */
    float steer_slip_max;
    float wheel_per_body;     /* wheel turns per body turn: r_w / wheel radius */

    /* Steering tips a two-wheeled robot, and only its spin keeps it flat. Tipped,
     * it skitters on its rim and no longer goes where the stick points. How
     * hard it can steer and stay flat grows with the cube of the spin, so the
     * authority is capped at max_authority * (rpm / steer_flat_rpm)^3. This is
     * the speed from which full steering is safe. 0 turns it off. */
    float steer_flat_rpm;

    /* After a hit the robot can wobble like a dropped coin, running round in a
     * small circle on its rim. Slipping wheels feed that, because the lower one
     * pushes harder. So while the spin axis swings by more than wobble_max
     * radians, don't steer and hold slip_margin down to wobble_slip, until it
     * settles. See app_wobble_step(). wobble_max = 0 turns it off. */
    float wobble_max;
    float wobble_slip;        /* fraction of full throttle, as slip_margin */

    /* Or settle it with the wheels while it carries on. Speeding a wheel up twists
     * the robot the other way about the axle, some ten times harder than the push
     * on the floor does, so rock_damp drives the wheels against each other to
     * oppose the rocking the gyro feels. Throttle per rad/s; 0.005 with
     * steer_flat_rpm 3000 does well in the simulator. 0 turns it off. With the gyro's axes or the two motors the wrong
     * way round it tips the robot over instead: docs/calibration.md has a check. */
    float rock_damp;
    float rock_most;          /* the most throttle it may use for that */

    /* No steering after a hit until the robot has spun back up, whatever the
     * stick says: steering then drags the spin-up out. Fractions of the no-load
     * spin at the present throttle, so it scales with the speed switch. It
     * starts below hold_below, ends above hold_until, and gives up after
     * HOLD_MAX_S so that a robot that cannot spin up can still try to move.
     * hold_below = 0 turns it off. */
    float hold_below;
    float hold_until;

    /* Shake loose when something holds it still, such as a robot that has it against a
     * wall. Grip control and steer_flat_rpm leave it hardly any push at that speed, so
     * drop both, rock from wheel to wheel for a moment, push with both, and repeat until
     * it turns. See app_jam_step(). */
    bool  shake;

    /* Discrete speed levels (RPM targets). */
    float rpm_low;            /* SPEED_LOW target RPM */
    float rpm_med;            /* SPEED_MED target RPM */
    float rpm_high;           /* SPEED_HIGH target RPM */
    float rpm_attack;         /* attack button override RPM */
    float attack_throttle_max; /* [0,1] base-throttle ceiling for attack while
                                 the PID is off. 0.75 is about 3,900 rpm no-load
                                 on a full 3S HV pack, under the 4,000 rpm the
                                 frame was simulated at. Raise after bench spins. */

    bool  learn_creep;        /* cancel the heading's steady creep: see app_state_step() */
    bool  follow_tilt;        /* keep the heading through tilting and flips: estimation/attitude.h */

    bool  tricks;             /* obey app_command_t.trick */
} app_config_t;

/* Live operator state, kept out of the tunables struct. */
/* For spin_dir. */
#define SPIN_CCW  1.0f
#define SPIN_CW  -1.0f

typedef struct {
    float heading_trim;   /* rad subtracted from the estimated heading so the
                             operator can align "front"; heading is not
                             absolutely observable, so this is a live trim */
    bool  upside_down;    /* on its back: see app_state_step() */
    float spin_against_s; /* s the spin has disagreed with upside_down */
    float wheel_excess;   /* how much faster the wheels turn than the spin
                             explains, as a fraction, smoothed */
    float no_steer_s;     /* s until steering comes back */
    float lean_x, lean_y; /* steady part of the gyro's lean: how it is mounted */
    float rock_x, rock_y; /* rad/s of rocking, about the axle and across it */
    float wobble;         /* rad the spin axis swings by, smoothed */
    bool  wobbling;       /* calming down: see wobble_max */
    float wobbled_s;      /* s that has lasted; WOBBLE_MAX_S once given up */
    bool  holding;        /* no steering until it has spun up: see hold_below */
    float held_s;         /* s that has lasted; HOLD_MAX_S once given up */
    float jammed_s;       /* s without turning, though told to; past JAM_WAIT_S it shakes */
    float freed_s;        /* s that it has turned again */
    float creep;          /* how much too fast the spin is measured, as a fraction,
                             as learnt from the driver's trimming */
    int   creep_lessons;  /* how often it has been learnt */
    bool  creep_known;    /* the driver has trimmed once, so the rest counts */
    bool  trimming;
    float trim_quiet_s;   /* s since the trim stick was let go */
    float creep_s, creep_turned, creep_trimmed;    /* since the last lesson: s, and rad
                             the robot has turned and the driver has trimmed */
} app_state_t;

/* How fast the trim stick moves the heading reference, rad/s at full stick. */
#define TRIM_RATE 2.0f

/* Deciding which way up it is: this fast the other way, for this long. The time
 * outlasts the heading filter putting right a sign that a hit got wrong. */
#define FLIP_OMEGA_RADS 50.0f     /* about 480 rpm */
#define FLIP_CONFIRM_S  0.05f

/* A spin measured 0.1% too fast turns the heading by 16 deg/s at 2,700 rpm, all the time.
 * What the driver trims, over how far the robot has turned meanwhile, is that error. The
 * first trim after spinning up only says where the front was. Each lesson counts for less
 * than the one before, because hits turn the heading as well. */
#define CREEP_MIN_OMEGA 80.0f     /* rad/s; slower, the gyro measures the spin */
#define CREEP_LESSON_S  1.5f      /* the shortest time to learn from */
#define CREEP_HELD_S    3.0f      /* learn this often if the stick is never let go */
#define CREEP_QUIET_S   0.15f     /* let go for this long, the driver is content */
#define CREEP_FAST      0.004f    /* more than this is a knock, not creep */
#define CREEP_GAIN_MIN  0.15f
#define CREEP_MOST      0.01f

/* The robot is the other way up from now on. Its heading counts the other way with it, so
 * the trim must too, or the front would land somewhere new. */
void app_turned_over(app_state_t *state);

/* Forget what was learnt: for calibration, which corrects the same error at its source. */
void app_creep_clear(app_state_t *state);

/* Once per control tick, before app_control_tick(): apply the trim stick
 * [-1, 1] and work out which way up the robot is.
 *
 * The motors only push one way, spin_dir, so the robot always spins the same way
 * seen from above. On its back that is backwards in its own frame, so the sign of
 * omega says which way up it is. Below FLIP_OMEGA_RADS the last answer stands. */
void app_state_step(app_state_t *state, const app_config_t *cfg,
                    const heading_estimate_t *est, float trim_stick, float dt);

/* Smoothing of the wheel speeds, and how long steering stays off after the
 * wheels last ran away. Below WHEELS_MIN_OMEGA steering is left alone, or a
 * robot that cannot spin could not be driven at all. */
#define WHEELS_SMOOTH_S  0.01f
#define WHEELS_HOLD_S    0.05f
#define WHEELS_MIN_OMEGA 20.0f    /* about 190 rpm */

/* Once per control tick, before app_control_tick(): compare the wheels with the
 * spin. wheel_rpm is the mean of the two motors' telemetry, or 0 when either
 * has gone quiet, which leaves steering on. */
void app_wheels_step(app_state_t *state, const app_config_t *cfg,
                     const heading_estimate_t *est, float wheel_rpm, float dt);

/* The gyro's x and y over the spin is how far the spin axis leans in the robot.
 * A constant lean is a gyro mounted a little crooked, so only what changes within
 * WOBBLE_STEADY_S counts. Too slow to tell below WOBBLE_MIN_OMEGA. */
#define WOBBLE_STEADY_S  1.0f
#define WOBBLE_SMOOTH_S  0.03f
#define WOBBLE_CALM      0.6f     /* of wobble_max: over once it is below this */
#define WOBBLE_MAX_S     2.0f     /* then steer anyway, until it has settled once */
#define WOBBLE_MIN_OMEGA 40.0f    /* about 380 rpm */

/* Once per control tick, before app_control_tick(): decide whether the robot is
 * wobbling, from its turning about the axle (x) and across it (y), rad/s. */
void app_wobble_step(app_state_t *state, const app_config_t *cfg,
                     const heading_estimate_t *est, float gyro_x, float gyro_y, float dt);

/* How long to wait for the spin to come back before steering anyway. */
#define HOLD_MAX_S 3.0f

/* Once per control tick, before app_control_tick(): decide whether to hold the
 * steering until the robot has spun up. See hold_below. */
void app_hold_step(app_state_t *state, const app_config_t *cfg,
                   const app_command_t *cmd, const heading_estimate_t *est, float dt);

/* Held still: slower than JAM_OMEGA for JAM_WAIT_S, though spinning up from rest takes
 * it past that in half the time. Free again: faster than FREE_OMEGA for FREE_S. */
#define JAM_OMEGA    25.0f        /* about 240 rpm */
#define JAM_WAIT_S   0.25f
#define FREE_OMEGA   40.0f        /* about 380 rpm */
#define FREE_S       0.1f
#define SHAKE_THROTTLE 0.75f
#define SHAKE_BRAKE  0.002f       /* the least an ESC acts on */
#define SHAKE_SWAP_S 0.06f        /* on each wheel */
#define SHAKE_ROCK_S 0.4f         /* from wheel to wheel, then as long with both */

/* Once per control tick, before app_control_tick(): notice that the robot is being
 * held still. See shake. */
void app_jam_step(app_state_t *state, const app_config_t *cfg,
                  const app_command_t *cmd, const heading_estimate_t *est, float dt);

/* Control-side tick: turn RC command + latest estimate into motor
 * throttles using the drift controller. dt is the time since last call
 * (for PID integration). */
app_motors_t app_control_tick(const app_config_t *cfg, const app_command_t *cmd,
                              const heading_estimate_t *est,
                              const app_state_t *state, float dt);

/* Sensible defaults. */
void app_config_default(app_config_t *cfg);
