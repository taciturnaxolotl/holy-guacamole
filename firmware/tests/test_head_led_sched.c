#include "test_assert.h"
#include "led/head_led_sched.h"

#include <math.h>

#define AT_FLASH (DRIVER_FORWARD - HEAD_LED_BODY_ANGLE)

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
    heading_estimate_t est = { .heading = AT_FLASH, .omega = 1000.0f, .alpha = 0.0f };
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
    heading_estimate_t est = { .heading = AT_FLASH, .omega = 100.0f, .alpha = 0.0f };
    led_sched_on_estimate(&s, &est, 0);
    led_pulse_t p = {0, 0};

    ASSERT_TRUE(led_sched_tick(&s, 0, &p));
    ASSERT_TRUE(p.on_us == 400);  /* strobe */

    /* 300 ms later the estimate is stale: status pattern takes over. */
    ASSERT_TRUE(led_sched_tick(&s, 300000, &p));
    ASSERT_TRUE(p.delay_us == 0 && p.on_us == 50000);
}

/* The dot is where the frame's LED is mid-flash. Either way round. */
static void test_dot_is_where_stick_up_drives(void) {
    for (int way = -1; way <= 1; way += 2) {
        led_sched_t s;
        led_sched_init(&s, 0);
        float omega = 300.0f * (float)way, x = 0.0f, y = 0.0f;
        int flashes = 0;
        for (uint32_t us = 0; us < 500000u; us += 100u) {
            heading_estimate_t est = { .heading = fmodf(omega * (float)us * 1e-6f, 6.2831853f),
                                       .omega = omega, .alpha = 0.0f };
            led_sched_on_estimate(&s, &est, us);
            led_pulse_t p;
            if (!led_sched_tick(&s, us, &p)) continue;
            float mid = omega * (float)(us + p.delay_us + p.on_us / 2u) * 1e-6f;
            x += cosf(mid + HEAD_LED_BODY_ANGLE);
            y += sinf(mid + HEAD_LED_BODY_ANGLE);
            flashes++;
        }
        ASSERT_TRUE(flashes > 20);
        ASSERT_NEAR(atan2f(y, x), DRIVER_FORWARD, 0.05f);
    }
}

/* Whether any strobe is queued in [from_ms, to_ms) while spinning. */
static bool strobes_between(led_sched_t *s, uint32_t from_ms, uint32_t to_ms) {
    bool any = false;
    led_pulse_t p;
    for (uint32_t us = from_ms * 1000u; us < to_ms * 1000u; us += 500u) {
        heading_estimate_t est = { .heading = AT_FLASH, .omega = 300.0f, .alpha = 0.0f };
        led_sched_on_estimate(s, &est, us);
        if (led_sched_tick(s, us, &p)) any = true;
    }
    return any;
}

static void test_save_ack_blanks_the_dot(void) {
    led_sched_t s;
    led_sched_init(&s, 0);
    ASSERT_TRUE(strobes_between(&s, 0, 100));
    led_sched_ack(&s, true, 100000);             /* saved: one long gap */
    ASSERT_TRUE(!strobes_between(&s, 100, 700));
    ASSERT_TRUE(strobes_between(&s, 700, 800));
    led_sched_ack(&s, false, 800000);            /* rejected: two short gaps */
    ASSERT_TRUE(!strobes_between(&s, 800, 1000));
    ASSERT_TRUE(strobes_between(&s, 1000, 1200));
    ASSERT_TRUE(!strobes_between(&s, 1200, 1400));
    ASSERT_TRUE(strobes_between(&s, 1400, 1500));
}

int main(void) {
    RUN_TEST(test_status_blink_period);
    RUN_TEST(test_armed_double_blink);
    RUN_TEST(test_strobe_fires_near_reference);
    RUN_TEST(test_dot_is_where_stick_up_drives);
    RUN_TEST(test_stale_estimate_falls_back_to_status);
    RUN_TEST(test_save_ack_blanks_the_dot);
    return test_report();
}
