#include "estimation/spin_cal.h"

#include "estimation/imu_geom.h"
#include "estimation/meas_model.h"

#include <math.h>
#include <string.h>

/* A correction outside this is a wiring, axis-map or trim mistake. */
#define FACTOR_MIN 0.7f
#define FACTOR_MAX 1.4f

/* Largest speed change allowed while averaging a point. */
#define SPEED_STEADY 0.05f

static const int radial_row[ACCEL_CAL_IMUS] = {
    [ACCEL_CAL_IMU_A] = MEAS_A_RADIAL,
    [ACCEL_CAL_IMU_B] = MEAS_B_RADIAL,
    [ACCEL_CAL_IMU_C] = MEAS_C_RADIAL,
};

/* Written so that NaN fails. */
static bool factor_ok(float f) { return f >= FACTOR_MIN && f <= FACTOR_MAX; }

static void rebuild_tables(const spin_cal_table_t *t) {
    accel_cal_clear();
    for (uint32_t p = 0; p < t->count; p++) {
        for (int i = 0; i < ACCEL_CAL_IMUS; i++) {
            if (t->points[p].factor[i] > 0.0f) {
                accel_cal_add(i, t->points[p].raw_g[i], t->points[p].factor[i]);
            }
        }
    }
}

void spin_cal_init(spin_cal_t *c) {
    memset(c, 0, sizeof *c);
    c->trim = 1.0f;
    accel_cal_set_trim(1.0f);
    accel_cal_clear();
}

bool spin_cal_load(spin_cal_t *c, const spin_cal_table_t *t) {
    if (t->count > SPIN_CAL_MAX_POINTS) return false;
    for (uint32_t p = 0; p < t->count; p++) {
        const spin_cal_point_t *pt = &t->points[p];
        if (!(pt->omega >= SPIN_CAL_MIN_OMEGA) || !isfinite(pt->omega)) return false;
        if (p > 0 && !(pt->omega > t->points[p - 1].omega)) return false;
        for (int i = 0; i < ACCEL_CAL_IMUS; i++) {
            if (pt->factor[i] == 0.0f) continue;
            if (!factor_ok(pt->factor[i])) return false;
            if (!(pt->raw_g[i] > 0.0f) || !isfinite(pt->raw_g[i])) return false;
        }
    }
    c->table = *t;
    rebuild_tables(&c->table);
    return true;
}

void spin_cal_clear(spin_cal_t *c) {
    spin_cal_init(c);
}

void spin_cal_trim(spin_cal_t *c, bool active, float stick, float dt) {
    if (!active) {
        c->trim = 1.0f;
        c->capturing = false;
    } else if (!c->capturing) {   /* hold still while a point is averaged */
        c->trim += SPIN_CAL_TRIM_RATE * stick * stick * stick * dt;
        if (c->trim > 1.0f + SPIN_CAL_TRIM_MAX) c->trim = 1.0f + SPIN_CAL_TRIM_MAX;
        if (c->trim < 1.0f - SPIN_CAL_TRIM_MAX) c->trim = 1.0f - SPIN_CAL_TRIM_MAX;
    }
    /* Centripetal acceleration goes as omega^2. */
    accel_cal_set_trim(c->trim * c->trim);
}

void spin_cal_begin_save(spin_cal_t *c) {
    if (c->capturing) return;
    c->capturing = true;
    c->n = 0;
    c->sum_w2 = 0.0;
    c->w_min = INFINITY;
    c->w_max = 0.0f;
    for (int i = 0; i < ACCEL_CAL_IMUS; i++) {
        c->sum_raw[i] = 0.0;
        c->railed[i] = false;
    }
}

/* Insert sorted by speed, replacing a point at about the same speed. With
 * the table full, the nearest point in speed gives way. */
static void insert_point(spin_cal_table_t *t, const spin_cal_point_t *pt) {
    int nearest = -1;
    float best = INFINITY;
    for (uint32_t p = 0; p < t->count; p++) {
        float d = fabsf(t->points[p].omega - pt->omega) / pt->omega;
        if (d < best) { best = d; nearest = (int)p; }
    }
    if (nearest >= 0 &&
        (best < SPIN_CAL_SAME_SPEED || t->count == SPIN_CAL_MAX_POINTS)) {
        for (uint32_t p = (uint32_t)nearest; p + 1 < t->count; p++) {
            t->points[p] = t->points[p + 1];
        }
        t->count--;
    }
    uint32_t pos = t->count;
    while (pos > 0 && t->points[pos - 1].omega > pt->omega) {
        t->points[pos] = t->points[pos - 1];
        pos--;
    }
    t->points[pos] = *pt;
    t->count++;
}

spin_cal_result_t spin_cal_feed(spin_cal_t *c, const mat_t *z, float omega) {
    if (!c->capturing) return SPIN_CAL_IDLE;

    float w = fabsf(omega);
    bool sat[MEAS_DIM];
    meas_saturation_flags(z, sat);
    c->sum_w2 += (double)w * w;
    if (w < c->w_min) c->w_min = w;
    if (w > c->w_max) c->w_max = w;
    for (int i = 0; i < ACCEL_CAL_IMUS; i++) {
        c->sum_raw[i] += mat_get(z, radial_row[i], 0);
        if (sat[radial_row[i]]) c->railed[i] = true;
    }
    if (++c->n < SPIN_CAL_AVG_SAMPLES) return SPIN_CAL_IDLE;
    c->capturing = false;

    if (!(c->w_min >= SPIN_CAL_MIN_OMEGA)) return SPIN_CAL_REJECTED;
    if (c->w_max - c->w_min > SPEED_STEADY * c->w_max) return SPIN_CAL_REJECTED;

    double w2 = c->sum_w2 / c->n;
    spin_cal_point_t pt = { .omega = (float)sqrt(w2) };
    int usable = 0;
    for (int i = 0; i < ACCEL_CAL_IMUS; i++) {
        if (c->railed[i]) continue;
        double raw = c->sum_raw[i] / c->n;
        /* A chip reading negative or near zero has a wrong axis or sign. */
        if (raw <= 0.0) return SPIN_CAL_REJECTED;
        float factor = (float)(w2 * imu_geom[i].radius_m / raw);
        if (!factor_ok(factor)) return SPIN_CAL_REJECTED;
        pt.raw_g[i] = (float)(raw / G_TO_MS2);
        pt.factor[i] = factor;
        usable++;
    }
    if (usable == 0) return SPIN_CAL_REJECTED;

    /* The new point now carries the trim, so the estimate does not jump. */
    insert_point(&c->table, &pt);
    rebuild_tables(&c->table);
    c->trim = 1.0f;
    accel_cal_set_trim(1.0f);
    return SPIN_CAL_SAVED;
}
