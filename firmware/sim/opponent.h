#pragma once

/*
 * A simple opponent for the simulator: a rectangular robot with tank-style
 * drive and, optionally, a vertical spinner on its front.
 *
 * Its drive accelerates towards a commanded speed and turn rate under a grip
 * limit, and resists being pushed sideways. The weapon is reduced to its
 * effect: when it is up to speed and touches the melty it spends its energy
 * on it. opponent_steer() is a built-in driver with human-like delay; any
 * other code can call opponent_command() instead.
 */

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OPP_RAMMER = 0,    /* drives at you all match */
    OPP_VERT,          /* same, with a vertical spinner on the front */
    OPP_PATIENT,       /* keeps away while you are fast, comes in when slow */
    OPP_STILL,         /* does not drive: a punching bag */
    OPP_KIND_COUNT
} opponent_kind_t;

typedef struct {
    opponent_kind_t kind;
    float mass_kg, inertia;
    float half_l, half_w;   /* half length (along heading) and half width */
    float mu;               /* wheel grip */
    float top_speed;        /* m/s */
    float top_turn;         /* rad/s */
    float weapon_j;         /* stored energy at speed; 0 = no weapon */
    float weapon_tau_s;     /* spin-up time constant */
    float stun_s_per_j;     /* drive lost per joule of a hard hit: thrown,
                             * landing, facing the wrong way */

    float x, y, vx, vy;     /* world */
    float heading, omega;
    float weapon;           /* fraction of full weapon speed */
    float stun_left;

    float cmd_speed, cmd_turn;
} opponent_t;

void opponent_init(opponent_t *o, opponent_kind_t kind);

/* Desired forward speed (m/s) and turn rate (rad/s, CCW). */
void opponent_command(opponent_t *o, float speed, float turn);

/* Built-in driver. target_* is where it believes the melty is (already
 * delayed by the caller) and target_omega the spin it can see. */
void opponent_steer(opponent_t *o, float target_x, float target_y,
                    float target_omega, float arena_half);

/* Advance drive and weapon by dt. Contacts are the plant's job. */
void opponent_step(opponent_t *o, float dt);
