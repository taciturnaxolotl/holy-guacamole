#pragma once

/*
 * Reduced heading EKF: state x = [theta, omega, alpha].
 *
 * Predict: constant-alpha kinematic model.
 *   theta += omega*dt + 0.5*alpha*dt^2
 *   omega += alpha*dt
 *   alpha  = alpha            (driven only by process noise)
 *
 * Update: fuses the 3-IMU radial/tangential accelerometer readings and
 * the inner gyro (see meas_model.h). Uses Joseph-form covariance update
 * for float32 numerical robustness, and inflates measurement noise on
 * saturated outer-sensor channels so railed readings don't pull omega.
 *
 * All state is held in the ekf_t struct; no globals, no allocation.
 */

#include "math/linalg.h"
#include "meas_model.h"

/* Working matrices for predict/update. Kept in the struct rather than on the
 * stack: the RP2350 puts each core's stack in a 4 KB SCRATCH bank
 * (PICO_STACK_SIZE defaults to 2 KB). */
typedef struct {
    mat_t F, FP, FPFt;                        /* predict */
    mat_t h, H;                               /* update */
    mat_t A, AP, term1, term2;                /* per-row Joseph form */
} ekf_scratch_t;

typedef struct {
    mat_t x;   /* state, ST_DIM x 1 */
    mat_t P;   /* covariance, ST_DIM x ST_DIM */

    /* Process noise (per-state variance rates). */
    float q_theta;
    float q_omega;
    float q_alpha;

    /* Base measurement noise variances. */
    float r_accel;   /* per accelerometer axis */
    float r_gyro;    /* gyro Z */

    /* Factor by which R is multiplied for a saturated channel. */
    float sat_inflation;

    /* Samples in a row in which the railed gyro disagreed with omega's sign,
     * and how far theta has turned meanwhile. */
    int   sign_against;
    float turned_against;

    ekf_scratch_t scratch;
} ekf_t;

/* Initialize with sensible defaults and a given starting omega guess
 * (rad/s; use 0 for spinup from rest). Covariance starts diagonal-large. */
void ekf_init(ekf_t *e, float omega0);

/* Prediction step over dt seconds. */
void ekf_predict(ekf_t *e, float dt);

/* Measurement update. z is MEAS_DIM x 1 in SI units (m/s^2, rad/s).
 * Saturated radial channels are automatically down-weighted. */
void ekf_update(ekf_t *e, const mat_t *z);

/* Zero-velocity update: clamp omega and alpha to 0 without advancing theta. */
void ekf_zupt(ekf_t *e);

/* Convenience accessors. */
float ekf_theta(const ekf_t *e);
float ekf_omega(const ekf_t *e);
float ekf_alpha(const ekf_t *e);

/* Wrap heading into [0, 2*pi). */
float ekf_heading_wrapped(const ekf_t *e);
