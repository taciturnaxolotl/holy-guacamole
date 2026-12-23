#pragma once

/*
 * Flight logs as files: exactly the bytes that the robot sends over USB, so
 * tools/dashboard saves them without converting. docs/logging.md has the layout.
 */

#include <stdbool.h>
#include <stdint.h>

#include "safety/fault_log.h"

typedef struct {
    fault_record_t *samples;
    fault_event_t  *events;
    uint32_t n_samples, n_events;
} log_file_t;

/* Both print the reason to stderr when they fail. */
bool log_file_read(const char *path, log_file_t *out);
bool log_file_write(const char *path, const log_file_t *in);
void log_file_free(log_file_t *f);
