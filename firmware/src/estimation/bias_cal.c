#include "bias_cal.h"

#include <math.h>
#include <string.h>

/* Slow EMA gain once locked (~0.5 s time constant at 2 kHz). */
#define BIAS_EMA_ALPHA 0.001f

void bias_cal_init(bias_cal_t *c) {
    memset(c, 0, sizeof *c);
}

static bool sample_is_quiet(const bias_cal_t *c, const mat_t *z) {
    float gz = mat_get(z, MEAS_A_GYRO, 0);
    float ref_gz = c->locked ? (gz - c->offset[MEAS_A_GYRO]) : gz;
    float gyro_lim = c->locked ? BIAS_CAL_ZUPT_GYRO_RADS : BIAS_CAL_GYRO_MAX_RADS;
    if (fabsf(ref_gz) > gyro_lim) return false;

    if (!c->has_prev) return true;

    if (fabsf(gz - c->prev[MEAS_A_GYRO]) > BIAS_CAL_GYRO_DELTA_MAX) return false;
    if (fabsf(mat_get(z, MEAS_A_RADIAL, 0) - c->prev[MEAS_A_RADIAL]) > BIAS_CAL_ACCEL_DELTA_MAX) {
        return false;
    }
    if (fabsf(mat_get(z, MEAS_A_TANGENTIAL, 0) - c->prev[MEAS_A_TANGENTIAL]) > BIAS_CAL_ACCEL_DELTA_MAX) {
        return false;
    }
    return true;
}

bool bias_cal_update(bias_cal_t *c, const mat_t *z, bool armed) {
    bool quiet = !armed && sample_is_quiet(c, z);

    for (int i = 0; i < MEAS_DIM; i++) {
        c->prev[i] = mat_get(z, i, 0);
    }
    c->has_prev = true;

    if (!quiet) {
        if (!c->locked) {
            c->quiet_count = 0;
            memset(c->sum, 0, sizeof c->sum);
        }
        c->stationary = false;
        return false;
    }

    if (!c->locked) {
        for (int i = 0; i < MEAS_DIM; i++) {
            c->sum[i] += mat_get(z, i, 0);
        }
        c->quiet_count++;
        if (c->quiet_count >= BIAS_CAL_LOCK_SAMPLES) {
            float inv = 1.0f / (float)c->quiet_count;
            for (int i = 0; i < MEAS_DIM; i++) {
                c->offset[i] = c->sum[i] * inv;
            }
            c->locked = true;
            c->stationary = true;
        }
        return c->stationary;
    }

    /* Locked and still disarmed + quiet: gently track slow thermal drift. */
    for (int i = 0; i < MEAS_DIM; i++) {
        c->offset[i] += BIAS_EMA_ALPHA * (mat_get(z, i, 0) - c->offset[i]);
    }
    c->stationary = true;
    return true;
}

void bias_cal_apply(const bias_cal_t *c, mat_t *z) {
    if (!c->locked) return;
    for (int i = 0; i < MEAS_DIM; i++) {
        mat_set(z, i, 0, mat_get(z, i, 0) - c->offset[i]);
    }
}

bool bias_cal_is_locked(const bias_cal_t *c) { return c->locked; }
bool bias_cal_is_stationary(const bias_cal_t *c) { return c->stationary; }
