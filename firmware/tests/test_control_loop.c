/* Throttle that app_control_tick() commands with the shipped config. */

#include "test_assert.h"

#include "app/control_loop.h"

static app_motors_t run(const app_config_t *cfg, bool armed, bool attack) {
    app_command_t cmd = { .armed = armed, .mode = DRIVE_MODE_SPIN,
                          .speed = SPEED_HIGH, .attack = attack };
    heading_estimate_t est = {0};
    app_state_t state = {0};
    return app_control_tick(cfg, &cmd, &est, &state, CONTROL_DT);
}

static void test_attack_is_capped_below_full_throttle(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    app_motors_t m = run(&cfg, true, true);
    ASSERT_NEAR(m.throttle_a, 0.75f, 1e-4f);
    ASSERT_NEAR(m.throttle_b, 0.75f, 1e-4f);
}

static void test_attack_is_still_faster_than_normal_spin(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    app_motors_t normal = run(&cfg, true, false);
    ASSERT_NEAR(normal.throttle_a, 2750.0f / 4250.0f, 1e-4f);
    ASSERT_TRUE(run(&cfg, true, true).throttle_a > normal.throttle_a);
}

static void test_disarmed_attack_is_off(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    app_motors_t m = run(&cfg, false, true);
    ASSERT_TRUE(m.throttle_a == 0.0f && m.throttle_b == 0.0f);
}

static void test_grip_control_holds_throttle_back_only_when_slow(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(cfg.slip_margin == 0.0f);   /* off until tried on the robot */
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT,
                          .speed = SPEED_HIGH, .attack = true, .stick_x = 1.0f };
    app_state_t state = {0};
    heading_estimate_t slow = { .omega = 0.2f * cfg.omega_free };
    heading_estimate_t fast = { .omega = 0.7f * cfg.omega_free };
    app_motors_t fast_off = app_control_tick(&cfg, &cmd, &fast, &state, CONTROL_DT);
    cfg.slip_margin = 0.18f;
    app_motors_t on = app_control_tick(&cfg, &cmd, &fast, &state, CONTROL_DT);
    ASSERT_NEAR(on.throttle_a, fast_off.throttle_a, 1e-6f);
    ASSERT_NEAR(on.throttle_b, fast_off.throttle_b, 1e-6f);
    on = app_control_tick(&cfg, &cmd, &slow, &state, CONTROL_DT);
    ASSERT_NEAR(0.5f * (on.throttle_a + on.throttle_b), 0.38f, 1e-3f);
    /* Same with the spin reversed. */
    slow.omega = -slow.omega;
    on = app_control_tick(&cfg, &cmd, &slow, &state, CONTROL_DT);
    ASSERT_NEAR(0.5f * (on.throttle_a + on.throttle_b), 0.38f, 1e-3f);
}

int main(void) {
    RUN_TEST(test_attack_is_capped_below_full_throttle);
    RUN_TEST(test_attack_is_still_faster_than_normal_spin);
    RUN_TEST(test_disarmed_attack_is_off);
    RUN_TEST(test_grip_control_holds_throttle_back_only_when_slow);
    return test_report();
}
