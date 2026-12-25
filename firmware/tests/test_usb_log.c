#include "test_assert.h"
#include "math/crc32.h"
#include "safety/fault_log.h"
#include "safety/log_flash.h"
#include "safety/log_store.h"
#include "safety/usb_log.h"
#include "tusb.h"

#include <stdlib.h>
#include <string.h>

/* ---- a flash chip and a USB host ---- */

static uint8_t flash[LOG_AREA_BYTES] __attribute__((aligned(4)));
bool log_flash_erase(uint32_t o) { memset(&flash[o], 0xFF, LOG_SECTOR); return true; }
bool log_flash_program(uint32_t o, const uint8_t d[LOG_SECTOR]) {
    memcpy(&flash[o], d, LOG_SECTOR);
    return true;
}
const uint8_t *log_flash_at(uint32_t o) { return &flash[o]; }

static char to_robot[64];
static uint32_t to_n, to_at;
static uint8_t from_robot[8192];
static uint32_t from_n;

bool tusb_init(void) { return true; }
void tud_task(void) {}
bool tud_cdc_connected(void) { return true; }
uint32_t tud_cdc_read(void *buf, uint32_t n) {
    (void)n;
    if (to_at == to_n) return 0;
    *(char *)buf = to_robot[to_at++];
    return 1;
}
uint32_t tud_cdc_write_available(void) { return 64; }
uint32_t tud_cdc_write(const void *buf, uint32_t n) {
    if (from_n + n > sizeof from_robot) return 0;
    memcpy(&from_robot[from_n], buf, n);
    from_n += n;
    return n;
}
uint32_t tud_cdc_write_flush(void) { return 0; }

/* Send a command and collect the answer. */
static void ask(const char *command) {
    to_n = (uint32_t)snprintf(to_robot, sizeof to_robot, "%s\n", command);
    to_at = from_n = 0;
    for (int i = 0; i < 200; i++) usb_log_service();
    from_robot[from_n < sizeof from_robot ? from_n : sizeof from_robot - 1] = 0;
}

static bool crc_ok(uint32_t len) {
    uint32_t crc;
    if (from_n != len + 4u) return false;
    memcpy(&crc, &from_robot[len], 4);
    return crc == ~crc32_update(CRC32_INIT, from_robot, len);
}

static uint32_t u32_at(uint32_t at) {
    uint32_t v;
    memcpy(&v, &from_robot[at], 4);
    return v;
}

/* Download log n as the dashboard does; check every sample's number. */
static bool download(uint32_t n, uint32_t count, uint32_t first) {
    char cmd[32];
    snprintf(cmd, sizeof cmd, "BBEGIN %u", n);
    ask(cmd);
    if (memcmp(from_robot, "GUAC", 4) != 0 || u32_at(12) != count) return false;
    uint32_t events = u32_at(8);
    if (events == 0 || !crc_ok(16 + events * 8)) return false;
    for (uint32_t at = 0; at < count; at += 24) {
        uint32_t want = count - at < 24 ? count - at : 24;
        snprintf(cmd, sizeof cmd, "BREAD %u %u", at, want);
        ask(cmd);
        if (memcmp(from_robot, "GCHK", 4) != 0 || u32_at(4) != at ||
            !crc_ok(12 + want * (uint32_t)sizeof(fault_record_t))) return false;
        for (uint32_t i = 0; i < want; i++)
            if (u32_at(12 + i * (uint32_t)sizeof(fault_record_t)) != first + at + i) return false;
    }
    ask("BEND");
    return strcmp((char *)from_robot, "OK\n") == 0 && !fault_log_held(LOG_HOLD_USB);
}

static uint32_t stamp, now_ms;
static void session(uint32_t n) {
    fault_log_set_armed(true, now_ms += 1000);
    fault_log_set_armed(true, now_ms += 3000);
    fault_log_event(now_ms, EVT_ARM, 2);
    for (uint32_t i = 0; i < n; i++) {
        fault_record_t r = { .t_10us = stamp++ };
        fault_log_sample(&r);
    }
    fault_log_set_armed(false, now_ms += 1);
}

static void test_download_saved_and_ram_logs(void) {
    memset(flash, 0xFF, sizeof flash);
    fault_log_init();
    log_store_init();
    usb_log_init();
    session(1000);
    while (log_store_service(true) != LOG_STORE_IDLE) {}
    session(431);
    while (log_store_service(true) != LOG_STORE_IDLE) {}
    session(50);

    ask("LOGS");
    ASSERT_TRUE(strstr((char *)from_robot, "LOG n=1 seq=2 samples=431 ms=4\n") != NULL);
    ASSERT_TRUE(strstr((char *)from_robot, "LOG n=2 seq=1 samples=1000 ms=9\nLOGS 2\n") != NULL);
    ASSERT_TRUE(download(1, 431, 1000));
    ASSERT_TRUE(download(2, 1000, 0));
    ASSERT_TRUE(download(0, 1481, 0));
}

static void test_gyro(void) {
    usb_log_gyro(1.0f, -0.5f, 0.0f);
    ask("GYRO");
    ASSERT_TRUE(strcmp((char *)from_robot, "GYRO x=57.3 y=-28.6 z=0.0\n") == 0);
}

static void test_bad_requests(void) {
    ask("BBEGIN 9");
    ASSERT_TRUE(strcmp((char *)from_robot, "no such log\n") == 0);
    ASSERT_TRUE(!fault_log_held(LOG_HOLD_USB));
    ask("BREAD 0 24");      /* without BBEGIN: an empty chunk, not old data */
    ASSERT_TRUE(from_n == 16 && crc_ok(12));
}

static void test_text_dump(void) {
    fault_log_init();
    fault_record_t r = { .t_10us = 123456, .omega = -32 * 300, .rpm_a = 8123,
                         .batt_mv = 12345, .flags = LOG_ARMED, .stick_x = -127 };
    fault_log_sample(&r);
    ask("DUMP");
    ASSERT_TRUE(strstr((char *)from_robot, "BEGIN DUMP samples=1") != NULL);
    ASSERT_TRUE(strstr((char *)from_robot, "S 1234.56 0.0 -300.00 ") != NULL);
    ASSERT_TRUE(strstr((char *)from_robot, " 8123 0 12345 ") != NULL);
    ASSERT_TRUE(strstr((char *)from_robot, "END DUMP\n") != NULL);
    ASSERT_TRUE(!fault_log_held(LOG_HOLD_USB));
}

int main(void) {
    RUN_TEST(test_download_saved_and_ram_logs);
    RUN_TEST(test_gyro);
    RUN_TEST(test_bad_requests);
    RUN_TEST(test_text_dump);
    return test_report();
}
