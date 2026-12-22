#pragma once

/*
 * The all-in-one fighting driver.
 *
 * Give it what can be seen of the arena and it works the sticks. It knows
 * nothing of the simulator or the firmware, so the same code drives simulated
 * fights and, from a laptop with a camera, the real robot.
 *
 * Frame: metres from the arena's centre, x right and y up as the driver sees
 * it. Sticks are in the same frame, -1 to 1. Times are seconds on any one
 * clock. Angles are radians, counter-clockwise from x.
 */

#include <stdbool.h>

/* What the opponent has at the front. Set by hand before the match. */
typedef enum {
    FOE_PLAIN = 0,     /* nothing to fear, or not known */
    FOE_WEDGE,
    FOE_VERTICAL,      /* vertical spinner, drum, beater: keep off its front */
    FOE_BAR            /* horizontal spinner: slow to spin up, so press it */
} foe_t;

/* When it does what. Tuned by sim/tune.c. */
typedef struct {
    float slow_rpm;      /* below this it only tries to survive and spin up */
    float ready_rpm;     /* above this it goes back to fighting */
    float finish_rpm;    /* but it keeps hitting a stunned opponent above this */
    float trade_rpm;     /* above this it hits a guarded front head on */
    float evade_range;   /* while slow, move only when they are this close, m */
    float evade_stick;
    float evade_out;     /* directly away against round them */
    float cross_stick;   /* stick across the arena */
    float strike_range;  /* m: ease the stick from here in */
    float strike_stick;
    float open_angle;    /* rad off their front that is safe to hit */
    float step_range;    /* m: slip aside from a charge inside this */
    float step_stick;
    float step_in;       /* closing against slipping aside */
    float patience_s;    /* wait this long for them to come */
    float centre_stick;  /* get off the walls with this while there is time */
    float circle;        /* sideways share when it loses patience */
    float press_stick;   /* the whole way in against a bar */
} brain_tuning_t;
#define BRAIN_TUNINGS ((int)(sizeof(brain_tuning_t) / sizeof(float)))
extern const brain_tuning_t brain_tuning_default;

typedef struct {
    foe_t foe;
    float half;          /* half the arena's width, m */
    float response_s;    /* stick to motor, added to the age of the picture */
    float lost_s;        /* let go of the stick after this long without a fix */
} brain_config_t;
void brain_config_default(brain_config_t *c);

typedef struct {
    float x, y;
    float age;           /* s from this sighting to `now` */
    bool  valid;         /* seen in this picture */
} brain_fix_t;

typedef struct {
    float now;
    brain_fix_t me, foe;
    float spin;          /* ours, rad/s; either sign */
    float spin_age;
    bool  spin_valid;
    /* Optional. Leave the flags false and it works these out from motion. */
    float foe_heading;
    bool  foe_heading_valid;
    bool  foe_stunned, foe_stunned_valid;
    bool  foe_weapon_slow;
} brain_input_t;

typedef struct {
    float stick_x, stick_y;
    bool  attack;
} brain_output_t;

typedef enum { MOVE_NONE = 0, MOVE_RECOVER, MOVE_STRIKE, MOVE_SLIP, MOVE_WAIT,
               MOVE_CIRCLE, MOVE_LOST } move_t;

typedef struct {
    float x, y, vx, vy;
    float seen;          /* time of the last sighting used */
    int   rejected;      /* sightings in a row too far from where it should be */
    bool  known;
} brain_track_t;

typedef struct {
    brain_config_t cfg;
    brain_tuning_t tune;
    brain_track_t me, foe;
    move_t move;
    bool  recovering;
    float side;          /* which way round it is circling, +1 or -1 */
    float waited, last;
    float spin, spin_seen;
    float fast_spin;     /* recent peak, to notice hits */
    float stunned_until;
    float front;         /* best guess of the foe's heading */
    float front_seen;
} brain_t;

void brain_init(brain_t *b, const brain_config_t *c);

/* Call at 50 to 200 Hz, with or without new sightings. */
brain_output_t brain_step(brain_t *b, const brain_input_t *in);
