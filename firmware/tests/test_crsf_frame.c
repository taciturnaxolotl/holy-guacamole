#include "test_assert.h"
#include "crsf/crsf_frame.h"

static void test_battery_frame(void) {
    uint8_t f[CRSF_BATTERY_BYTES];
    crsf_battery_frame(f, 12.34f);
    ASSERT_TRUE(f[0] == 0xC8 && f[1] == 10 && f[2] == 0x08);
    ASSERT_TRUE(((f[3] << 8) | f[4]) == 123);
    for (int i = 5; i < 11; i++) ASSERT_TRUE(f[i] == 0);
    /* A CRC over the message and its own CRC comes to nothing. */
    ASSERT_TRUE(crsf_crc8(&f[2], 10) == 0);

    crsf_battery_frame(f, -1.0f);
    ASSERT_TRUE(f[3] == 0 && f[4] == 0);
}

/* The standard check value of CRC-8/DVB-S2, the one CRSF uses. */
static void test_crc(void) {
    ASSERT_TRUE(crsf_crc8((const uint8_t *)"123456789", 9) == 0xBC);
}

int main(void) {
    RUN_TEST(test_battery_frame);
    RUN_TEST(test_crc);
    return test_report();
}
