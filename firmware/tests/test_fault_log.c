#include "test_assert.h"
#include "safety/fault_log.h"

static fault_record_t mk(uint32_t t) {
    fault_record_t r = {0};
    r.t_10us = t;
    return r;
}

static void add(uint32_t from, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        fault_record_t r = mk(from + i);
        fault_log_sample(&r);
    }
}

static void test_ring_keeps_the_newest(void) {
    fault_log_init();
    fault_record_t got;
    add(0, 2);
    ASSERT_TRUE(fault_log_oldest() == 0 && fault_log_end() == 2);
    ASSERT_TRUE(fault_log_get_sample(1, &got) && got.t_10us == 1);
    ASSERT_TRUE(!fault_log_get_sample(2, &got));

    add(2, FAULT_LOG_SAMPLES + 8);
    ASSERT_TRUE(fault_log_oldest() == 10 && fault_log_end() == FAULT_LOG_SAMPLES + 10);
    ASSERT_TRUE(!fault_log_get_sample(9, &got));
    for (uint32_t i = fault_log_oldest(); i < fault_log_end(); i++) {
        ASSERT_TRUE(fault_log_get_sample(i, &got) && got.t_10us == i);
    }
}

static void test_hold_and_gap(void) {
    fault_log_init();
    fault_log_note_gap(500);
    fault_log_note_gap(1210);
    add(0, 1);
    fault_record_t got;
    ASSERT_TRUE(fault_log_get_sample(0, &got) && got.max_gap_50us == 25);

    fault_log_note_gap(300);
    fault_log_hold(LOG_HOLD_USB, true);
    fault_log_hold(LOG_HOLD_SAVE, true);
    add(1, 1);
    fault_log_hold(LOG_HOLD_USB, false);
    add(1, 1);
    ASSERT_TRUE(fault_log_end() == 1);      /* either hold stops capture */
    fault_log_hold(LOG_HOLD_SAVE, false);
    add(1, 1);
    ASSERT_TRUE(fault_log_get_sample(1, &got) && got.max_gap_50us == 6);
}

static void test_events(void) {
    fault_log_init();
    fault_event_t ev;
    fault_log_event(11, EVT_ARM, 1);
    fault_log_hold(LOG_HOLD_SAVE, true);
    fault_log_event(22, EVT_DISARM, 2);     /* a save does not stop events */
    ASSERT_TRUE(fault_log_get_event(0, &ev) && ev.t_ms == 11 && ev.code == EVT_ARM);
    ASSERT_TRUE(fault_log_get_event(1, &ev) && ev.t_ms == 22 && ev.code == EVT_DISARM);
    ASSERT_TRUE(!fault_log_get_event(2, &ev));
    for (uint32_t i = 0; i < FAULT_LOG_EVENTS; i++) fault_log_event(i, EVT_FAULT_SET, 0);
    ASSERT_TRUE(fault_log_events_stored() == FAULT_LOG_EVENTS);
    ASSERT_TRUE(fault_log_get_event(0, &ev) && ev.t_ms == 0);
    ASSERT_TRUE(fault_log_get_event(FAULT_LOG_EVENTS - 1, &ev) &&
                ev.t_ms == FAULT_LOG_EVENTS - 1);
}

/* Run a control loop with an awkward 570 us period for `ms`, across the 32-bit
 * microsecond wrap, and count the samples. */
static uint32_t clock_us, clock_ms_x1000;
static uint32_t run(uint32_t ms, bool test_rate, bool armed) {
    uint32_t n = 0;
    for (uint32_t t = 0; t < ms * 1000u; t += 570u) {
        clock_us += 570u;
        clock_ms_x1000 += 570u;
        fault_log_set_armed(armed, clock_ms_x1000 / 1000u);
        if (fault_log_due(clock_us, clock_ms_x1000 / 1000u, test_rate)) {
            n++;
            add(0, 1);
        }
    }
    return n;
}

static void test_rates(void) {
    fault_log_init();
    clock_us = 0xFFFFFFFFu - 1500000u;
    clock_ms_x1000 = 1000000u;
    ASSERT_NEAR((float)run(1000, true, false), 50.0f, 1.0f);    /* idle: slow */
    ASSERT_NEAR((float)run(1000, true, true), 1000.0f, 3.0f);
    ASSERT_NEAR((float)run(1000, true, false), 335.0f, 4.0f);   /* 300 ms tail */
    ASSERT_NEAR((float)run(1000, false, true), 50.0f, 1.0f);
    fault_record_t got;
    fault_log_get_sample(100, &got);
    ASSERT_TRUE(got.flags & LOG_FAST);
    fault_log_get_sample(fault_log_end() - 1, &got);
    ASSERT_TRUE(!(got.flags & LOG_FAST));
}

static void test_sessions(void) {
    fault_log_init();
    uint32_t first, end;
    add(0, 500);
    ASSERT_TRUE(!fault_log_session_ready());
    fault_log_set_armed(true, 10000);
    fault_log_set_armed(true, 14000);
    add(500, 200);
    ASSERT_TRUE(!fault_log_session_ready());    /* still armed */
    fault_log_set_armed(false, 14001);
    ASSERT_TRUE(fault_log_session_ready());

    /* Arming again before the save extends the session. */
    fault_log_set_armed(true, 15000);
    ASSERT_TRUE(!fault_log_session_ready());
    fault_log_set_armed(false, 15100);
    ASSERT_TRUE(fault_log_session_ready());
    fault_log_session_take(&first, &end);
    ASSERT_TRUE(first == 500 - LOG_PREROLL_SAMPLES && end == 700);
    fault_log_session_done();
    ASSERT_TRUE(!fault_log_session_ready());

    /* The next one does not repeat samples that are already saved. */
    add(700, 30);
    fault_log_set_armed(true, 20000);
    fault_log_set_armed(true, 23000);
    fault_log_set_armed(false, 23001);
    fault_log_session_take(&first, &end);
    ASSERT_TRUE(first == 700 && end == 730);
    fault_log_session_done();
}

static void test_blips_are_ignored(void) {
    fault_log_init();
    uint32_t first, end;
    fault_log_set_armed(true, 1000);
    fault_log_set_armed(true, 1500);
    fault_log_set_armed(false, 1501);
    ASSERT_TRUE(!fault_log_session_ready());
    add(0, 3000);
    fault_log_set_armed(true, 60000);           /* much later: a new session */
    fault_log_set_armed(true, 63000);
    fault_log_set_armed(false, 63001);
    ASSERT_TRUE(fault_log_session_ready());
    fault_log_session_take(&first, &end);
    ASSERT_TRUE(first == 3000 - LOG_PREROLL_SAMPLES);
}

static void test_quantising(void) {
    ASSERT_TRUE(log_quant(1e9f, 32.0f, -32768, 32767) == 32767);
    ASSERT_TRUE(log_quant(-1e9f, 32.0f, -32768, 32767) == -32768);
    ASSERT_TRUE(log_quant(NAN, 1.0f, 0, 255) == 0);
    ASSERT_TRUE(log_quant(-419.0f, LOG_OMEGA_PER_RADS, -32768, 32767) == -13408);
    ASSERT_NEAR((float)log_quant_turn16(3.14159265f), 32768.0f, 1.0f);
    ASSERT_NEAR((float)log_quant_turn16(-1.5707963f), 49152.0f, 1.0f);
    ASSERT_TRUE(log_quant_age(UINT64_MAX, 100) == 255 && log_quant_age(1250, 100) == 12);
}

int main(void) {
    RUN_TEST(test_ring_keeps_the_newest);
    RUN_TEST(test_hold_and_gap);
    RUN_TEST(test_events);
    RUN_TEST(test_rates);
    RUN_TEST(test_sessions);
    RUN_TEST(test_blips_are_ignored);
    RUN_TEST(test_quantising);
    return test_report();
}
