#pragma once

/*
 * Flight recorder: a RAM ring of samples and a small ring of events.
 *
 * Capture is a handful of stores with no formatting, USB or flash calls, so it
 * is safe inside the control loop. log_store.c copies finished sessions to
 * flash and usb_log.c exports them.
 *
 * Samples come at one of two rates. Fight: 50 Hz, about 3.4 minutes in the
 * ring. Test: 1 kHz, about 10 seconds. Every sample carries its own time, so
 * one log can hold both.
 *
 * A session is what gets saved: from a couple of seconds before arming until
 * the robot is disarmed and has stopped. Arming again before the save makes
 * the session longer.
 */

#include <stdint.h>
#include <stdbool.h>

#include "safety/log_record.h"

/* Event record, 8 bytes. */
typedef struct __attribute__((packed)) {
    uint32_t t_ms;
    uint16_t code;         /* event code, see EVT_* below */
    uint16_t arg;          /* event-specific payload */
} fault_event_t;

/* Fault bits (fault_record_t.faults). */
#define FAULT_IMU        (1u << 0)
#define FAULT_EST_STALE  (1u << 1)
#define FAULT_RC_LINK    (1u << 2)
#define FAULT_BAT_LOW    (1u << 3)
#define FAULT_BAT_HALT   (1u << 4)
#define FAULT_ESC_INIT   (1u << 5)
#define FAULT_MOTOR_DROP (1u << 6)
#define FAULT_OVERRUN    (1u << 7)

/* Event codes. */
#define EVT_BOOT          1
#define EVT_ARM           2
#define EVT_DISARM        3
#define EVT_FAULT_SET     4   /* arg = bits newly set */
#define EVT_FAULT_CLEAR   5   /* arg = bits newly cleared */
#define EVT_SENSOR_REINIT 6   /* arg = recovery success */
#define EVT_DUMP_START    7
#define EVT_DUMP_END      8

/* 10240 samples * 40 B = 400 KB, exactly 100 flash sectors; 256 events = 2 KB.
 * The rest of the firmware needs about 25 KB of the RP2350's 520 KB. */
#define FAULT_LOG_SAMPLES 10240
#define FAULT_LOG_EVENTS  256

#define LOG_FIGHT_PERIOD_US 20000u
#define LOG_TEST_PERIOD_US  1000u
/* Keep the test rate this long after disarming, to catch the motors letting go. */
#define LOG_TEST_TAIL_MS    300u

/* Samples kept from before arming: 2 s of standing still at 50 Hz, which gives
 * the resting battery voltage and the sensors' zero offsets. */
#define LOG_PREROLL_SAMPLES 100u
/* Sessions armed for less than this are not worth a flash slot. */
#define LOG_MIN_ARMED_MS    2000u
/* A blip that short is forgotten if the next arming comes later than this. */
#define LOG_BLIP_FORGET_MS  5000u

void fault_log_init(void);

/* ---- capture, core 1 ---- */

/* Call every control tick, before fault_log_due(): tracks sessions. */
void fault_log_set_armed(bool armed, uint32_t now_ms);

/* Is a sample due? `test_rate` is the operator's switch. Keeps the average
 * rate right when the caller's loop period does not divide the sample period. */
bool fault_log_due(uint32_t now_us, uint32_t now_ms, bool test_rate);

/* Append one sample; max_gap_50us is filled in here. */
void fault_log_sample(const fault_record_t *r);

/* Append one event. t_ms is supplied by the caller (the log has no clock
 * dependency so host tests can drive it). Either core. */
void fault_log_event(uint32_t t_ms, uint16_t code, uint16_t arg);

/* Track the worst tick gap; reset by each sample. */
void fault_log_note_gap(uint32_t gap_us);

/* ---- reading ---- */

/* Sample indices count up from boot and never wrap. The ring holds
 * [fault_log_oldest(), fault_log_end()). */
uint32_t fault_log_oldest(void);
uint32_t fault_log_end(void);
uint32_t fault_log_events_stored(void);
bool     fault_log_get_sample(uint32_t index, fault_record_t *out);
bool     fault_log_get_event(uint32_t index_from_oldest, fault_event_t *out);

/* Two readers may each stop capture so that what they read stays put. */
typedef enum { LOG_HOLD_USB = 0, LOG_HOLD_SAVE, LOG_HOLDS } log_hold_t;
void fault_log_hold(log_hold_t who, bool on);
bool fault_log_held(log_hold_t who);

/* ---- sessions, core 0 ---- */

/* True when there is a disarmed session worth saving. */
bool fault_log_session_ready(void);
/* Take its sample range. Hold capture first. */
void fault_log_session_take(uint32_t *first, uint32_t *end);
/* The session taken last is dealt with. */
void fault_log_session_done(void);
