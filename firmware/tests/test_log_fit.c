#include "test_assert.h"
#include "log_fit.h"
#include "log_sim.h"

#include <stdio.h>
#include <string.h>

/* A robot that differs from the defaults in everything the fit can change. */
static plant_params_t other_robot(void) {
    plant_params_t p;
    plant_params_default(&p);
    p.tyre_mu = 1.10f;
    p.tyre_stiffness = 17.0f;
    p.wheel_inertia = 7.2e-6f;
    p.motor_kv = 1055.0f;
    p.motor_r = 0.31f;
    p.motor_i0 = 0.85f;
    p.batt_r = 0.13f;
    p.esc_tau_s = 0.0018f;
    p.rolling_resist = 0.045f;
    p.windage = 1.1e-7f;
    return p;
}

static fit_result_t fit;

static bool found(fit_param_t i, float truth, float tolerance) {
    float miss = fit.v[i].value / truth - 1.0f;
    printf("    %-15s truth %.4g fitted %.4g (%+.1f%%)\n", fit_names[i], (double)truth,
           (double)fit.v[i].value, 100.0 * (double)miss);
    return fabsf(miss) < tolerance && fit.v[i].sd < FIT_MEASURED * fit.v[i].start_sd;
}

static void test_finds_the_robot_from_a_test_log(void) {
    plant_params_t truth = other_robot(), start;
    plant_params_default(&start);
    log_file_t log;
    ASSERT_TRUE(log_sim_session(&truth, 7, true, 0.004f, &log));
    ASSERT_TRUE(log_fit(&log, 1, &start, &fit));
    ASSERT_TRUE(fit.hits == 0);
    ASSERT_TRUE(found(FIT_TYRE_MU, truth.tyre_mu, 0.05f));
    ASSERT_TRUE(found(FIT_TYRE_STIFFNESS, truth.tyre_stiffness, 0.15f));
    ASSERT_TRUE(found(FIT_WHEEL_INERTIA, truth.wheel_inertia, 0.10f));
    ASSERT_TRUE(found(FIT_MOTOR_KV, truth.motor_kv, 0.01f));
    ASSERT_TRUE(found(FIT_MOTOR_R, truth.motor_r, 0.10f));
    ASSERT_TRUE(found(FIT_MOTOR_I0, truth.motor_i0, 0.10f));
    ASSERT_TRUE(found(FIT_BATT_R, truth.batt_r, 0.05f));
    ASSERT_TRUE(found(FIT_ESC_TAU, truth.esc_tau_s, 0.25f));
    ASSERT_TRUE(found(FIT_ROLLING, truth.rolling_resist, 0.25f));
    ASSERT_TRUE(found(FIT_WINDAGE, truth.windage, 0.10f));
    ASSERT_NEAR(fit.v[FIT_SPIN_GAIN].value, 1.004f, 0.002f);
    ASSERT_TRUE(fit.rms.rpm < 0.2f * fit.rms_before.rpm);

    /* The fitted robot slides about where the real one does. */
    ASSERT_NEAR(fit.slide_cruise, log_fit_slide(&truth, false), 0.06f);
    ASSERT_NEAR(fit.slide_attack, log_fit_slide(&truth, true), 0.06f);
    printf("    slide %.2f / %.2f rad\n", (double)fit.slide_cruise, (double)fit.slide_attack);
    log_file_free(&log);
}

/* The real robot's motors turn it clockwise. The fit has to see that for itself. */
static void test_a_clockwise_robot_fits_as_well(void) {
    plant_params_t truth = other_robot(), start;
    truth.spin_dir = -1.0f;
    plant_params_default(&start);
    log_file_t log;
    ASSERT_TRUE(log_sim_session(&truth, 7, true, 0.004f, &log));
    ASSERT_TRUE(log_fit(&log, 1, &start, &fit));
    ASSERT_TRUE(found(FIT_TYRE_MU, truth.tyre_mu, 0.05f));
    ASSERT_TRUE(found(FIT_MOTOR_KV, truth.motor_kv, 0.01f));
    ASSERT_TRUE(found(FIT_ESC_TAU, truth.esc_tau_s, 0.25f));
    ASSERT_TRUE(fit.rms.rpm < 0.2f * fit.rms_before.rpm);
    log_file_free(&log);
}

/* At 50 Hz the drive pattern is lost, but spinning up and coasting still give
 * grip and drag, and what it cannot see stays marked as not measured. */
static void test_a_fight_log_gives_less(void) {
    plant_params_t truth = other_robot(), start;
    plant_params_default(&start);
    log_file_t log;
    ASSERT_TRUE(log_sim_session(&truth, 8, false, 0.004f, &log));
    ASSERT_TRUE(log_fit(&log, 1, &start, &fit));
    ASSERT_TRUE(fit.skipped_s > 3.0f);
    ASSERT_TRUE(found(FIT_TYRE_MU, truth.tyre_mu, 0.10f));
    ASSERT_TRUE(found(FIT_MOTOR_KV, truth.motor_kv, 0.02f));
    printf("    esc_tau_s %.4g +/- %.0f%%\n", (double)fit.v[FIT_ESC_TAU].value,
           100.0 * (double)fit.v[FIT_ESC_TAU].sd);
    ASSERT_TRUE(fit.v[FIT_IMU_DELAY].sd > FIT_MEASURED * fit.v[FIT_IMU_DELAY].start_sd);
    ASSERT_TRUE(fit.v[FIT_ESC_TAU].sd > FIT_MEASURED * fit.v[FIT_ESC_TAU].start_sd);
    log_file_free(&log);
}

/* Bang on the accelerometer during the run: that stretch must be left out. */
static void test_hits_are_skipped(void) {
    plant_params_t truth = other_robot(), start;
    plant_params_default(&start);
    log_file_t log;
    ASSERT_TRUE(log_sim_session(&truth, 9, true, 0.0f, &log));
    uint32_t at = 5500;
    for (uint32_t i = at; i < at + 3; i++) log.samples[i].a_xyz[1] = 8000;
    /* and the speed is wrong for the next 0.3 s */
    for (uint32_t i = at; i < at + 300; i++) log.samples[i].omega -= 1500;
    ASSERT_TRUE(log_fit(&log, 1, &start, &fit));
    ASSERT_TRUE(fit.hits == 1);
    printf("    skipped %.2f s\n", (double)fit.skipped_s);
    ASSERT_TRUE(fit.skipped_s > 0.6f && fit.skipped_s < 1.0f);
    ASSERT_TRUE(found(FIT_TYRE_MU, truth.tyre_mu, 0.05f));
    ASSERT_TRUE(found(FIT_MOTOR_R, truth.motor_r, 0.10f));
    log_file_free(&log);
}

static void test_files_round_trip(void) {
    plant_params_t p;
    plant_params_default(&p);
    log_file_t log, back;
    ASSERT_TRUE(log_sim_session(&p, 1, false, 0.0f, &log));
    ASSERT_TRUE(log_file_write("test_log_fit.guac", &log));
    ASSERT_TRUE(log_file_read("test_log_fit.guac", &back));
    ASSERT_TRUE(back.n_samples == log.n_samples && back.n_events == log.n_events);
    ASSERT_TRUE(memcmp(back.samples, log.samples, log.n_samples * sizeof *log.samples) == 0);
    log_file_free(&back);
    log.n_samples = 0;      /* nothing in it: no fit, no crash */
    ASSERT_TRUE(!log_fit(&log, 1, &p, &fit));
    log_file_free(&log);
    remove("test_log_fit.guac");
}

int main(void) {
    RUN_TEST(test_finds_the_robot_from_a_test_log);
    RUN_TEST(test_a_clockwise_robot_fits_as_well);
    RUN_TEST(test_a_fight_log_gives_less);
    RUN_TEST(test_hits_are_skipped);
    RUN_TEST(test_files_round_trip);
    return test_report();
}
