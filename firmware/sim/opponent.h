#pragma once

/*
 * A simple opponent for the simulator: a rectangular robot with tank-style
 * drive and, optionally, a wedge or a spinning weapon on its front.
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
    OPP_WEDGE,         /* gets under you, shoves you at the walls */
    OPP_BAR,           /* horizontal spinner: slow to spin up, hits hard */
    OPP_DRUM,          /* small fast vertical drum, keeps its front on you */
    OPP_KIND_COUNT
} opponent_kind_t;

typedef enum { WEAPON_NONE = 0, WEAPON_VERTICAL, WEAPON_BAR } weapon_t;

typedef struct {
    opponent_kind_t kind;
    weapon_t weapon_type;
    bool  wedge;            /* front slides under and takes load off tyres */
    bool  careful;          /* creeps in on a fast spinner */
    bool  lifter;           /* has an arm to lift with: see opponent_lift() */
    bool  all_round;        /* its weapon goes all the way round, so it has no front */
    float mass_kg, inertia;
    float half_l, half_w;   /* half length (along heading) and half width */
    float mu;               /* wheel grip */
    float top_speed;        /* m/s */
    float top_turn;         /* rad/s */
    float weapon_j;         /* stored energy at speed; 0 = no weapon */
    float weapon_tau_s;     /* spin-up time constant */
    float weapon_teeth_hz;  /* teeth passing per second at full speed */
    float stun_s_per_j;     /* drive lost per joule of a hard hit: thrown,
                             * landing, facing the wrong way */

    float x, y, vx, vy;     /* world */
    float heading, omega;
    float weapon;           /* fraction of full weapon speed */
    float weapon_wait;      /* s until it can bite again */
    float stun_left;

    float cmd_speed, cmd_turn;
    float turn_fix;         /* the driver's: extra stick to turn as meant */
    float stuck_s, unstick_s, unstick_speed;
    float lift_s, lower_s;  /* arm up for, and down for */
    bool  righting;         /* it is up to get off its back */
} opponent_t;

void opponent_init(opponent_t *o, opponent_kind_t kind);

/* Desired forward speed (m/s) and turn rate (rad/s, CCW). */
void opponent_command(opponent_t *o, float speed, float turn);

/* Built-in driver. target_* is where it believes the melty is (already
 * delayed by the caller), target_v* how it was moving, and target_omega the
 * spin it can see. Call it every dt. */
void opponent_steer(opponent_t *o, float target_x, float target_y,
                    float target_vx, float target_vy,
                    float target_omega, float arena_half, float dt);

/* Should the arm be up? Lifts a target that is on its scoop, lets it down once it
 * has gone or after a while. On its back it stands itself on end with the arm
 * and reverses, which tips it over the right way: call it after opponent_steer(),
 * whose command it then replaces. */
bool opponent_lift(opponent_t *o, float target_x, float target_y, bool on_its_back, float dt);

/* Advance drive and weapon by dt. Contacts are the plant's job. */
void opponent_step(opponent_t *o, float dt);
