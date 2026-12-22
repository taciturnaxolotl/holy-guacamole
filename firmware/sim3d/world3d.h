#pragma once

/*
 * The robot in three dimensions, for what the flat simulator leaves out: being
 * thrown, tipped and turned over. MuJoCo does the bodies and contacts; the
 * heading filter and drive control are the firmware's own, fed by simulated
 * IMUs. arena.xml describes the bodies.
 */

#include "app/control_loop.h"
#include "estimation/ekf.h"

#include <mujoco/mujoco.h>
#include <stdbool.h>

#define TICK_S 0.0005

typedef struct {
    mjModel *m;
    mjData *d;
    app_config_t cfg;
    app_state_t state;
    ekf_t ekf;
    heading_estimate_t est;
    bool power;            /* false = every motor off */
    bool never_flips;      /* steer as if always upright, as the firmware once did */

    float duty[2], amps[2], ceil[2], volts;
    float led_error;       /* the heading LED's dot against straight ahead, rad */
    float shown_prev;

    double tyre_mu;
    int melty_q, melty_v, foe_q, foe_v, weapon_q, weapon_v, wheel_v[2], foe_wheel_v[2], tyre_geom[2], floor_geom;
    double weapon_target;  /* rad/s */
} world3d_t;

/* Returns false, with a message on stderr, if the model does not load. */
bool world3d_init(world3d_t *w, const char *xml, double tyre_mu);
void world3d_free(world3d_t *w);

/* Everything back to its start and switched on. */
void world3d_reset(world3d_t *w);
/* No walls and no opponent, until the next reset. */
void world3d_open_floor(world3d_t *w);

/* Place the melty at (x, y) spinning at `rpm`, turned to `heading`, upside down
 * or not. */
void world3d_place(world3d_t *w, double x, double y, double rpm, double heading,
                   bool inverted);
/* Turn the melty over where it is, spinning the same way seen from above. */
void world3d_turn_over(world3d_t *w);
/* Place the opponent at (x, y) facing `heading`, with its weapon at `share` of
 * full speed, moving forwards at `speed`. */
void world3d_place_foe(world3d_t *w, double x, double y, double heading, double share,
                       double speed);

/* One firmware tick. The opponent drives straight at `foe_speed`. With
 * auto_trim, a driver keeps the LED ahead. */
void world3d_tick(world3d_t *w, float stick_x, float stick_y, bool auto_trim,
                  double foe_speed);

double world3d_rpm(const world3d_t *w);       /* about the vertical, seen from above */
double world3d_up(const world3d_t *w);        /* 1 upright, -1 on its back */
bool world3d_pressed(const world3d_t *w);     /* anything touching but tyres on the floor */
