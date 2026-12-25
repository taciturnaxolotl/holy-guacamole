/* Throttle that app_control_tick() commands with the shipped config. */

#include "test_assert.h"

#include "app/control_loop.h"

#include <math.h>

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

static void wheels_for(app_state_t *st, const app_config_t *cfg, float wheel_rpm, float secs) {
    heading_estimate_t est = { .omega = 200.0f };
    for (int i = 0; i < (int)(secs / CONTROL_DT + 0.5f); i++)
        app_wheels_step(st, cfg, &est, wheel_rpm, CONTROL_DT);
}

static bool steers(const app_config_t *cfg, const app_state_t *st) {
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT,
                          .speed = SPEED_MED, .stick_y = 1.0f };
    heading_estimate_t est = { .omega = 200.0f };
    app_motors_t m = app_control_tick(cfg, &cmd, &est, st, CONTROL_DT);
    return fabsf(m.throttle_a - m.throttle_b) > 0.05f;
}

static void test_no_steering_while_the_wheels_run_away(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(cfg.steer_slip_max == 0.0f);   /* off until tried on the robot */
    float rolling = 200.0f * RAD_S_TO_RPM * cfg.wheel_per_body;
    app_state_t st = {0};
    wheels_for(&st, &cfg, 2.0f * rolling, 0.2f);
    ASSERT_TRUE(steers(&cfg, &st));
    cfg.steer_slip_max = 0.2f;
    wheels_for(&st, &cfg, 1.1f * rolling, 0.2f);
    ASSERT_TRUE(steers(&cfg, &st));
    wheels_for(&st, &cfg, 1.5f * rolling, 0.05f);
    ASSERT_TRUE(!steers(&cfg, &st));
    /* Back once they have gripped again, or if the telemetry stops. */
    wheels_for(&st, &cfg, rolling, 0.1f);
    ASSERT_TRUE(steers(&cfg, &st));
    wheels_for(&st, &cfg, 1.5f * rolling, 0.05f);
    wheels_for(&st, &cfg, 0.0f, 0.1f);
    ASSERT_TRUE(steers(&cfg, &st));
}

/* A gyro that reads a steady lean plus one that swings round once a turn, in rad. */
static void wobble_for(app_state_t *st, const app_config_t *cfg, float steady,
                       float swing, float secs) {
    heading_estimate_t est = { .omega = 200.0f };
    for (int i = 0; i < (int)(secs / CONTROL_DT + 0.5f); i++) {
        float turned = est.omega * CONTROL_DT * (float)i;
        app_wobble_step(st, cfg, &est, est.omega * (steady + swing * cosf(turned)),
                        est.omega * swing * sinf(turned), CONTROL_DT);
    }
}

static float spin_throttle(const app_config_t *cfg, const app_state_t *st) {
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_SPIN, .speed = SPEED_HIGH };
    heading_estimate_t est = { .omega = 200.0f };
    return app_control_tick(cfg, &cmd, &est, st, CONTROL_DT).throttle_a;
}

static void test_calms_a_wobble(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(cfg.wobble_max == 0.0f);       /* off until tried on the robot */
    app_state_t st = {0};
    wobble_for(&st, &cfg, 0.0f, 0.08f, 0.5f);
    ASSERT_TRUE(!st.wobbling);
    float full = spin_throttle(&cfg, &st);

    cfg.wobble_max = 0.03f;
    wobble_for(&st, &cfg, 0.0f, 0.01f, 0.5f);
    ASSERT_TRUE(!st.wobbling);
    wobble_for(&st, &cfg, 0.0f, 0.08f, 0.2f);
    ASSERT_TRUE(st.wobbling);
    ASSERT_TRUE(spin_throttle(&cfg, &st) < full);
    ASSERT_NEAR(spin_throttle(&cfg, &st), 200.0f / cfg.omega_free + cfg.wobble_slip, 1e-4f);
    wobble_for(&st, &cfg, 0.0f, 0.0f, 0.3f);
    ASSERT_TRUE(!st.wobbling);

    /* It gives up on one that never settles, and starts afresh after a calm. */
    wobble_for(&st, &cfg, 0.0f, 0.08f, WOBBLE_MAX_S + 0.5f);
    ASSERT_TRUE(!st.wobbling);
    wobble_for(&st, &cfg, 0.0f, 0.0f, 0.3f);
    wobble_for(&st, &cfg, 0.0f, 0.08f, 0.2f);
    ASSERT_TRUE(st.wobbling);
}

/* Speeding wheel A up turns the robot the negative way about its x. */
static void test_wheels_oppose_rocking(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(cfg.rock_damp == 0.0f);        /* off until tried on the robot */
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH };
    heading_estimate_t est = { .omega = 200.0f };
    app_state_t st = {0};
    app_wobble_step(&st, &cfg, &est, 10.0f, 0.0f, CONTROL_DT);
    app_motors_t off = app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT);
    ASSERT_NEAR(off.throttle_a, off.throttle_b, 1e-6f);

    cfg.rock_damp = 0.01f;
    app_motors_t m = app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT);
    ASSERT_TRUE(m.throttle_a > m.throttle_b + 0.1f);
    ASSERT_NEAR(m.throttle_a + m.throttle_b, off.throttle_a + off.throttle_b, 1e-5f);
    app_wobble_step(&st, &cfg, &est, -10.0f, 0.0f, CONTROL_DT);
    m = app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT);
    ASSERT_TRUE(m.throttle_b > m.throttle_a + 0.1f);

    app_wobble_step(&st, &cfg, &est, 1000.0f, 0.0f, CONTROL_DT);
    m = app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT);
    ASSERT_TRUE(m.throttle_a <= 1.0f && m.throttle_b >= 0.0f);

    cmd.speed = SPEED_OFF;                     /* coasting stays coasting */
    m = app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT);
    ASSERT_TRUE(m.throttle_a == 0.0f && m.throttle_b == 0.0f);
}

static void test_a_crooked_gyro_is_not_a_wobble(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.wobble_max = 0.03f;
    app_state_t st = {0};
    wobble_for(&st, &cfg, 0.05f, 0.0f, 6.0f);
    ASSERT_TRUE(!st.wobbling);
    wobble_for(&st, &cfg, 0.05f, 0.0f, 1.0f);
    ASSERT_TRUE(st.wobble < 0.005f);
}

/* How far apart steering pulls the two motors at this spin. */
static float pull(const app_config_t *cfg, float rpm) {
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT,
                          .speed = SPEED_MED, .stick_y = 1.0f };
    heading_estimate_t est = { .omega = rpm / RAD_S_TO_RPM };
    app_state_t st = {0};
    app_motors_t m = app_control_tick(cfg, &cmd, &est, &st, CONTROL_DT);
    return fabsf(m.throttle_a - m.throttle_b);
}

static void test_steers_no_harder_than_the_spin_holds_flat(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(cfg.steer_flat_rpm == 0.0f);   /* off until tried on the robot */
    float full = pull(&cfg, 3600.0f), slow = pull(&cfg, 1750.0f);
    cfg.steer_flat_rpm = 3500.0f;
    ASSERT_NEAR(pull(&cfg, 3600.0f), full, 1e-4f);
    ASSERT_NEAR(pull(&cfg, 1750.0f), slow / 8.0f, 0.02f);
    ASSERT_NEAR(pull(&cfg, -1750.0f), slow / 8.0f, 0.02f);
}

/* Full speed asked for; returns whether steering is held afterwards. */
static bool held_after(app_state_t *st, const app_config_t *cfg, float rpm, float secs) {
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT, .attack = true };
    heading_estimate_t est = { .omega = rpm / RAD_S_TO_RPM };
    for (int i = 0; i < (int)(secs / CONTROL_DT + 0.5f); i++)
        app_hold_step(st, cfg, &cmd, &est, CONTROL_DT);
    return st->holding;
}

static void test_steering_waits_for_the_spin_to_come_back(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    app_state_t st = {0};
    ASSERT_TRUE(cfg.hold_below == 0.0f);   /* off until tried on the robot */
    ASSERT_TRUE(!held_after(&st, &cfg, 1000.0f, 0.1f));
    cfg.hold_below = 0.45f;                /* about 1640 rpm at 75% throttle */
    cfg.hold_until = 0.62f;                /* about 2260 */
    ASSERT_TRUE(!held_after(&st, &cfg, 2000.0f, 0.1f));
    ASSERT_TRUE(held_after(&st, &cfg, 1500.0f, 0.1f));
    ASSERT_TRUE(!steers(&cfg, &st));
    ASSERT_TRUE(held_after(&st, &cfg, 2000.0f, 0.1f));
    ASSERT_TRUE(!held_after(&st, &cfg, 2400.0f, 0.1f));
    ASSERT_TRUE(steers(&cfg, &st));
}

static void test_a_robot_that_cannot_spin_up_gets_its_steering_back(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.hold_below = 0.45f;
    app_state_t st = {0};
    ASSERT_TRUE(held_after(&st, &cfg, 800.0f, HOLD_MAX_S - 0.1f));
    ASSERT_TRUE(!held_after(&st, &cfg, 800.0f, 5.0f));
    /* Spinning up once more arms it again. */
    ASSERT_TRUE(!held_after(&st, &cfg, 2500.0f, 0.1f));
    ASSERT_TRUE(held_after(&st, &cfg, 800.0f, 0.1f));
}

static void test_the_hold_scales_with_the_speed_switch(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.hold_below = 0.45f;
    app_state_t st = {0};
    app_command_t slow = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_LOW };
    heading_estimate_t est = { .omega = 900.0f / RAD_S_TO_RPM };
    app_hold_step(&st, &cfg, &slow, &est, CONTROL_DT);
    ASSERT_TRUE(!st.holding);
    app_hold_step(&st, &cfg, &(app_command_t){ .armed = true, .mode = DRIVE_MODE_DRIFT, .attack = true },
                  &est, CONTROL_DT);
    ASSERT_TRUE(st.holding);
}

static void test_shakes_loose_when_held_still(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    ASSERT_TRUE(!cfg.shake);               /* off until tried on the robot */
    cfg.slip_margin = 0.18f;
    app_state_t st = {0};
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH };
    heading_estimate_t held = { .omega = 5.0f }, turning = { .omega = 60.0f };
    for (int i = 0; i < 2000; i++) app_jam_step(&st, &cfg, &cmd, &held, CONTROL_DT);
    ASSERT_TRUE(st.jammed_s == 0.0f);

    cfg.shake = true;
    int only_a = 0, only_b = 0, both = 0, gentle = 0;
    for (int i = 0; i < 2000; i++) {       /* 1 s */
        app_jam_step(&st, &cfg, &cmd, &held, CONTROL_DT);
        app_motors_t m = app_control_tick(&cfg, &cmd, &held, &st, CONTROL_DT);
        bool a = m.throttle_a > 0.7f, b = m.throttle_b > 0.7f;
        if (a && b) both++;
        else if (a) only_a++;
        else if (b) only_b++;
        else gentle++;
    }
    ASSERT_NEAR((float)gentle, JAM_WAIT_S / CONTROL_DT, 5.0f);
    ASSERT_TRUE(only_a > 300 && only_b > 300 && both > 600);

    /* Turning again, and then it drives as usual. */
    for (int i = 0; i < 300; i++) app_jam_step(&st, &cfg, &cmd, &turning, CONTROL_DT);
    ASSERT_TRUE(st.jammed_s == 0.0f);
    /* Never while told to stop. */
    cmd.speed = SPEED_OFF;
    for (int i = 0; i < 2000; i++) app_jam_step(&st, &cfg, &cmd, &held, CONTROL_DT);
    ASSERT_TRUE(st.jammed_s == 0.0f);
}

static void spin_for(app_state_t *st, float omega, float secs) {
    app_config_t cfg;
    app_config_default(&cfg);
    heading_estimate_t est = { .omega = omega };
    for (int i = 0; i < (int)(secs / CONTROL_DT + 0.5f); i++)
        app_state_step(st, &cfg, &est, 0.0f, CONTROL_DT);
}

static void test_way_up_follows_the_spin_both_ways(void) {
    app_state_t st = {0};
    spin_for(&st, 300.0f, 1.0f);
    ASSERT_TRUE(!st.upside_down);
    spin_for(&st, -300.0f, 0.1f);
    ASSERT_TRUE(st.upside_down);
    spin_for(&st, 300.0f, 0.1f);
    ASSERT_TRUE(!st.upside_down);
}

static void test_way_up_ignores_blips_and_slow_spin(void) {
    app_state_t st = {0};
    /* The heading filter can have the sign wrong for about 10 ms after a hit. */
    for (int i = 0; i < 20; i++) {
        spin_for(&st, -300.0f, 0.02f);
        ASSERT_TRUE(!st.upside_down);
        spin_for(&st, 300.0f, 0.005f);
    }
    spin_for(&st, -20.0f, 5.0f);
    ASSERT_TRUE(!st.upside_down);
    /* Stopped on its back: the answer stands while it spins up. */
    spin_for(&st, -300.0f, 0.1f);
    spin_for(&st, 0.0f, 5.0f);
    ASSERT_TRUE(st.upside_down);
}

static void test_upside_down_mirrors_stick_phase_and_trim(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.drift_phase = 0.7f;
    app_command_t up_arena = { .armed = true, .mode = DRIVE_MODE_DRIFT,
                               .speed = SPEED_HIGH, .stick_x = 0.3f, .stick_y = 0.6f };
    app_state_t up = {0}, down = { .upside_down = true };
    for (int i = 0; i < 12; i++) {
        /* The same place in the arena is the opposite angle to a robot on its
         * back, whose A side is then on the other side too. */
        heading_estimate_t e = { .heading = 0.5f * (float)i, .omega = 300.0f };
        heading_estimate_t f = { .heading = -e.heading, .omega = -300.0f };
        app_motors_t m = app_control_tick(&cfg, &up_arena, &e, &up, CONTROL_DT);
        app_motors_t n = app_control_tick(&cfg, &up_arena, &f, &down, CONTROL_DT);
        ASSERT_NEAR(m.throttle_a, n.throttle_b, 1e-4f);
        ASSERT_NEAR(m.throttle_b, n.throttle_a, 1e-4f);
    }
    heading_estimate_t e = { .omega = 300.0f }, f = { .omega = -300.0f };
    app_state_step(&up, &cfg, &e, 1.0f, CONTROL_DT);
    app_state_step(&down, &cfg, &f, 1.0f, CONTROL_DT);
    ASSERT_NEAR(up.heading_trim, -TRIM_RATE * CONTROL_DT, 1e-7f);
    ASSERT_NEAR(down.heading_trim, TRIM_RATE * CONTROL_DT, 1e-7f);
}

/* Motors that turn the robot clockwise make it the mirror image of one that
 * turns the other way, about the line from switch end to receiver end. */
static void test_clockwise_is_the_mirror_image(void) {
    app_config_t ccw, cw;
    app_config_default(&ccw);
    ccw.drift_phase = 0.7f;
    ccw.rock_damp = 0.01f;
    cw = ccw;
    cw.spin_dir = SPIN_CW;
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                          .stick_x = 0.3f, .stick_y = 0.6f }, mirrored = cmd;
    mirrored.stick_x = -cmd.stick_x;
    for (int back = 0; back < 2; back++) {
        app_state_t a = { .upside_down = back }, b = a;
        float spin = back ? -300.0f : 300.0f;
        for (int i = 0; i < 12; i++) {
            float turn = 0.5f * (float)i;
            heading_estimate_t e = { .heading = turn, .omega = spin };
            heading_estimate_t f = { .heading = -turn, .omega = -spin };
            app_wobble_step(&a, &ccw, &e, 5.0f, 3.0f, CONTROL_DT);
            app_wobble_step(&b, &cw, &f, 5.0f, -3.0f, CONTROL_DT);
            app_motors_t m = app_control_tick(&ccw, &cmd, &e, &a, CONTROL_DT);
            app_motors_t n = app_control_tick(&cw, &mirrored, &f, &b, CONTROL_DT);
            ASSERT_NEAR(m.throttle_a, n.throttle_b, 1e-4f);
            ASSERT_NEAR(m.throttle_b, n.throttle_a, 1e-4f);
        }
    }
}

static void test_clockwise_way_up(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.spin_dir = SPIN_CW;
    app_state_t st = {0};
    heading_estimate_t cw = { .omega = -300.0f }, ccw = { .omega = 300.0f };
    for (int i = 0; i < 400; i++) app_state_step(&st, &cfg, &cw, 0.0f, CONTROL_DT);
    ASSERT_TRUE(!st.upside_down);
    app_state_step(&st, &cfg, &cw, 1.0f, CONTROL_DT);
    ASSERT_NEAR(st.heading_trim, -TRIM_RATE * CONTROL_DT, 1e-7f);   /* as the other way */
    for (int i = 0; i < 400; i++) app_state_step(&st, &cfg, &ccw, 0.0f, CONTROL_DT);
    ASSERT_TRUE(st.upside_down);
}

static void test_speed_control_upside_down_is_not_full_throttle(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    cfg.pid_enabled = true;
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_SPIN, .speed = SPEED_LOW };
    app_state_t st = { .upside_down = true };
    heading_estimate_t est = { .omega = -300.0f };   /* faster than SPEED_LOW asks */
    ASSERT_NEAR(app_control_tick(&cfg, &cmd, &est, &st, CONTROL_DT).throttle_a, 0.0f, 1e-3f);
}

/* A driver who trims once the heading is 20 deg out, until it is 8 deg out. The spin is
 * measured `gain` too fast. Returns the share of the last `secs` / 2 spent trimming. */
static float trims(app_state_t *st, const app_config_t *cfg, float omega, float gain, float secs) {
    heading_estimate_t est = { .omega = omega };
    int n = (int)(secs / CONTROL_DT), busy = 0;
    float out = 0.0f;
    bool on = false;
    /* Settle which way up it is before judging which way the stick turns it. */
    for (int i = 0; i < 1000; i++) app_state_step(st, cfg, &est, 0.0f, CONTROL_DT);
    app_state_t probe = *st;
    app_state_step(&probe, cfg, &est, 1.0f, CONTROL_DT);
    float way = probe.heading_trim > st->heading_trim ? 1.0f : -1.0f;
    for (int i = 0; i < n; i++) {
        if (fabsf(out) > 0.35f) on = true;
        if (fabsf(out) < 0.14f) on = false;
        float before = st->heading_trim;
        app_state_step(st, cfg, &est, on ? (out > 0.0f ? way : -way) * 0.6f : 0.0f, CONTROL_DT);
        out += gain * omega * CONTROL_DT - remainderf(st->heading_trim - before, 6.2831853f);
        if (i > n / 2) busy += on;
    }
    return 2.0f * (float)busy / (float)n;
}

static void test_learns_the_creep_from_the_trimming(void) {
    const float spins[] = { 280.0f, -280.0f }, gains[] = { 0.001f, -0.001f };
    for (int i = 0; i < 4; i++) {
        app_config_t cfg;
        app_config_default(&cfg);
        cfg.spin_dir = i & 2 ? SPIN_CW : SPIN_CCW;
        app_state_t st = {0}, plain = {0};
        float helped = trims(&st, &cfg, spins[i & 1], gains[i >> 1], 60.0f);
        ASSERT_NEAR(st.creep, gains[i >> 1], 0.0002f);
        cfg.learn_creep = false;
        float alone = trims(&plain, &cfg, spins[i & 1], gains[i >> 1], 60.0f);
        ASSERT_TRUE(plain.creep == 0.0f && helped < 0.3f * alone);
        app_creep_clear(&st);
        ASSERT_TRUE(st.creep == 0.0f && st.creep_lessons == 0);
    }
}

/* A hit can turn the heading a long way at once. That is not creep. */
static void test_a_knocked_heading_is_not_creep(void) {
    app_config_t cfg;
    app_config_default(&cfg);
    app_state_t st = {0};
    trims(&st, &cfg, 280.0f, 0.001f, 30.0f);
    float before = st.creep;
    heading_estimate_t est = { .omega = 280.0f };
    for (int i = 0; i < 4000; i++) app_state_step(&st, &cfg, &est, i < 2000 ? 1.0f : 0.0f, CONTROL_DT);
    ASSERT_NEAR(st.creep, before, 0.0004f);
}

int main(void) {
    RUN_TEST(test_attack_is_capped_below_full_throttle);
    RUN_TEST(test_attack_is_still_faster_than_normal_spin);
    RUN_TEST(test_disarmed_attack_is_off);
    RUN_TEST(test_grip_control_holds_throttle_back_only_when_slow);
    RUN_TEST(test_no_steering_while_the_wheels_run_away);
    RUN_TEST(test_steers_no_harder_than_the_spin_holds_flat);
    RUN_TEST(test_calms_a_wobble);
    RUN_TEST(test_wheels_oppose_rocking);
    RUN_TEST(test_a_crooked_gyro_is_not_a_wobble);
    RUN_TEST(test_steering_waits_for_the_spin_to_come_back);
    RUN_TEST(test_a_robot_that_cannot_spin_up_gets_its_steering_back);
    RUN_TEST(test_the_hold_scales_with_the_speed_switch);
    RUN_TEST(test_shakes_loose_when_held_still);
    RUN_TEST(test_way_up_follows_the_spin_both_ways);
    RUN_TEST(test_way_up_ignores_blips_and_slow_spin);
    RUN_TEST(test_upside_down_mirrors_stick_phase_and_trim);
    RUN_TEST(test_clockwise_is_the_mirror_image);
    RUN_TEST(test_clockwise_way_up);
    RUN_TEST(test_speed_control_upside_down_is_not_full_throttle);
    RUN_TEST(test_learns_the_creep_from_the_trimming);
    RUN_TEST(test_a_knocked_heading_is_not_creep);
    return test_report();
}
