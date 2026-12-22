#pragma once

/*
 * Accelerometer calibration from the heading LED.
 *
 * The heading LED flashes once per ESTIMATED revolution, so if the estimated
 * spin speed is slightly wrong the dot creeps round. The driver trims the
 * speed until the dot stands still; at that moment the estimated omega is the
 * true one, and each accelerometer's correction factor is
 *
 *     factor = omega^2 * r / raw_radial
 *
 * One saved point holds that factor for all three chips at one speed. Up to
 * SPIN_CAL_MAX_POINTS points are interpolated by accel_cal. The factor also
 * absorbs scale and mounting-radius errors, not just nonlinearity.
 *
 * Pure logic, no pico headers. Everything here runs on core 0, which owns
 * the estimator and the accel_cal tables. Flash storage is in cal_store.
 */

#include <stdbool.h>
#include <stdint.h>

#include "estimation/accel_cal.h"
#include "math/linalg.h"

#define SPIN_CAL_MAX_POINTS ACCEL_CAL_MAX_POINTS

/* Below this the gyro is not railed and overrides the accelerometers, so the
 * LED says nothing about them. The gyro is dropped above ~68 rad/s. */
#define SPIN_CAL_MIN_OMEGA 80.0f

/* Speed trim at full stick, as a fraction of omega per second. The response
 * is cubic: a small push is a fine adjustment. For scale, 0.1% of omega is
 * about 16 deg/s of LED creep at 2750 rpm. */
#define SPIN_CAL_TRIM_RATE 0.02f
#define SPIN_CAL_TRIM_MAX  0.15f

/* Samples averaged per saved point (0.5 s at 2 kHz). */
#define SPIN_CAL_AVG_SAMPLES 1000u

/* A save within this fraction of an existing point's speed replaces it. */
#define SPIN_CAL_SAME_SPEED 0.08f

typedef struct {
    float omega;                      /* rad/s, positive */
    float raw_g[ACCEL_CAL_IMUS];      /* mean radial reading */
    float factor[ACCEL_CAL_IMUS];     /* 0 = chip was railed, no data */
} spin_cal_point_t;

typedef struct {
    uint32_t         count;
    spin_cal_point_t points[SPIN_CAL_MAX_POINTS];   /* sorted by omega */
} spin_cal_table_t;

typedef enum {
    SPIN_CAL_IDLE = 0,
    SPIN_CAL_SAVED,
    SPIN_CAL_REJECTED,   /* too slow, speed changing, or a chip disagrees */
} spin_cal_result_t;

typedef struct {
    spin_cal_table_t table;
    float    trim;                    /* omega multiplier, 1 = none */
    bool     capturing;
    uint32_t n;
    double   sum_w2;
    double   sum_raw[ACCEL_CAL_IMUS]; /* m/s^2 */
    float    w_min, w_max;
    bool     railed[ACCEL_CAL_IMUS];
} spin_cal_t;

/* Start with no points and no trim, and clear the accel_cal tables. */
void spin_cal_init(spin_cal_t *c);

/* Install a table (e.g. from flash). Returns false and changes nothing if it
 * is malformed. */
bool spin_cal_load(spin_cal_t *c, const spin_cal_table_t *t);

/* Forget every point. */
void spin_cal_clear(spin_cal_t *c);

/* Move the live trim. stick in [-1, 1]; positive speeds the estimate up.
 * Pass active = false outside calibration to drop an unsaved trim. */
void spin_cal_trim(spin_cal_t *c, bool active, float stick, float dt);

/* Begin averaging a point at the current speed. */
void spin_cal_begin_save(spin_cal_t *c);

/* Call once per sensor tick, after the estimator. z is the bias-corrected
 * measurement BEFORE accel_cal; omega is this tick's estimate. */
spin_cal_result_t spin_cal_feed(spin_cal_t *c, const mat_t *z, float omega);
