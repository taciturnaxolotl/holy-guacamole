#pragma once

/*
 * Bounded RAM flight recorder.
 *
 * Two rings: a fixed-rate sample ring and a small event ring for fault
 * transitions. Capture is a handful of stores with no formatting, USB or
 * flash calls, so it is safe inside the 1 kHz / 2 kHz loops. Export is a
 * separate, explicitly-called path (see usb_log.c) that never runs from
 * the control loop.
 *
 * RAM only: contents do not survive reset or power loss. Persistence, if
 * ever wanted, belongs in a physically-inhibited service state using the
 * SDK flash API with the other core locked out -- never while armed.
 */

#include <stdint.h>
#include <stdbool.h>

/* One sample record, 24 bytes, packed little-endian. */
typedef struct __attribute__((packed)) {
    uint32_t t_ms;         /* milliseconds since boot */
    uint16_t rc_age_ms;    /* age of last valid RC frame (0xffff = never) */
    uint16_t est_age_ms;   /* age of last heading estimate (0xffff = none) */
    uint16_t batt_mv;      /* filtered pack voltage, mV */
    uint16_t max_gap_us;   /* worst control-tick gap since previous record */
    uint16_t faults;       /* fault bitmask, see FAULT_* below */
    int16_t  heading_cdeg; /* estimated heading, centidegrees [0,36000) */
    int16_t  omega_crads;  /* estimated omega, centirad/s (clamped +-327) */
    uint16_t rpm_a;        /* ESC A telemetry RPM */
    uint16_t rpm_b;        /* ESC B telemetry RPM */
    uint8_t  armed;        /* arming state at capture */
    uint8_t  mode;         /* drive mode at capture */
} fault_record_t;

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

/* Ring sizes. 8192 samples * 24 B = 192 KB (~164 s at 50 Hz);
 * 256 events * 8 B = 2 KB. Both fit comfortably in the 520 KB SRAM. */
#define FAULT_LOG_SAMPLES 8192
#define FAULT_LOG_EVENTS  256

void fault_log_init(void);

/* Append one sample. Cheap: bounded stores only. Called from core 1 at
 * the record rate (main.c decimates its ~2 kHz loop to 50 Hz). */
void fault_log_sample(const fault_record_t *r);

/* Append one event. Cheap. t_ms is supplied by the caller (the log has
 * no clock dependency so host tests can drive it). */
void fault_log_event(uint32_t t_ms, uint16_t code, uint16_t arg);

/* Track the worst tick gap; reset by each sample. Core 1 only. */
void fault_log_note_gap(uint32_t gap_us);

/* Snapshot access for the export path. Not safe to call concurrently
 * with capture unless capture is paused (export pauses it). */
uint32_t fault_log_sample_count(void);   /* total written, may exceed capacity */
uint32_t fault_log_event_count(void);
uint32_t fault_log_samples_stored(void); /* actually retrievable (<= capacity) */
uint32_t fault_log_events_stored(void);
bool     fault_log_get_sample(uint32_t index_from_oldest, fault_record_t *out);
bool     fault_log_get_event(uint32_t index_from_oldest, fault_event_t *out);

/* Pause/resume capture around an export so the snapshot is coherent. */
void fault_log_pause(void);
void fault_log_resume(void);
