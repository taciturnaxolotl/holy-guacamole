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

int main(void) {
    RUN_TEST(test_attack_is_capped_below_full_throttle);
    RUN_TEST(test_attack_is_still_faster_than_normal_spin);
    RUN_TEST(test_disarmed_attack_is_off);
    return test_report();
}
