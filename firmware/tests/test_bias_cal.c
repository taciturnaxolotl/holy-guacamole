#include "test_assert.h"
#include "estimation/bias_cal.h"
#include "estimation/ekf.h"

#include <math.h>

static mat_t make_meas(float gyro, float tang, float rad) {
    mat_t z;
    mat_zero(&z, MEAS_DIM, 1);
    mat_set(&z, MEAS_A_RADIAL,     0, rad);
    mat_set(&z, MEAS_A_TANGENTIAL, 0, tang);
    mat_set(&z, MEAS_A_GYRO,       0, gyro);
    mat_set(&z, MEAS_B_RADIAL,     0, rad);
    mat_set(&z, MEAS_B_TANGENTIAL, 0, tang);
    mat_set(&z, MEAS_C_RADIAL,     0, rad);
    mat_set(&z, MEAS_C_TANGENTIAL, 0, tang);
    return z;
}

/* Carrying/bumping the robot before lock must reset the accumulator and
 * never lock onto motion. */
static void test_motion_prevents_lock(void) {
    bias_cal_t cal;
    bias_cal_init(&cal);

    mat_t quiet = make_meas(0.04f, 4.0f, 1.5f);
    mat_t moving = make_meas(1.5f, 4.0f, 1.5f);

    for (uint32_t i = 0; i < BIAS_CAL_LOCK_SAMPLES - 10; i++) {
        ASSERT_TRUE(!bias_cal_update(&cal, &quiet, false));
    }
    ASSERT_TRUE(!bias_cal_is_locked(&cal));

    /* A single motion sample resets the quiet run. */
    ASSERT_TRUE(!bias_cal_update(&cal, &moving, false));
    ASSERT_TRUE(!bias_cal_is_locked(&cal));

    /* First quiet sample after motion establishes the new baseline delta,
     * then BIAS_CAL_LOCK_SAMPLES consecutive quiet samples lock and ZUPT. */
    ASSERT_TRUE(!bias_cal_update(&cal, &quiet, false));
    for (uint32_t i = 0; i < BIAS_CAL_LOCK_SAMPLES - 1; i++) {
        ASSERT_TRUE(!bias_cal_update(&cal, &quiet, false));
    }
    ASSERT_TRUE(!bias_cal_is_locked(&cal));

    /* The N-th consecutive quiet sample locks and reports ZUPT. */
    ASSERT_TRUE(bias_cal_update(&cal, &quiet, false));
    ASSERT_TRUE(bias_cal_is_locked(&cal));

    mat_t z = quiet;
    bias_cal_apply(&cal, &z);
    ASSERT_NEAR(mat_get(&z, MEAS_A_GYRO, 0), 0.0f, 1e-4f);
    ASSERT_NEAR(mat_get(&z, MEAS_B_TANGENTIAL, 0), 0.0f, 1e-4f);
    ASSERT_NEAR(mat_get(&z, MEAS_C_RADIAL, 0), 0.0f, 1e-4f);
}

/* Armed state must immediately disable ZUPT and freeze offsets even if the
 * robot is still sitting still. */
static void test_armed_freezes_offsets_and_drops_zupt(void) {
    bias_cal_t cal;
    bias_cal_init(&cal);

    mat_t rest = make_meas(0.03f, 3.5f, -2.0f);
    for (uint32_t i = 0; i < BIAS_CAL_LOCK_SAMPLES; i++) {
        bias_cal_update(&cal, &rest, false);
    }
    ASSERT_TRUE(bias_cal_is_locked(&cal));

    mat_t shifted = make_meas(0.08f, 9.0f, 5.0f);
    for (int i = 0; i < 200; i++) {
        ASSERT_TRUE(!bias_cal_update(&cal, &shifted, true));
    }

    /* Offsets must still equal the original rest bias. */
    mat_t z = rest;
    bias_cal_apply(&cal, &z);
    ASSERT_NEAR(mat_get(&z, MEAS_A_GYRO, 0), 0.0f, 1e-4f);
    ASSERT_NEAR(mat_get(&z, MEAS_B_TANGENTIAL, 0), 0.0f, 1e-4f);
}

/* End-to-end: with realistic gyro + tangential accel zero-g offsets,
 * stationary heading stays pinned at 0 drift (ZUPT) and low-speed spin
 * tracks accurately once armed. */
static void test_low_speed_drift_eliminated(void) {
    bias_cal_t cal;
    bias_cal_init(&cal);
    ekf_t ekf;
    ekf_init(&ekf, 0.0f);

    const float dt = 0.0005f;
    const float gyro_bias = 0.04f;   /* ~2.3 deg/s */
    const float tang_bias = 4.9f;    /* ~0.5 g */
    const float rad_bias  = -3.0f;

    /* Sit disarmed for 1.5 s: lock in 0.25 s, then ZUPT holds theta flat. */
    mat_t rest = make_meas(gyro_bias, tang_bias, rad_bias);
    float hdg_at_lock = 0.0f;
    for (int i = 0; i < 3000; i++) {
        mat_t z = rest;
        bool was_locked = bias_cal_is_locked(&cal);
        bool zupt = bias_cal_update(&cal, &z, false);
        bias_cal_apply(&cal, &z);
        if (zupt) {
            ekf_zupt(&ekf);
            if (!was_locked) hdg_at_lock = ekf_heading_wrapped(&ekf);
        } else {
            ekf_predict(&ekf, dt);
            ekf_update(&ekf, &z);
        }
    }
    ASSERT_TRUE(bias_cal_is_locked(&cal));
    ASSERT_NEAR(ekf_heading_wrapped(&ekf), hdg_at_lock, 1e-5f);
    ASSERT_NEAR(ekf_omega(&ekf), 0.0f, 1e-5f);

    /* Now arm and spin slowly at 100 RPM (~10.47 rad/s) for 2 s. */
    const float w_true = 100.0f * 2.0f * (float)M_PI / 60.0f;
    float theta_start = ekf_theta(&ekf);
    float theta_true = 0.0f;
    for (int i = 0; i < 4000; i++) {
        theta_true += w_true * dt;
        mat_t z = make_meas(w_true + gyro_bias, tang_bias, w_true * w_true * 0.018f + rad_bias);
        mat_set(&z, MEAS_A_RADIAL, 0, w_true * w_true * 0.012f + rad_bias);
        bool zupt = bias_cal_update(&cal, &z, true);
        ASSERT_TRUE(!zupt);
        bias_cal_apply(&cal, &z);
        ekf_predict(&ekf, dt);
        ekf_update(&ekf, &z);
    }
    float dtheta = ekf_theta(&ekf) - theta_start;
    float err = dtheta - theta_true;
    while (err > (float)M_PI) err -= 2.0f * (float)M_PI;
    while (err < -(float)M_PI) err += 2.0f * (float)M_PI;
    ASSERT_TRUE(fabsf(err) < 0.05f);  /* < 3 deg over 2 s */
    ASSERT_NEAR(ekf_omega(&ekf), w_true, 0.05f);
}

int main(void) {
    RUN_TEST(test_motion_prevents_lock);
    RUN_TEST(test_armed_freezes_offsets_and_drops_zupt);
    RUN_TEST(test_low_speed_drift_eliminated);
    return test_report();
}
