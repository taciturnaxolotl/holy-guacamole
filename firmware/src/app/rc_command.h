#pragma once

/*
 * Pure CRSF channel -> control command mapping.
 *
 * Switch positions and stick deflections become an app_command_t; nothing
 * here touches hardware or arming state so it can be unit-tested.
 */

#include <stdint.h>
#include <stdbool.h>

#include "app/control_loop.h"
#include "crsf/crsf.h"

/* Deadband on the heading-trim stick, as a fraction of full deflection. */
#define RC_TRIM_DEADBAND 0.15f

typedef struct {
    bool arm_low;        /* arm switch at the low stop (disarm gesture) */
    bool arm_high;       /* arm switch at the high stop */
    /* Calibration (docs/calibration.md): cal switch high AND mode SPIN, so it
     * cannot be entered while driving. The attack button then saves a point
     * instead of speeding up, and the right stick Y sets the throttle. */
    bool cal;
    bool cal_save;       /* attack button level; act on its rising edge */
    float cal_throttle_stick;   /* [-1, 1] outside the deadband, else 0 */
    bool test_log;       /* cal switch in the middle: log at the 1 kHz test rate */
    app_command_t cmd;   /* armed is left false for the arming interlock */
} rc_command_t;

/* Map one CRSF state sample to a command. Switch positions only mean
 * something on a live link; mode and attack are read as-is because
 * app_control_tick() gates the motors on cmd.armed. */
rc_command_t rc_to_command(const crsf_state_t *rc, bool link_ok);

/* Calibration has to be chosen before arming, or a knocked SB would drop the robot
 * to 25% throttle mid-match. Call once a tick with whether it was armed on the last
 * one. Returns the radio state to act on: with SB read as low unless calibration was
 * already selected when it armed, and has been ever since. */
crsf_state_t rc_lock_cal(const crsf_state_t *rc, bool link_ok, bool was_armed, bool *allowed);

/* Calibration throttle: start low, move with the stick, stay under max. */
#define CAL_THROTTLE_START 0.25f
#define CAL_THROTTLE_MIN   0.15f
#define CAL_THROTTLE_RATE  0.15f   /* throttle per second at full stick */

/* Next calibration throttle. Resets to CAL_THROTTLE_START unless running. */
float cal_throttle_step(float base, bool running, float stick, float max, float dt);

/* Shapes the trim stick for turning the heading: starts from nothing at the edge
 * of the deadband, fine at first and full at full stick. Calibration has its own
 * curve in spin_cal_trim(), so it takes the plain stick. */
float rc_trim_curve(float stick);

/* Heading-trim stick deflection in [-1, 1], zero inside the deadband or
 * when the link is down. */
float rc_trim_stick(const crsf_state_t *rc, bool link_ok);
