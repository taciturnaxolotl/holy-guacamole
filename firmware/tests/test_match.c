#include "test_assert.h"

#include "match.h"

#include <math.h>

/*
 * The simulated fight, end to end. These check that it is repeatable, that
 * outside code can drive it, and the one tactical result that held under
 * every assumption tried: a light stick hits harder than a full one.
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

static void test_light_stick_hits_harder(void) {
    float full = 0.0f, light = 0.0f;
    for (uint64_t s = 1; s <= 4; s++) {
        full += fight(2, s, 60.0f);     /* Flat out */
        light += fight(3, s, 60.0f);    /* Light stick */
    }
    printf("  J per big hit: full stick %.1f, light stick %.1f\n",
           (double)(full / 4.0f), (double)(light / 4.0f));
    ASSERT_TRUE(light > 1.2f * full);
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
    while (m.t < 5.0f) {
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
    RUN_TEST(test_light_stick_hits_harder);
    RUN_TEST(test_program_can_drive);
    return test_report();
}
