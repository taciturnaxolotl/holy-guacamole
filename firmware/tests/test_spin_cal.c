/*
 * Heading-LED calibration, end to end: the real estimator and controller on
 * the simulated robot, with a scripted driver who sees only the LED dot (the
 * true heading each time the estimate completes a turn) and moves the trim.
 * Also the point table, its flash image, and the speed-dependent drive lead.
 */

#include "test_assert.h"

#include "app/control_loop.h"
#include "estimation/cal_image.h"
#include "estimation/ekf.h"
#include "estimation/heading_ekf.h"
#include "estimation/imu_geom.h"
#include "estimation/meas_model.h"
#include "estimation/spin_cal.h"
#include "plant.h"

#include <math.h>
#include <string.h>

#define DT 0.0005f   /* the firmware's 2 kHz sensor tick */
#define PI_F 3.14159265f
#define DEG (180.0f / PI_F)
#define RPM(w) ((w) * 60.0f / (2.0f * PI_F))

static float wrap_pi(float a) {
    while (a > PI_F) a -= 2.0f * PI_F;
    while (a < -PI_F) a += 2.0f * PI_F;
    return a;
}

typedef struct {
    plant_t *p;
    ekf_t e;
    app_config_t cfg;
    app_state_t state;
    app_command_t cmd;
    spin_cal_t cal;
    heading_estimate_t est;
    spin_cal_result_t last;
} rig_t;

static void rig_init(rig_t *r, uint64_t seed) {
    memset(r, 0, sizeof *r);
    r->p = plant_create(seed);
    plant_synth(r->p)->enable_nonlinearity = true;
    ekf_init(&r->e, 0.0f);
    app_config_default(&r->cfg);
    r->cmd.armed = true;
    r->cmd.mode = DRIVE_MODE_SPIN;
    spin_cal_init(&r->cal);
}

static void rig_tick(rig_t *r, float stick) {
    mat_t z;
    plant_read_imu(r->p, &z, DT);
    r->est = heading_ekf_step(&r->e, &z, DT);
    spin_cal_trim(&r->cal, true, stick, DT);
    spin_cal_result_t res = spin_cal_feed(&r->cal, &z, r->est.omega);
    if (res != SPIN_CAL_IDLE) r->last = res;
    app_motors_t m = app_control_tick(&r->cfg, &r->cmd, &r->est, &r->state, DT);
    plant_step(r->p, m.throttle_a, m.throttle_b, DT);
}

/* LED creep in rad/s over `secs`: how fast the estimate runs ahead of truth.
 * The dot moves the opposite way to a positive value. */
static float creep(rig_t *r, float stick, float secs) {
    float err = wrap_pi(r->est.heading - plant_true_heading(r->p));
    float total = 0.0f;
    int n = (int)(secs / DT);
    for (int i = 0; i < n; i++) {
        rig_tick(r, stick);
        float now = wrap_pi(r->est.heading - plant_true_heading(r->p));
        total += wrap_pi(now - err);
        err = now;
    }
    return total / secs;
}

/* Settle at a throttle, chase the dot, press save. */
static void calibrate_at(rig_t *r, float throttle) {
    r->cmd.base = throttle;
    for (int i = 0; i < (int)(4.0f / DT); i++) rig_tick(r, 0.0f);
    float stick = 0.0f;
    for (int i = 0; i < 80; i++) {
        float c = creep(r, stick, 0.25f);
        /* Estimate ahead of truth: slow it down. */
        float rel = -c / plant_true_omega(r->p);
        stick = cbrtf(rel / (SPIN_CAL_TRIM_RATE * 0.5f));
        if (stick > 1.0f) stick = 1.0f;
        if (stick < -1.0f) stick = -1.0f;
    }
    r->last = SPIN_CAL_IDLE;
    spin_cal_begin_save(&r->cal);
    for (unsigned i = 0; i < SPIN_CAL_AVG_SAMPLES + 5u; i++) rig_tick(r, 0.0f);
}

static void test_calibration_stops_the_creep(void) {
    const float throttles[] = { 0.25f, 0.35f, 0.45f, 0.55f, 0.65f, 0.75f };
    const int n = (int)(sizeof throttles / sizeof throttles[0]);
    float before[6];

    rig_t r;
    rig_init(&r, 0xCA1);
    for (int i = 0; i < n; i++) {
        r.cmd.base = throttles[i];
        for (int k = 0; k < (int)(4.0f / DT); k++) rig_tick(&r, 0.0f);
        before[i] = creep(&r, 0.0f, 2.0f) * DEG;
    }
    for (int i = 0; i < n; i++) {
        calibrate_at(&r, throttles[i]);
        ASSERT_TRUE(r.last == SPIN_CAL_SAVED);
        ASSERT_NEAR(r.cal.trim, 1.0f, 1e-6f);
    }
    ASSERT_TRUE(r.cal.table.count == (uint32_t)n);

    /* Reload through the flash image, as after a battery swap. */
    cal_image_t img;
    cal_image_pack(&img, &r.cal.table);
    ASSERT_TRUE(cal_image_valid(&img));
    spin_cal_init(&r.cal);
    ASSERT_TRUE(spin_cal_load(&r.cal, &img.table));

    printf("\n  LED creep before and after calibration (deg/s):\n");
    for (int i = 0; i < n; i++) {
        r.cmd.base = throttles[i];
        for (int k = 0; k < (int)(4.0f / DT); k++) rig_tick(&r, 0.0f);
        float after = creep(&r, 0.0f, 2.0f) * DEG;
        printf("    %4.0f rpm: %8.1f -> %6.1f\n",
               (double)RPM(plant_true_omega(r.p)), (double)before[i], (double)after);
        ASSERT_TRUE(fabsf(after) < 5.0f);
        ASSERT_TRUE(fabsf(after) < 0.2f * fabsf(before[i]) || fabsf(before[i]) < 5.0f);
    }
    /* Between saved points, where the table interpolates. */
    const float between[] = { 0.40f, 0.60f };
    for (int i = 0; i < 2; i++) {
        r.cmd.base = between[i];
        for (int k = 0; k < (int)(4.0f / DT); k++) rig_tick(&r, 0.0f);
        float c = creep(&r, 0.0f, 2.0f) * DEG;
        printf("    %4.0f rpm (between points): %6.1f\n",
               (double)RPM(plant_true_omega(r.p)), (double)c);
        ASSERT_TRUE(fabsf(c) < 15.0f);
    }
    plant_destroy(r.p);
}

static void test_save_rejected_when_slow_or_changing(void) {
    rig_t r;
    rig_init(&r, 7);
    spin_cal_begin_save(&r.cal);   /* standing still, then spinning up */
    r.cmd.base = 0.5f;
    for (unsigned i = 0; i < SPIN_CAL_AVG_SAMPLES + 5u; i++) rig_tick(&r, 0.0f);
    ASSERT_TRUE(r.last == SPIN_CAL_REJECTED);
    ASSERT_TRUE(r.cal.table.count == 0);
    plant_destroy(r.p);
}

static void feed_point(spin_cal_t *c, float w, float scale) {
    mat_t z;
    mat_zero(&z, MEAS_DIM, 1);
    mat_set(&z, MEAS_A_RADIAL, 0, w * w * imu_geom[0].radius_m * scale);
    mat_set(&z, MEAS_B_RADIAL, 0, w * w * imu_geom[1].radius_m * scale);
    mat_set(&z, MEAS_C_RADIAL, 0, w * w * imu_geom[2].radius_m * scale);
    spin_cal_begin_save(c);
    for (unsigned i = 0; i < SPIN_CAL_AVG_SAMPLES; i++) spin_cal_feed(c, &z, w);
}

static void test_table_replaces_and_stays_sorted(void) {
    spin_cal_t c;
    spin_cal_init(&c);
    feed_point(&c, 300.0f, 0.96f);
    feed_point(&c, 150.0f, 0.99f);
    feed_point(&c, 305.0f, 0.95f);   /* same speed: replaces the first */
    ASSERT_TRUE(c.table.count == 2);
    ASSERT_NEAR(c.table.points[0].omega, 150.0f, 0.1f);
    ASSERT_NEAR(c.table.points[1].omega, 305.0f, 0.1f);
    ASSERT_NEAR(c.table.points[1].factor[1], 1.0f / 0.95f, 1e-3f);

    spin_cal_clear(&c);
    for (int i = 0; i < 12; i++) feed_point(&c, 90.0f * powf(1.12f, (float)i), 0.97f);
    ASSERT_TRUE(c.table.count == SPIN_CAL_MAX_POINTS);
    for (uint32_t i = 1; i < c.table.count; i++) {
        ASSERT_TRUE(c.table.points[i].omega > c.table.points[i - 1].omega);
    }
    /* A chip reading half of what it should is a fault, not a calibration. */
    uint32_t count = c.table.count;
    feed_point(&c, 200.0f, 0.5f);
    ASSERT_TRUE(c.table.count == count);
    spin_cal_init(&c);
}

static void test_bad_flash_is_ignored(void) {
    cal_image_t img;
    memset(&img, 0xFF, sizeof img);
    ASSERT_TRUE(!cal_image_valid(&img));   /* erased flash */

    spin_cal_t c;
    spin_cal_init(&c);
    feed_point(&c, 250.0f, 0.97f);
    cal_image_pack(&img, &c.table);
    ASSERT_TRUE(cal_image_valid(&img));
    ((uint8_t *)&img)[20] ^= 1u;
    ASSERT_TRUE(!cal_image_valid(&img));

    spin_cal_table_t t = c.table;
    t.count = 99;
    ASSERT_TRUE(!spin_cal_load(&c, &t));
    t = c.table;
    t.points[0].factor[1] = NAN;
    ASSERT_TRUE(!spin_cal_load(&c, &t));
    ASSERT_TRUE(c.table.count == 1);
    spin_cal_init(&c);
}

/* Direction the robot really moves when told to go +x, using true heading so
 * only the drive timing is scored. The motor, wheel and tyre delay the push by
 * more than the firmware's lead, but by about the same extra angle at every
 * speed, which is what drift_phase is for. */
static float drift_direction_error(float base, float spin_dir) {
    plant_params_t pp;
    plant_params_default(&pp);
    pp.arena_half_m = 1000.0f;
    pp.spin_dir = spin_dir;
    plant_t *p = plant_create_params(1, &pp);
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.spin_dir = spin_dir;
    cfg.drift_phase = 0.70f;    /* the constant part, as set on the bench */
    app_state_t s = {0};
    app_command_t k = {0};
    k.armed = true;
    k.mode = DRIVE_MODE_DRIFT;
    k.base = base;
    float x0 = 0.0f, y0 = 0.0f, x, y;
    for (int i = 0; i < 10000; i++) {
        if (i == 8000) {
            plant_position(p, &x0, &y0);
            k.stick_x = 0.4f;
        }
        heading_estimate_t e = { plant_true_heading(p), plant_true_omega(p), 0.0f };
        app_motors_t m = app_control_tick(&cfg, &k, &e, &s, DT);
        plant_step(p, m.throttle_a, m.throttle_b, DT);
    }
    plant_position(p, &x, &y);
    printf("    %4.0f rpm: %+5.1f deg\n", (double)RPM(plant_true_omega(p)),
           (double)(atan2f(y - y0, x - x0) * DEG));
    plant_destroy(p);
    return atan2f(y - y0, x - x0) * DEG;
}

static void test_drive_lead_follows_speed(void) {
    printf("\n  direction error, constant part removed with drift_phase:\n");
    const float bases[] = { 0.30f, 0.45f, 0.65f, 0.75f };
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(fabsf(drift_direction_error(bases[i], SPIN_CCW)) < 15.0f);
        ASSERT_TRUE(fabsf(drift_direction_error(bases[i], SPIN_CW)) < 15.0f);
    }
}

int main(void) {
    RUN_TEST(test_calibration_stops_the_creep);
    RUN_TEST(test_save_rejected_when_slow_or_changing);
    RUN_TEST(test_table_replaces_and_stays_sorted);
    RUN_TEST(test_bad_flash_is_ignored);
    RUN_TEST(test_drive_lead_follows_speed);
    return test_report();
}
