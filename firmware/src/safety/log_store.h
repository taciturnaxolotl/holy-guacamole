#pragma once

/*
 * Saves finished sessions from the RAM ring to flash, in LOG_SLOTS slots.
 *
 * Work is done one flash sector per call, and only when the caller says that
 * the robot is disarmed and stopped. The header goes in last, so a save that
 * is cut short leaves no log rather than a broken one, and the session stays in
 * RAM for another try.
 *
 * Erasing is the slow part (about 5 s a slot), so the slot for the next log is
 * erased ahead of time, right after a save. That makes a save quick, and means
 * that the newest LOG_SLOTS - 1 logs are kept.
 */

#include <stdbool.h>
#include <stdint.h>

#include "safety/fault_log.h"

typedef enum {
    LOG_STORE_IDLE = 0,
    LOG_STORE_BUSY,     /* did a piece of work, or is waiting to do the next */
    LOG_STORE_SAVED,    /* returned once per saved log */
    LOG_STORE_FAILED,   /* gave up on this session; returned once */
} log_store_result_t;

/* Find the logs already in flash. */
void log_store_init(void);

/* Core 0. `safe`: disarmed and stopped, flash writes are allowed. When it is
 * false, a save in progress is dropped and capture resumes. */
log_store_result_t log_store_service(bool safe);

typedef struct {
    uint32_t seq;               /* counts up with every save */
    uint32_t n_samples, n_events;
    const fault_event_t  *events;
    const fault_record_t *samples;
} log_view_t;

/* The n-th newest saved log, from 0. False if there is none. */
bool log_store_get(uint32_t n, log_view_t *out);
