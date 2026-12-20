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
    app_command_t cmd;   /* armed is left false for the arming interlock */
} rc_command_t;

/* Map one CRSF state sample to a command. Switch positions only mean
 * something on a live link; mode and attack are read as-is because
 * app_control_tick() gates the motors on cmd.armed. */
rc_command_t rc_to_command(const crsf_state_t *rc, bool link_ok);

/* Heading-trim stick deflection in [-1, 1], zero inside the deadband or
 * when the link is down. */
float rc_trim_stick(const crsf_state_t *rc, bool link_ok);
