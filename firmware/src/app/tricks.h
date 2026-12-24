#pragma once

/*
 * Tricks, for showing off and not for fights. Off unless app_config_t.tricks is
 * set. How they work and how to try them: docs/tricks.md.
 *
 *   Coin   slow down, then rock the robot over with its own wheels until it stands
 *          on the ring's rim and spins there like a coin.
 *   Car    stop, reverse one motor so that both wheels roll the same way, and drive
 *          to where the stick points. The weapon is still meanwhile.
 *
 * Pure logic, shared by the firmware and the 3D simulator.
 */

#include <stdbool.h>
#include <stdint.h>

#include "app/control_loop.h"

/* AM32 takes these only while its motor is stopped, and only when it hears the same
 * one 6 times in a row. They last until the ESC loses power. */
#define ESC_CMD_NORMAL   20
#define ESC_CMD_REVERSED 21

typedef enum {
    TRICKS_IDLE = 0,    /* driving as usual */
    COIN_SLOW,          /* braking, or spinning up, to the speed it works from */
    COIN_ROCK,          /* throwing itself over */
    COIN_STAND,         /* up on the rim, until it lies down, and then from the start */
    CAR_SLOW,           /* braking out of the spin */
    CAR_STOP,           /* waiting for the wheels to stop, and for the stick */
    CAR_REVERSE,        /* telling one ESC to turn the other way, and the other not to */
    CAR_DRIVE,
    CAR_BRAKE,          /* slowing in a straight line, to stop or to go backwards */
    CAR_PARK,           /* waiting for the wheels to stop again */
    CAR_RESTORE,        /* and telling that ESC to go back */
    CAR_CHECK,          /* spinning up: is it really turning? */
    TRICKS_DONE,        /* over; drives as usual until the switch goes back */
    TRICKS_FAULT,       /* motors off until disarmed */
} trick_phase_t;

typedef struct {
    trick_phase_t phase;
    trick_t trick;          /* the one that is running */
    float phase_s;          /* s spent in this phase */
    bool  seen_off;         /* the switch has been off since arming */
    int   reversed;         /* 0 none, 1 motor A, 2 motor B; stays through a disarm */
    int   tries;            /* at turning the motor back */
    int   frames;           /* commands sent in a row */
    float still_s;          /* s that the wheels have been stopped, or that it has lain flat */
    float wrong_s;          /* s that it has been turning when it should not, or not
                               turning when it should */
    float idle_s;           /* s since the ESCs were last told their usual direction */
    float ahead;            /* which way is forwards in the robot's frame, +1 or -1 on y */
    float aim;              /* rad, the way to go, in the frame of the heading */
    float speed;            /* m/s asked of the wheels now */
    float blocked_s;        /* s that a wheel has turned much slower than that */
    float shove_s, shoved_s, rest_s;    /* s left of shoving, spent on it, left of resting */
    float on_rim_s;         /* s for which it may still be up on its rim */
} tricks_t;

/* What the tricks need to know on top of the heading estimate. */
typedef struct {
    float gyro_z;           /* rad/s, straight from the gyro: true below 4,000 deg/s */
    float rpm_a, rpm_b;     /* motor telemetry; below zero = none lately */
} trick_sense_t;

typedef struct {
    app_motors_t motors;
    uint8_t esc_a, esc_b;   /* a DShot command to send in place of a throttle; 0 = none */
} trick_out_t;

/* Mid-trick it turns slowly on purpose: don't take it for jammed. */
bool tricks_busy(const tricks_t *t);

/* Once per control tick, in place of app_control_tick(), which it calls. With the
 * tricks off that is all it does. */
trick_out_t tricks_tick(tricks_t *t, const app_config_t *cfg, const app_command_t *cmd,
                        const heading_estimate_t *est, const app_state_t *state,
                        const trick_sense_t *sense, float dt);
