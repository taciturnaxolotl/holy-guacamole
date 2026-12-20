#include "test_assert.h"
#include "led/head_led_sched.h"

static void test_status_blink_period(void) {
    led_sched_t s;
    led_sched_init(&s, 0);
    led_pulse_t p = {0, 0};

    /* NO_LINK: one 50 ms blink every 2 s. */
    ASSERT_TRUE(led_sched_tick(&s, 0, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);
    ASSERT_TRUE(!led_sched_tick(&s, 10000, &p));
    ASSERT_TRUE(!led_sched_tick(&s, 1999999, &p));
    ASSERT_TRUE(led_sched_tick(&s, 2000000, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);
}

static void test_armed_double_blink(void) {
    led_sched_t s;
    led_sched_init(&s, 0);
    led_sched_set_status(&s, HEAD_LED_ARMED);  /* 2 blinks, gap 150 ms, 1 s period */
    led_pulse_t p = {0, 0};

    ASSERT_TRUE(led_sched_tick(&s, 0, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);

    ASSERT_TRUE(!led_sched_tick(&s, 199999, &p));  /* too early for second blink */
    ASSERT_TRUE(led_sched_tick(&s, 200000, &p));   /* second blink at 200 ms */
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);

    ASSERT_TRUE(!led_sched_tick(&s, 500000, &p));  /* period not elapsed */
    ASSERT_TRUE(led_sched_tick(&s, 1000000, &p));  /* next period starts */
    ASSERT_TRUE(p.on_us == 50000);
}

static void test_strobe_fires_near_reference(void) {
    led_sched_t s;
    led_sched_init(&s, 0);
    heading_estimate_t est = { .heading = 0.0f, .omega = 1000.0f, .alpha = 0.0f };
    led_sched_on_estimate(&s, &est, 0);
    led_pulse_t p = {0, 0};

    /* At the reference heading: queue immediately. */
    ASSERT_TRUE(led_sched_tick(&s, 0, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 400);

    /* Still inside the 1.6 ms pulse cycle: nothing. */
    ASSERT_TRUE(!led_sched_tick(&s, 1599, &p));

    /* Otherwise busy, but the next pass is > 2 ms away: nothing queued. */
    ASSERT_TRUE(!led_sched_tick(&s, 1600, &p));

    /* Next revolution approaches within the 2 ms lead window. */
    ASSERT_TRUE(led_sched_tick(&s, 5000, &p));
    ASSERT_TRUE(p.on_us == 400);
    ASSERT_TRUE(p.delay_us > 1000 && p.delay_us < 1200);
    ASSERT_TRUE(!led_sched_tick(&s, 6000, &p));  /* busy until 7683 */
}

static void test_stale_estimate_falls_back_to_status(void) {
    led_sched_t s;
    led_sched_init(&s, 0);
    heading_estimate_t est = { .heading = 0.0f, .omega = 100.0f, .alpha = 0.0f };
    led_sched_on_estimate(&s, &est, 0);
    led_pulse_t p = {0, 0};

    ASSERT_TRUE(led_sched_tick(&s, 0, &p));
    ASSERT_TRUE(p.on_us == 400);  /* strobe */

    /* 300 ms later the estimate is stale: status pattern takes over. */
    ASSERT_TRUE(led_sched_tick(&s, 300000, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);
}

int main(void) {
    RUN_TEST(test_status_blink_period);
    RUN_TEST(test_armed_double_blink);
    RUN_TEST(test_strobe_fires_near_reference);
    RUN_TEST(test_stale_estimate_falls_back_to_status);
    return test_report();
}
