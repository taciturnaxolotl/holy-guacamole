#pragma once

/*
 * Pure scheduling for the TinySLED heading/status LED.
 *
 * Decides when the next pulse should fire and how long it should last; the
 * hardware layer (head_led.c) turns that into a PIO one-shot. Kept free of
 * pico headers so the blink and strobe timing can be unit-tested.
 *
 * Spinning with a fresh heading estimate: one 400 us strobe per revolution,
 * timed so that the stationary dot it paints is where stick up drives to.
 * Otherwise the LED blinks the current status code.
 */

#include <stdbool.h>
#include <stdint.h>
#include "estimation/heading_estimate.h"

/* Where the TinySLEDs sit in the frame, from body +x: LED_ANG in
 * cad/scripts/generate/concept_v33.py. */
#define HEAD_LED_BODY_ANGLE 3.92699082f    /* 225 deg */
/* Stick up drives along +90 deg of the heading reference. */
#define DRIVER_FORWARD      1.57079633f

typedef enum {
    HEAD_LED_NO_LINK = 0,   /* boot, RC link never seen */
    HEAD_LED_DISARMED,
    HEAD_LED_ARMED,
    HEAD_LED_LOW_BATTERY,
    HEAD_LED_FAILSAFE,      /* RC link lost or stale after being up */
    HEAD_LED_IMU_FAULT,
    HEAD_LED_LOG_SAVED,     /* the flight log just reached flash */
} head_led_status_t;

/* A pulse to queue now: wait delay_us, then hold the LED on for on_us. */
typedef struct {
    uint32_t delay_us;
    uint32_t on_us;
} led_pulse_t;

typedef struct {
    head_led_status_t status;
    uint32_t period_start_us;
    uint8_t  blink_idx;
    uint32_t busy_until_us;
    float    heading;
    float    omega;
    uint32_t update_us;
    bool     have_estimate;
    uint32_t ack_us;
    uint8_t  ack;            /* 0 none, 1 saved, 2 rejected */
} led_sched_t;

void led_sched_init(led_sched_t *s, uint32_t now_us);

/* Select the status pattern shown while not spinning. */
void led_sched_set_status(led_sched_t *s, head_led_status_t status);

/* Feed a fresh heading estimate (call when a new one is available). */
void led_sched_on_estimate(led_sched_t *s, const heading_estimate_t *est,
                           uint32_t now_us);

/* Answer a calibration save by blanking the spinning dot: one long gap for
 * saved, two short gaps for rejected. */
void led_sched_ack(led_sched_t *s, bool ok, uint32_t now_us);

/* Advance the schedule. Returns true and fills *out when a pulse is due. */
bool led_sched_tick(led_sched_t *s, uint32_t now_us, led_pulse_t *out);
