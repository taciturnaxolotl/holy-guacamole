#pragma once

/*
 * CRSF frame building, with no hardware in it so that the host tests can run it.
 * [sync] [length of the rest] [type] [payload] [crc of type and payload]
 */

#include <stdint.h>

#define CRSF_SYNC            0xC8
#define CRSF_TYPE_BATTERY    0x08
#define CRSF_BATTERY_BYTES   12u

/* CRC8, poly 0xD5. */
static inline uint8_t crsf_crc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

/* Battery telemetry, which EdgeTX shows as RxBt. Only the voltage is filled in:
 * the robot does not measure current, charge used or percentage, so they read 0. */
static inline void crsf_battery_frame(uint8_t out[CRSF_BATTERY_BYTES], float volts) {
    float tenths = volts * 10.0f + 0.5f;
    uint16_t dv = tenths > 0.0f ? (tenths < 65535.0f ? (uint16_t)tenths : 65535u) : 0u;
    for (unsigned i = 0; i < CRSF_BATTERY_BYTES; i++) out[i] = 0;
    out[0] = CRSF_SYNC;
    out[1] = CRSF_BATTERY_BYTES - 2u;
    out[2] = CRSF_TYPE_BATTERY;
    out[3] = (uint8_t)(dv >> 8);
    out[4] = (uint8_t)dv;
    out[CRSF_BATTERY_BYTES - 1u] = crsf_crc8(&out[2], CRSF_BATTERY_BYTES - 3u);
}
