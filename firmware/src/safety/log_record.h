#pragma once

/*
 * One flight-log sample and the units it is stored in. Shared by the firmware,
 * the simulator's log_fit tool and the tests. tools/dashboard/index.html
 * decodes the same layout by hand: change both, and bump LOG_FORMAT_VERSION.
 */

#include <stdbool.h>
#include <stdint.h>

#include "imu/imu_spi.h"

#define LOG_FORMAT_VERSION 2u

/* 40 bytes, little-endian, no padding. */
typedef struct {
    uint32_t t_10us;        /* time since boot, 10 us units (wraps at 11.9 h) */
    uint16_t heading;       /* estimated heading, 65536 = one turn */
    int16_t  omega;         /* estimated spin, 1/32 rad/s: good to 9,700 rpm */
    /* Raw sensor counts, chip axes. estimation/imu_convert.c scales them. */
    int16_t  a_xyz[3];      /* IMU A high-g */
    int16_t  a_gyro_z;
    int16_t  b_xy[2];
    int16_t  c_xy[2];
    uint16_t rpm_a, rpm_b;  /* motor rpm from the ESCs; 0 = no fresh reading */
    uint16_t batt_mv;       /* pack, after the 50 ms filter */
    uint8_t  throttle_a, throttle_b;    /* 255 = full */
    int8_t   stick_x, stick_y;          /* 127 = full */
    uint8_t  heading_trim;  /* subtracted from heading to steer, 256 = one turn */
    uint8_t  flags;         /* LOG_* below */
    uint8_t  faults;        /* FAULT_* in fault_log.h */
    uint8_t  rc_age_4ms;    /* age of the last radio frame, 255 = 1 s or never */
    uint8_t  est_age_100us; /* age of the IMU reading, 255 = 25 ms or never */
    uint8_t  max_gap_50us;  /* worst control-tick gap since the last sample */
} fault_record_t;

_Static_assert(sizeof(fault_record_t) == 40, "log record layout changed");

#define LOG_ARMED      0x01u
#define LOG_MODE_SHIFT 1        /* two bits: drive_mode_t */
#define LOG_MODE_MASK  0x06u
#define LOG_ATTACK     0x08u
#define LOG_CAL        0x10u    /* LED calibration running */
#define LOG_FAST       0x20u    /* taken at the 1 kHz test rate */

#define LOG_OMEGA_PER_RADS 32.0f

/* Round and clamp to a field's range. */
static inline int32_t log_quant(float v, float scale, int32_t lo, int32_t hi) {
    float x = v * scale;
    if (!(x > (float)lo)) return lo;    /* also catches NaN */
    if (x >= (float)hi) return hi;
    return (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
}

static inline uint8_t log_quant_age(uint64_t age_us, uint32_t unit_us) {
    uint64_t n = age_us / unit_us;
    return n > 255u ? 255u : (uint8_t)n;
}

static inline uint16_t log_quant_turn16(float rad) {
    return (uint16_t)(int32_t)(rad * (65536.0f / 6.28318530718f));
}

static inline void log_set_imu(fault_record_t *r, const imu_sample_t s[IMU_COUNT]) {
    r->a_xyz[0] = s[IMU_A].accel_x;
    r->a_xyz[1] = s[IMU_A].accel_y;
    r->a_xyz[2] = s[IMU_A].accel_z;
    r->a_gyro_z = s[IMU_A].gyro_z;
    r->b_xy[0] = s[IMU_B].accel_x;
    r->b_xy[1] = s[IMU_B].accel_y;
    r->c_xy[0] = s[IMU_C].accel_x;
    r->c_xy[1] = s[IMU_C].accel_y;
}

/* The channels that were not logged come back as zero. */
static inline void log_get_imu(const fault_record_t *r, imu_sample_t s[IMU_COUNT]) {
    s[IMU_A] = (imu_sample_t){ .accel_x = r->a_xyz[0], .accel_y = r->a_xyz[1],
                               .accel_z = r->a_xyz[2], .gyro_z = r->a_gyro_z };
    s[IMU_B] = (imu_sample_t){ .accel_x = r->b_xy[0], .accel_y = r->b_xy[1] };
    s[IMU_C] = (imu_sample_t){ .accel_x = r->c_xy[0], .accel_y = r->c_xy[1] };
}
