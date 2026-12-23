#pragma once

/*
 * 2D rigid-body plant for the SITL meltybrain simulator.
 *
 * Top-down view, gravity only as tyre load. The robot has a planar pose and
 * two driven wheels at +/-r_w on the body x-axis: wheel A at -x, wheel B at
 * +x, both pushing in the +spin direction (counter-clockwise), or both the
 * other way with spin_dir = -1.
 *
 *   battery -> ESC (lag, current limit) -> motor (KV, resistance)
 *           -> wheel (own inertia) -> tyre (slip and grip limit) -> chassis
 *
 * Top speed, spin-up time, translation speed and the delay between a
 * throttle command and the push all come out of that chain. None of them is
 * set directly. The tyre force is one vector per wheel, so grip spent on
 * spinning up is not available for translating, and the sideways scrub of
 * the wheels is what slows a translating melty down.
 *
 * Walls and an optional opponent (opponent.h) are hit by the round body and
 * by the two weapon teeth as rigid point impulses. No physics engine: the
 * plant is deterministic, and all constants live in plant_params_t.
 *
 * Not modelled: anything out of plane. A real hit also lifts or tips the
 * robots, which costs grip and time that this plant does not charge.
 */

#include <stdint.h>
#include "math/linalg.h"
#include "imu_synth.h"
#include "opponent.h"

typedef struct plant plant_t;

/* Physics step inside plant_step(). At 4000 rpm the body turns 1.2 deg and a
 * tooth tip moves 1.9 mm in one step. */
#define PLANT_SUBSTEP_S 0.00005f

typedef struct {
    /* Body */
    float mass_kg;
    float inertia;          /* kg m^2 about the spin axis, wheels excluded */
    float body_radius_m;    /* ring outer radius: smooth contact */
    float tip_radius_m;     /* tooth tip radius */

    /* Drivetrain */
    float spin_dir;         /* +1: the motors turn it counter-clockwise, -1: clockwise */
    float motor_offset_m;   /* r_w: wheel centre from the spin axis */
    float wheel_radius_m;
    float wheel_inertia;    /* kg m^2: motor rotor + hub + tread */
    float motor_kv;         /* rpm per volt */
    float motor_r;          /* ohm: motor + ESC + leads */
    float motor_i0;         /* A: no-load current */
    float current_limit_a;  /* ESC limit per motor, on the battery side. AM32
                             * averages the current over about 50 ms and lowers
                             * a duty ceiling, so it does not see the push and
                             * pull within one turn. */
    float phase_limit_a;    /* most a motor winding will ever see */
    float esc_tau_s;        /* command-to-duty lag of DSHOT + ESC only. The
                             * wheel and motor add their own lag on top. */

    /* Battery */
    float batt_v;           /* open-circuit volts, full */
    float batt_v_empty;     /* open-circuit volts at batt_mah used */
    float batt_mah;
    float batt_r;           /* ohm, pack + wiring */

    /* Floor / arena */
    float tyre_mu;          /* peak grip */
    float tyre_stiffness;   /* 1/slip: how sharply grip builds with slip */
    float rolling_resist;   /* fraction of the wheel load */
    float windage;          /* N m per (rad/s)^2 */
    float arena_half_m;     /* arena half-extent (square) */

    /* Contact */
    float wall_restitution;
    float wall_mu;          /* steel on polycarbonate, or ring on opponent */
    float tooth_mu;         /* tooth on opponent: digs in */
} plant_params_t;

/* Fill p with defaults for the v3.4h robot; docs/firmware.md section 5 gives
 * the source of each number and says which are guesses. */
void plant_params_default(plant_params_t *p);

/* Create with default params / with explicit params. seed drives the IMU
 * noise PRNG. */
plant_t *plant_create(uint64_t seed);
plant_t *plant_create_params(uint64_t seed, const plant_params_t *params);
void     plant_destroy(plant_t *p);

/* Reset the robot to arena centre, at rest, full battery (params and
 * opponent unchanged). */
void plant_reset(plant_t *p);

/* Put an opponent in the arena, or remove it with NULL. The plant steps and
 * collides it; the caller owns it and steers it with opponent_command(). */
void plant_set_opponent(plant_t *p, opponent_t *o);

/* Advance the physics by dt seconds under the two motor throttles
 * (each [0,1]). */
void plant_step(plant_t *p, float throttle_a, float throttle_b, float dt);

/* Instantaneously add domega to the spin, wheels included (scenarios). */
void plant_kick_omega(plant_t *p, float domega);

/* Instantaneously add a world-frame velocity, as a hit would. The IMU sees
 * it as acceleration on the next read. */
void plant_kick_velocity(plant_t *p, float dvx, float dvy);

/* Directly set position and velocity (scenario setup). The IMU does not see
 * the velocity change. */
void plant_set_pose(plant_t *p, float x, float y, float vx, float vy);

/* Access the synthetic-IMU model to toggle error sources per scenario. */
imu_synth_t *plant_synth(plant_t *p);

/* Fill the SI measurement vector the IMU array would report right now. The
 * accelerations are averages since the previous read, as the sensors'
 * low-pass filters give. dt is the tick period. */
void plant_read_imu(plant_t *p, mat_t *z, float dt);

/* What the last contacts did. Energies are the kinetic energy that a contact
 * destroyed, which is what bends parts. */
typedef struct {
    float tooth_j;      /* teeth into the opponent */
    float body_j;       /* ring or body against the opponent */
    float wall_j;       /* teeth and ring into walls */
    float opp_weapon_j; /* the opponent's weapon into this robot */
    int   tooth_hits;   /* tooth contacts with the opponent */
} plant_contacts_t;

/* Totals since the previous call, then cleared. */
plant_contacts_t plant_take_contacts(plant_t *p);

/* True-state accessors for visualization and scoring. */
float plant_true_heading(const plant_t *p);   /* rad, wrapped [0,2pi) */
float plant_true_omega(const plant_t *p);     /* rad/s */
float plant_true_alpha(const plant_t *p);     /* rad/s^2, over the last step */
void  plant_position(const plant_t *p, float *x, float *y);  /* metres */
void  plant_velocity(const plant_t *p, float *vx, float *vy); /* m/s */
void  plant_wheel_rpm(const plant_t *p, float *a, float *b);  /* motor rpm */
float plant_wheel_slip(const plant_t *p);     /* worst wheel, m/s */
float plant_battery_volts(const plant_t *p);  /* under load */
float plant_battery_mah(const plant_t *p);    /* used so far */
float plant_arena_size(const plant_t *p);     /* arena half-extent, metres */
float plant_body_radius(const plant_t *p);
float plant_tip_radius(const plant_t *p);
