#pragma once

/*
 * Stationary 7-channel zero-offset calibration and disarmed ZUPT.
 *
 * At rest, the H3LIS331DL tangential accelerometers can have 0.3-1.5 g of
 * zero-g offset and the LSM6DSV320X gyro a few dps of zero-rate bias.
 * Without removing them, the tangential offset drives EKF alpha and leaks
 * into theta (~3-5 deg/s stationary drift even while omega reads 0).
 *
 * Calibration only accumulates while disarmed and quiet (small gyro rate
 * and small sample-to-sample change), so carrying or bumping the robot
 * before a match cannot poison the offsets. Once locked, offsets slowly
 * track while still disarmed and quiet, and freeze the instant the robot
 * arms or moves.
 */

#include <stdbool.h>
#include <stdint.h>

#include "estimation/meas_model.h"
#include "math/linalg.h"

/* Required consecutive quiet ticks for initial lock (~0.25 s at 2 kHz). */
#define BIAS_CAL_LOCK_SAMPLES    500u

/* Quietness gates (SI units: rad/s for gyro, m/s^2 for IMU-A accel).
 * Only IMU-A (LSM6DSV320X) is used to detect quietness: the outer
 * H3LIS331DL (+/-400 g, 780 Hz LPF) has +/-20 m/s^2 wideband noise at rest,
 * while IMU-A sits within ~0.5 m/s^2 and 0.0024 rad/s. All 7 channels are
 * still averaged and bias-subtracted once locked. */
#define BIAS_CAL_GYRO_MAX_RADS   0.25f   /* ~14 deg/s raw gyro ceiling */
#define BIAS_CAL_GYRO_DELTA_MAX  0.10f   /* ~5.7 deg/s tick-to-tick */
#define BIAS_CAL_ACCEL_DELTA_MAX 3.0f    /* ~0.3 g tick-to-tick on IMU-A */

/* After lock, ZUPT holds when |gyro_corrected| is below this ceiling. */
#define BIAS_CAL_ZUPT_GYRO_RADS  0.05f   /* ~2.9 deg/s */

typedef struct {
    float    offset[MEAS_DIM];
    float    sum[MEAS_DIM];
    float    prev[MEAS_DIM];
    uint32_t quiet_count;
    bool     has_prev;
    bool     locked;
    bool     stationary;
} bias_cal_t;

void bias_cal_init(bias_cal_t *c);

/* Feed one raw SI measurement vector z and current arm state.
 * Updates stationary state and (when disarmed & quiet) the offsets.
 * Returns true if the robot is currently stationary and disarmed (ZUPT). */
bool bias_cal_update(bias_cal_t *c, const mat_t *z, bool armed);

/* Subtract the current offsets from z in place. No-op until locked. */
void bias_cal_apply(const bias_cal_t *c, mat_t *z);

bool bias_cal_is_locked(const bias_cal_t *c);
bool bias_cal_is_stationary(const bias_cal_t *c);
