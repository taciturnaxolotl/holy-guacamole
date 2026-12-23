#include "test_assert.h"
#include "safety/fault_log.h"
#include "safety/log_flash.h"
#include "safety/log_store.h"

#include <string.h>

/* A flash chip: erase sets every bit, programming can only clear bits. */
static uint8_t flash[LOG_AREA_BYTES] __attribute__((aligned(4)));
static uint32_t erases, programs;
static bool refuse;

bool log_flash_erase(uint32_t offset) {
    if (refuse) return false;
    erases++;
    memset(&flash[offset], 0xFF, LOG_SECTOR);
    return true;
}
bool log_flash_program(uint32_t offset, const uint8_t data[LOG_SECTOR]) {
    if (refuse) return false;
    programs++;
    for (uint32_t i = 0; i < LOG_SECTOR; i++) flash[offset + i] &= data[i];
    return true;
}
const uint8_t *log_flash_at(uint32_t offset) { return &flash[offset]; }

static uint32_t now_ms, stamp;

static void boot(void) {
    now_ms = 0;
    refuse = false;
    fault_log_init();
    log_store_init();
}

/* Arm for 3 s, log n samples numbered from `stamp`, disarm. */
static void session(uint32_t n) {
    fault_log_set_armed(true, now_ms += 1000);
    fault_log_set_armed(true, now_ms += 3000);
    for (uint32_t i = 0; i < n; i++) {
        fault_record_t r = { .t_10us = stamp++, .rpm_a = (uint16_t)n };
        fault_log_sample(&r);
    }
    fault_log_event(now_ms, EVT_DISARM, (uint16_t)n);
    fault_log_set_armed(false, now_ms += 1);
}

/* Service until idle. Returns how many logs were saved. */
static int settle(void) {
    int saved = 0;
    for (int i = 0; i < 2000; i++) {
        log_store_result_t r = log_store_service(true);
        if (r == LOG_STORE_SAVED) saved++;
        if (r == LOG_STORE_IDLE) return saved;
    }
    return -1;
}

/* Is the n-th newest log the session of `count` samples ending at `last`? */
static bool holds(uint32_t n, uint32_t count, uint32_t last) {
    log_view_t v;
    if (!log_store_get(n, &v) || v.n_samples < count) return false;
    for (uint32_t i = 0; i < count; i++) {
        const fault_record_t *r = &v.samples[v.n_samples - 1u - i];
        if (r->t_10us != last - i || r->rpm_a != count) return false;
    }
    return v.n_events > 0 && v.events[v.n_events - 1u].arg == count;
}

static void test_saves_and_survives_reboot(void) {
    memset(flash, 0x5A, sizeof flash);      /* whatever was there before */
    boot();
    log_view_t v;
    ASSERT_TRUE(!log_store_get(0, &v));
    session(777);
    ASSERT_TRUE(settle() == 1);
    ASSERT_TRUE(holds(0, 777, stamp - 1));
    boot();
    ASSERT_TRUE(holds(0, 777, stamp - 1));
    ASSERT_TRUE(!log_store_get(1, &v));
}

static void test_full_ring(void) {
    memset(flash, 0xFF, sizeof flash);
    boot();
    session(FAULT_LOG_SAMPLES + 1234);
    ASSERT_TRUE(settle() == 1);
    log_view_t v;
    ASSERT_TRUE(log_store_get(0, &v) && v.n_samples == FAULT_LOG_SAMPLES);
    ASSERT_TRUE(v.samples[0].t_10us == stamp - FAULT_LOG_SAMPLES);
    ASSERT_TRUE(v.samples[v.n_samples - 1].t_10us == stamp - 1);
}

static void test_keeps_the_newest_logs(void) {
    memset(flash, 0xFF, sizeof flash);
    boot();
    uint32_t last[7];
    for (uint32_t i = 0; i < 7; i++) {
        session(300 + i);
        last[i] = stamp - 1;
        ASSERT_TRUE(settle() == 1);
        if (i == 4) { uint32_t s = stamp; boot(); stamp = s; settle(); }
    }
    for (uint32_t n = 0; n < LOG_SLOTS - 1; n++) ASSERT_TRUE(holds(n, 306 - n, last[6 - n]));
    log_view_t v;
    ASSERT_TRUE(!log_store_get(LOG_SLOTS - 1, &v));
}

/* The next slot is erased ahead of time, so a save is only programming. */
static void test_save_needs_no_erase(void) {
    memset(flash, 0x00, sizeof flash);
    boot();
    session(5000);
    settle();
    erases = programs = 0;
    session(5000);
    while (log_store_service(true) != LOG_STORE_SAVED) {}
    ASSERT_TRUE(erases == 0);
    ASSERT_TRUE(programs == 50);            /* 49 sectors of samples + header */
}

/* Cut the power after every possible number of flash writes. The older log must
 * survive, the new one is either whole or absent, and the next save works. */
static void test_power_cut_anywhere(void) {
    for (uint32_t cut = 0; cut < 14; cut++) {
        memset(flash, 0xFF, sizeof flash);
        boot();
        session(400);
        uint32_t old_last = stamp - 1;
        settle();
        session(900);
        uint32_t new_last = stamp - 1;
        for (uint32_t i = 0; i < cut; i++) log_store_service(true);
        boot();
        bool saved = holds(0, 900, new_last);
        log_view_t v;
        ASSERT_TRUE(holds(saved ? 1 : 0, 400, old_last));
        ASSERT_TRUE(!log_store_get(saved ? 2 : 1, &v));
        session(200);
        ASSERT_TRUE(settle() == 1);
        ASSERT_TRUE(holds(0, 200, stamp - 1));
        ASSERT_TRUE(holds(saved ? 2 : 1, 400, old_last));
    }
}

/* Arming in the middle of a save drops it at once and loses nothing. */
static void test_arming_interrupts_a_save(void) {
    memset(flash, 0xFF, sizeof flash);
    boot();
    session(3000);
    for (int i = 0; i < 10; i++) log_store_service(true);
    ASSERT_TRUE(fault_log_held(LOG_HOLD_SAVE));
    fault_log_set_armed(true, now_ms += 10);
    ASSERT_TRUE(log_store_service(false) == LOG_STORE_IDLE);
    ASSERT_TRUE(!fault_log_held(LOG_HOLD_SAVE));
    fault_log_set_armed(false, now_ms += 10);
    ASSERT_TRUE(settle() == 1);
    ASSERT_TRUE(holds(0, 3000, stamp - 1));
}

static void test_dead_flash_gives_up(void) {
    memset(flash, 0xFF, sizeof flash);
    boot();
    session(500);
    refuse = true;
    int failed = 0, saved = 0;
    for (int i = 0; i < 300; i++) {
        log_store_result_t r = log_store_service(true);
        failed += r == LOG_STORE_FAILED;
        saved += r == LOG_STORE_SAVED;
    }
    ASSERT_TRUE(failed == 1 && saved == 0);
    ASSERT_TRUE(!fault_log_held(LOG_HOLD_SAVE));
}

int main(void) {
    RUN_TEST(test_saves_and_survives_reboot);
    RUN_TEST(test_full_ring);
    RUN_TEST(test_keeps_the_newest_logs);
    RUN_TEST(test_save_needs_no_erase);
    RUN_TEST(test_power_cut_anywhere);
    RUN_TEST(test_arming_interrupts_a_save);
    RUN_TEST(test_dead_flash_gives_up);
    return test_report();
}
