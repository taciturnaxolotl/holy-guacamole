#include "test_assert.h"

#include "match.h"

#include <math.h>

/*
 * The simulated fight, end to end. These check that it is repeatable, that
 * outside code can drive it, and that grip control shortens the slide after a
 * hit and so finishes fights sooner, and that sidestepping a charging vertical
 * spinner mostly avoids its weapon. Then the all-in-one driver, through a camera.
 */

static match_t m;

static float fight(int tactic, uint64_t seed, float secs) {
    match_config_t c;
    match_config_default(&c);
    c.opponent = OPP_STILL;
    c.seed = seed;
    ASSERT_TRUE(match_init(&m, &c, &tactics[tactic]));
    while (m.t < secs && m.result == MATCH_RUNNING) {
        pilot_out_t in = match_autopilot(&m);
        match_step(&m, &in);
    }
    float sum = 0.0f;
    int n = 0;
    for (int i = 0; i < m.hit_count; i++) {
        if (m.hits[i].dealt_j < BIG_HIT_J) continue;
        sum += m.hits[i].dealt_j;
        n++;
    }
    match_free(&m);
    return n ? sum / (float)n : 0.0f;
}

static void test_same_seed_same_fight(void) {
    float a = fight(2, 7, 20.0f);
    int hits = m.hit_count;
    float b = fight(2, 7, 20.0f);
    ASSERT_TRUE(a == b && hits == m.hit_count);
    ASSERT_TRUE(hits > 0);
}

/* Seconds for a 3 m/s slide at about 760 rpm to drop below 0.5 m/s. */
static float slide_time(float slip_margin) {
    match_config_t c;
    match_config_default(&c);
    c.control.slip_margin = slip_margin;
    plant_params_t p = c.plant;
    p.arena_half_m = 1e4f;
    plant_t *plant = plant_create_params(1, &p);
    plant_set_pose(plant, 0.0f, 0.0f, 3.0f, 0.0f);
    plant_kick_omega(plant, 80.0f);
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT,
                          .speed = SPEED_HIGH, .attack = true };
    app_state_t state = {0};
    float t = 0.0f, vx = 3.0f, vy = 0.0f;
    while (t < 5.0f && hypotf(vx, vy) > 0.5f) {
        heading_estimate_t est = { .heading = plant_true_heading(plant),
                                   .omega = plant_true_omega(plant) };
        app_motors_t u = app_control_tick(&c.control, &cmd, &est, &state, MATCH_DT);
        plant_step(plant, u.throttle_a, u.throttle_b, MATCH_DT);
        plant_velocity(plant, &vx, &vy);
        t += MATCH_DT;
    }
    plant_destroy(plant);
    return t;
}

static void test_grip_control_stops_slides_sooner(void) {
    float off = slide_time(0.0f), on = slide_time(0.18f), tight = slide_time(0.12f);
    printf("  3 m/s slide lasts %.2f s, %.2f s with grip control, %.2f s tight\n",
           (double)off, (double)on, (double)tight);
    ASSERT_TRUE(on < 0.85f * off);
    ASSERT_TRUE(tight < on);
}

static float seconds_to_win(float slip_margin) {
    float total = 0.0f;
    for (uint64_t seed = 1; seed <= 8; seed++) {
        match_config_t c;
        match_config_default(&c);
        c.control.slip_margin = slip_margin;
        c.seed = seed;
        if (!match_init(&m, &c, &tactics[3])) return -1.0f;
        while (m.t < 120.0f && m.result == MATCH_RUNNING) {
            pilot_out_t in = match_autopilot(&m);
            match_step(&m, &in);
        }
        total += m.t;
        match_free(&m);
    }
    return total / 8.0f;
}

static void test_grip_control_wins_sooner(void) {
    float off = seconds_to_win(0.0f), on = seconds_to_win(0.18f);
    printf("  rammer, light stick: %.0f s, %.0f s with grip control\n",
           (double)off, (double)on);
    ASSERT_TRUE(on > 0.0f && on < 0.75f * off);
}

/* Out of 20 first passes from full spin, how often the spinner's weapon hit. */
static int weapon_hits(int tactic) {
    int hits = 0;
    for (uint64_t seed = 1; seed <= 20; seed++) {
        match_config_t c;
        match_config_default(&c);
        c.opponent = OPP_VERT;
        c.head_start_s = 4.0f;
        c.seed = seed;
        if (!match_init(&m, &c, &tactics[tactic])) return -1;
        m.opp.y = -0.6f + 0.06f * (float)seed;
        while (m.t < 14.0f && m.hit_count == 0) {
            pilot_out_t in = match_autopilot(&m);
            match_step(&m, &in);
        }
        if (m.hit_count > 0 && m.hits[0].taken_j > 1.0f) hits++;
        match_free(&m);
    }
    return hits;
}

static void test_sidestep_avoids_the_weapon(void) {
    int straight = weapon_hits(2), sidestep = weapon_hits(12);
    printf("  weapon hits in 20 passes: straight in %d, sidestep %d\n", straight, sidestep);
    ASSERT_TRUE(straight >= 15);
    ASSERT_TRUE(sidestep >= 0 && sidestep <= straight / 2);
}

/* The all-in-one driver with only a camera to go by. */
static int camera_wins(opponent_kind_t opp, float delay_s) {
    int wins = 0;
    for (uint64_t seed = 1; seed <= 10; seed++) {
        match_config_t c;
        match_config_default(&c);
        c.opponent = opp;
        c.plant.tyre_mu = 1.2f;
        c.seed = seed;
        c.driver.camera.on = true;
        c.driver.camera.delay_s = delay_s;
        if (!match_init(&m, &c, &tactics[tactic_count - 1])) return -1;
        while (m.t < 120.0f && m.result == MATCH_RUNNING) {
            pilot_out_t in = match_autopilot(&m);
            match_step(&m, &in);
        }
        wins += m.result == MATCH_WON;
        match_free(&m);
    }
    return wins;
}

static void test_brain_fights_through_a_camera(void) {
    int ram = camera_wins(OPP_RAMMER, 0.05f), wedge = camera_wins(OPP_WEDGE, 0.05f);
    int drum = camera_wins(OPP_DRUM, 0.15f);
    printf("  wins of 10 by camera: rammer %d, wedge %d, drum at 150 ms %d\n",
           ram, wedge, drum);
    ASSERT_TRUE(ram >= 9 && wedge >= 8 && drum >= 7);
}

/* `n` pictures at 120 Hz with both robots on the x axis. */
static brain_output_t show(brain_t *b, double *now, float me, float foe, int n, bool seen) {
    brain_output_t out = {0};
    for (int i = 0; i < n; i++) {
        *now += 1.0 / 120.0;
        brain_input_t in = { .now = *now, .me = { me, 0.0f, 0.0f, seen },
                             .foe = { foe, 0.0f, 0.0f, seen },
                             .spin = 350.0f, .spin_valid = seen };
        out = brain_step(b, &in);
    }
    return out;
}

/* They pass each other unseen, or their names stay crossed too long: the names
 * given must win in the end. */
static void test_brain_does_not_stay_swapped(void) {
    for (int gap = 6; gap <= 60; gap += 18) {
        brain_config_t c;
        brain_t b;
        double now = 0.0;
        brain_config_default(&c);
        brain_init(&b, &c);
        show(&b, &now, -0.4f, 0.4f, 60, true);
        show(&b, &now, 0.0f, 0.0f, gap, false);
        show(&b, &now, 0.4f, -0.4f, 200, true);
        ASSERT_TRUE(fabsf(b.me.x - 0.4f) < 0.05f && fabsf(b.foe.x + 0.4f) < 0.05f);
        /* A short mix-up is seen through. */
        show(&b, &now, -0.4f, 0.4f, 80, true);
        ASSERT_TRUE(fabsf(b.me.x - 0.4f) < 0.05f && fabsf(b.foe.x + 0.4f) < 0.05f);
    }
}

/* In a corner with nowhere to circle to, it must not dither between sides. */
static void test_cornered_side_is_steady(void) {
    brain_vec_t to = { -0.707f, -0.707f }, pos = { 1.12f, 1.12f };
    float first = brain_side(1.0f, to, pos, 1.22f), again = brain_side(first, to, pos, 1.22f);
    ASSERT_TRUE(first == again);
}

/* With nothing to see it must let go of the stick, and pick up again after. */
static void test_brain_lets_go_when_blind(void) {
    static const double starts[] = { 0.0, 1.79e9 };     /* and on wall time */
    for (int i = 0; i < 2; i++) {
        brain_config_t c;
        brain_t b;
        double now = starts[i];
        brain_config_default(&c);
        brain_init(&b, &c);
        brain_output_t out = show(&b, &now, -0.8f, 0.8f, 60, true);
        ASSERT_TRUE(out.stick_x > 0.5f && fabsf(out.stick_y) < 0.1f);
        out = show(&b, &now, 0.0f, 0.0f, 60, false);
        ASSERT_TRUE(out.stick_x == 0.0f && out.stick_y == 0.0f && b.move == MOVE_LOST);
        out = show(&b, &now, -0.8f, 0.8f, 10, true);
        ASSERT_TRUE(out.stick_x > 0.5f);
    }
}

/* Slide along the x axis at `speed` from `from`, and say whether it braked. */
static bool brakes(float from, float speed, float brake_s) {
    brain_config_t c;
    brain_t b;
    double now = 0.0;
    brain_config_default(&c);
    brain_init(&b, &c);
    b.tune.brake_s = brake_s;
    bool braked = false;
    for (int i = 0; i < 24; i++) {
        now += 1.0 / 120.0;
        brain_input_t in = { .now = now, .foe = { 0.0f, -0.8f, 0.0f, true }, .spin = 200.0f,
                             .me = { from + speed * (float)i / 120.0f, 0.0f, 0.0f, true },
                             .spin_valid = true };
        braked = brain_step(&b, &in).brake;
    }
    return braked;
}

static void test_brakes_before_a_wall(void) {
    ASSERT_TRUE(brakes(0.0f, 3.0f, 0.5f));
    ASSERT_TRUE(brakes(0.0f, -3.0f, 0.5f));
    ASSERT_TRUE(!brakes(0.0f, 3.0f, 0.0f));     /* turned off */
    ASSERT_TRUE(!brakes(0.5f, 0.6f, 0.5f));     /* driving */
    ASSERT_TRUE(!brakes(-1.0f, 2.0f, 0.5f));    /* a long way to go */
}

static void test_program_can_drive(void) {
    match_config_t c;
    match_config_default(&c);
    c.opponent = OPP_STILL;
    ASSERT_TRUE(match_init(&m, &c, &tactics[0]));
    pilot_out_t in = {0};
    while (m.t < 3.0f) {
        in.trim = match_autopilot(&m).trim;     /* let it line up "front" */
        match_step(&m, &in);
    }
    float x0, y0, x1, y1;
    plant_position(m.plant, &x0, &y0);
    in.stick_y = 0.5f;
    while (m.t < 4.5f) {                        /* it reaches the wall just before 5 s */
        in.trim = match_autopilot(&m).trim;
        match_step(&m, &in);
    }
    plant_position(m.plant, &x1, &y1);
    ASSERT_TRUE(y1 - y0 > 0.3f);
    ASSERT_TRUE(fabsf(x1 - x0) < 0.4f * (y1 - y0));
    match_free(&m);
}

int main(void) {
    RUN_TEST(test_same_seed_same_fight);
    RUN_TEST(test_grip_control_stops_slides_sooner);
    RUN_TEST(test_grip_control_wins_sooner);
    RUN_TEST(test_sidestep_avoids_the_weapon);
    RUN_TEST(test_brain_fights_through_a_camera);
    RUN_TEST(test_brain_does_not_stay_swapped);
    RUN_TEST(test_cornered_side_is_steady);
    RUN_TEST(test_brain_lets_go_when_blind);
    RUN_TEST(test_brakes_before_a_wall);
    RUN_TEST(test_program_can_drive);
    return test_report();
}
