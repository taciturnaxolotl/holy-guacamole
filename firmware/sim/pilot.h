#pragma once

/*
 * A simulated driver.
 *
 * It sees the arena the way a person does: late, a little wrong, and with the
 * heading LED as the only sign of what the robot thinks "forward" is. From
 * that it works the same two sticks and attack button as the real radio.
 *
 * What it does with them is a tactic_t: a handful of numbers, so strategies
 * can be compared, swept, or replaced by other code that fills in the same
 * pilot_out_t.
 */

#include "brain/brain.h"
#include "camera.h"

#include <stdbool.h>
#include <stdint.h>

/* The path in. A melty can move any way without turning, so it need not come
 * at the opponent head on. */
typedef enum {
    PATH_STRAIGHT = 0,
    PATH_EASE_IN,     /* straight, easing the stick near the opponent */
    PATH_FLANK,       /* circle round to its side or back, then go in */
    PATH_SPIRAL,      /* always moving part sideways, closing as it circles */
    PATH_ZIGZAG,      /* weave across the line of approach */
    PATH_SIDESTEP,    /* wait, slip aside from a charge, hit it as it passes */
    PATH_FIGHTER      /* brain/brain.h picks, from what is going on */
} path_t;

typedef struct {
    const char *name;
    const char *summary;
    float approach_stick;  /* stick used to close in, 0..1; 0 = hold ground */
    float reset_stick;     /* stick used to get away while spinning up */
    float attack_range_m;  /* hold the attack button inside this; <0 = always */
    float go_rpm;          /* after a hit, back off until this speed; 0 = never */
    float quit_rpm;        /* back off when speed falls below this */
    path_t path;
} tactic_t;

extern const tactic_t tactics[];
extern const int tactic_count;

typedef struct {
    float delay_s;       /* reaction time */
    float aim_noise_m;   /* error in where things are */
    float rpm_noise;     /* fraction: speed is judged by ear */
    bool  trims;         /* works the trim stick to keep the LED forward */
    camera_params_t camera;  /* if on, PATH_FIGHTER sees through this instead */
    bool  beginner;      /* full stick straight at it, whatever the robot is
                            doing, and trims only when far off */
} driver_t;

void driver_default(driver_t *d);
void driver_beginner(driver_t *d);

/* What there is to see at one instant. */
typedef struct {
    float x, y, vx, vy, rpm;
    float opp_x, opp_y, opp_vx, opp_vy, opp_heading;
    foe_t opp_type;
    bool  opp_weapon_slow;
    bool  opp_stunned;
    float led_error;     /* where the LED dot is minus where "forward" is, rad */
} sight_t;

typedef struct {
    float stick_x, stick_y;  /* right stick, world frame */
    float trim;              /* left stick x */
    bool  attack;
    bool  brake;         /* motors off, to stop a slide */
} pilot_out_t;

#define PILOT_PERIOD_S 0.01f
#define PILOT_HISTORY 64
/* Longer reaction or camera delays than this are cut to it. */
#define PILOT_DELAY_MAX_S ((PILOT_HISTORY - 1) * PILOT_PERIOD_S)

typedef struct {
    driver_t driver;
    tactic_t tactic;
    uint64_t rng;
    sight_t seen[PILOT_HISTORY];
    int head, filled;
    bool backing_off;
    bool trimming;           /* a beginner has noticed the heading is off */
    float err_x, err_y;      /* slowly wandering aim error */
    float side;              /* which way round it is circling, +1 or -1 */
    float t;
    brain_t brain;           /* used by PATH_FIGHTER */
    camera_t camera;
    pilot_out_t out;
} pilot_t;

void pilot_init(pilot_t *p, const tactic_t *t, const driver_t *d, uint64_t seed);

/* Call every PILOT_PERIOD_S with the current truth; returns the controls. */
pilot_out_t pilot_step(pilot_t *p, const sight_t *now, float arena_half);

/* The view `delay_s` ago, for a second driver sharing this one's eyes. */
const sight_t *pilot_delayed(const pilot_t *p, float delay_s);
