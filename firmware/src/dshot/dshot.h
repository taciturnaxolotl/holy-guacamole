#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "hardware/pio.h"

/* DSHOT throttle command range */
#define DSHOT_MIN_THROTTLE  48
#define DSHOT_MAX_THROTTLE  2047
#define DSHOT_STOP          0

/* Motor pole count for RPM calculation (D2822: 14 poles = 7 pole pairs) */
#define MOTOR_POLE_PAIRS    7

/* AM32 extended telemetry frame types (EDT). */
#define DSHOT_EXT_TEMP     0x02
#define DSHOT_EXT_VOLTAGE  0x04
#define DSHOT_EXT_CURRENT  0x06

typedef struct {
    uint32_t rpm;
    uint16_t reads;        /* good telemetry frames decoded */
    uint16_t errors;       /* frames rejected (start bit / GCR / CRC) */
    int8_t   temp_c;       /* EDT temperature, deg C (INT8_MIN = never seen) */
    uint16_t voltage_cv;   /* EDT pack voltage, centivolts (0 = never seen) */
    uint16_t current_ca;   /* EDT current, centiamps (0 = never seen) */
} dshot_telemetry_t;

typedef struct dshot_esc {
    PIO      pio;
    uint     sm;
    uint     gpio;
    bool     initialized;
    uint32_t sent;         /* frames successfully queued to the PIO */
    uint16_t dropped;      /* frames lost to a full TX FIFO (sticky counter) */
    uint32_t last_tele_ms; /* caller-stamped time of last good decode */
    dshot_telemetry_t telemetry;
} dshot_esc_t;

/* Load the DSHOT PIO program once. Must be called before dshot_init.
 * Returns true on success. Safe to call multiple times (idempotent). */
bool dshot_load_program(PIO pio);

/* Initialize a bidirectional DSHOT600 ESC on the given GPIO.
 * Each ESC needs its own PIO state machine. Returns true on success.
 * dshot_load_program must have been called first. */
bool dshot_init(dshot_esc_t *esc, PIO pio, uint gpio);

/* Send a raw DSHOT command (0-2047). Must be called at >= 200Hz.
 * Returns false if the frame was dropped (TX FIFO full or not initialized). */
bool dshot_send(dshot_esc_t *esc, uint16_t command);

/* Set throttle as a fraction [0.0, 1.0]. Maps to DSHOT command range.
 * Returns false if the frame was dropped. */
bool dshot_set_throttle(dshot_esc_t *esc, float throttle);

/* Check for and decode pending telemetry. Returns true if new data available. */
bool dshot_read_telemetry(dshot_esc_t *esc);
