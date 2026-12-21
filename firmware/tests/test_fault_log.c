#include "test_assert.h"
#include "safety/fault_log.h"

static fault_record_t mk(uint32_t t) {
    fault_record_t r = {0};
    r.t_ms = t; r.rc_age_ms = 10; r.est_age_ms = 20;
    r.batt_mv = 3700; r.max_gap_us = 0; r.faults = FAULT_IMU;
    r.armed = 1; r.mode = 1;
    return r;
}

static void test_fifo_and_wrap(void) {
    fault_log_init();
    fault_record_t r = mk(1);
    fault_log_sample(&r);
    ASSERT_TRUE(fault_log_sample_count() == 1);
    r = mk(2); fault_log_sample(&r);
    ASSERT_TRUE(fault_log_sample_count() == 2);
    fault_record_t got;
    ASSERT_TRUE(fault_log_get_sample(0, &got) && got.t_ms == 1);
    ASSERT_TRUE(fault_log_get_sample(1, &got) && got.t_ms == 2);
    ASSERT_TRUE(!fault_log_get_sample(2, &got));

    /* Write past capacity: oldest records are evicted, count stays monotonic. */
    for (uint32_t i = 2; i < FAULT_LOG_SAMPLES + 10; i++) {
        r = mk(i + 1); fault_log_sample(&r);
    }
    ASSERT_TRUE(fault_log_sample_count() == FAULT_LOG_SAMPLES + 10);
    ASSERT_TRUE(fault_log_samples_stored() == FAULT_LOG_SAMPLES);
    ASSERT_TRUE(!fault_log_get_sample(FAULT_LOG_SAMPLES + 9, &got));  /* cap */
    for (uint32_t i = 0; i < FAULT_LOG_SAMPLES; i++) {
        ASSERT_TRUE(fault_log_get_sample(i, &got));
        ASSERT_TRUE(got.t_ms == i + 11);
    }
}

static void test_pause_coherence_and_gap(void) {
    fault_log_init();
    fault_log_note_gap(500);
    fault_log_note_gap(1200);
    fault_record_t r = mk(7); r.max_gap_us = 0;
    fault_log_sample(&r);
    fault_record_t got;
    ASSERT_TRUE(fault_log_get_sample(0, &got));
    ASSERT_TRUE(got.max_gap_us == 1200);

    fault_log_note_gap(300);
    fault_log_pause();
    r = mk(8); fault_log_sample(&r);
    ASSERT_TRUE(fault_log_sample_count() == 1);  // paused: dropped
    fault_log_resume();
    r = mk(9); fault_log_sample(&r);
    ASSERT_TRUE(fault_log_sample_count() == 2);
    ASSERT_TRUE(fault_log_get_sample(1, &got) && got.max_gap_us == 300);
}

static void test_events(void) {
    fault_log_init();
    fault_log_event(11, EVT_ARM, 1);
    fault_log_event(22, EVT_DISARM, 2);
    fault_event_t ev;
    ASSERT_TRUE(fault_log_get_event(0, &ev) && ev.t_ms == 11 && ev.code == EVT_ARM);
    ASSERT_TRUE(fault_log_get_event(1, &ev) && ev.t_ms == 22 && ev.code == EVT_DISARM);
    ASSERT_TRUE(!fault_log_get_event(2, &ev));
    for (int i = 0; i < FAULT_LOG_EVENTS; i++)
        fault_log_event(i, EVT_FAULT_SET, i);
    ASSERT_TRUE(fault_log_event_count() == FAULT_LOG_EVENTS + 2);
    /* Ring wrapped twice over (258 total, 256 capacity): entry 0 is t_ms=0,
     * entry 1 is t_ms=1 (originals 11 and 22 are long gone). */
    ASSERT_TRUE(fault_log_get_event(0, &ev) && ev.t_ms == 0);
    ASSERT_TRUE(fault_log_get_event(1, &ev) && ev.t_ms == 1);
    ASSERT_TRUE(!fault_log_get_event(FAULT_LOG_EVENTS + 2, &ev));
}

int main(void) {
    RUN_TEST(test_fifo_and_wrap);
    RUN_TEST(test_pause_coherence_and_gap);
    RUN_TEST(test_events);
    return test_report();
}
