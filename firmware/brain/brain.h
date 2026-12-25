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
 * clock, wall time included. Angles are radians, counter-clockwise from x.
 */

#include <stdbool.h>

/* What the opponent has at the front. Set by hand before the match. */
typedef enum {
    FOE_PLAIN = 0,     /* nothing to fear, or not known */
    FOE_WEDGE,
    FOE_VERTICAL,      /* vertical spinner, drum, beater: keep off its front */
    FOE_BAR            /* horizontal spinner: slow to spin up, so press it */
} foe_t;

/* When it does what. Mostly tuned by search: see docs/driving.md. */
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
    float bar_slow_rpm;  /* slow_rpm against a bar; 0 = always press */
    float wall_room;     /* m: ease off towards a wall from this far out */
    float brake_s;       /* brake if sliding into a wall this soon; 0 = never */
    float swing;         /* go round them to be thrown somewhere open; 0 = never */
    float swing_room;    /* m of open floor that is enough to be thrown into */
    float top_rpm;       /* motors off above this; 0 = never */
} brain_tuning_t;
#define BRAIN_TUNINGS ((int)(sizeof(brain_tuning_t) / sizeof(float)))
extern const brain_tuning_t brain_tuning_default;
extern const char *const brain_tuning_names[BRAIN_TUNINGS];

typedef struct {
    foe_t foe;
    float half;          /* half the arena's width, m */
    float spin_dir;      /* our motors turn us +1 counter-clockwise from above, -1 clockwise */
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
    double now;
    brain_fix_t me, foe;
    float spin;          /* ours, rad/s; either sign */
    float spin_age;
    bool  spin_valid;
    /* Where the heading LED's dot is seen, counter-clockwise from where it
     * should be (straight up, the way stick y pushes). Without it the robot's
     * idea of forward drifts, and a person has to keep trimming. */
    float led_error;
    bool  led_valid;
    /* Optional. Leave the flags false and it works these out from motion. */
    float foe_heading;
    bool  foe_heading_valid;
    bool  foe_stunned, foe_stunned_valid;
    bool  foe_weapon_slow;
} brain_input_t;

typedef struct {
    float stick_x, stick_y;
    float trim;          /* rotates the heading; 0 without an LED sighting */
    bool  attack;
    /* Motors off for a moment. Tyres that are spinning the robot up can't also
     * stop a slide: coasting, it stops in half the distance. */
    bool  brake;
} brain_output_t;

typedef enum { MOVE_NONE = 0, MOVE_RECOVER, MOVE_STRIKE, MOVE_SLIP, MOVE_WAIT,
               MOVE_CIRCLE, MOVE_LOST } move_t;

typedef struct {
    float x, y, vx, vy;
    double seen;         /* time of the last sighting used */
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
    float waited;
    double last;
    double swapped_since; /* 0 when the names given match the tracks */
    float spin;
    double spin_seen;
    float fast_spin;     /* recent peak, to notice hits */
    double stunned_until;
    float front;         /* best guess of the foe's heading */
    double front_seen;
    float led;           /* smoothed */
    double led_seen;
} brain_t;

void brain_init(brain_t *b, const brain_config_t *c);

/* Call at 50 to 200 Hz, with or without new sightings. */
brain_output_t brain_step(brain_t *b, const brain_input_t *in);

/* ---- shared with the simulator's simpler drivers ---- */

typedef struct { float x, y; } brain_vec_t;

/* Stick to travel along the unit vector `dir` at `want` (0 to 1, full stick is
 * worth about 1 m/s), given where the robot is and how it is moving. It eases
 * off towards a wall from `room` metres out. */
brain_vec_t brain_stick(brain_vec_t dir, float want, brain_vec_t pos, brain_vec_t vel,
                        float half, float room);
#define BRAIN_WALL_ROOM 0.35f

/* Which way round to circle something in direction `to`: `side` unless that
 * runs into a wall and the other way does not. +1 is counter-clockwise. */
float brain_side(float side, brain_vec_t to, brain_vec_t pos, float half);
