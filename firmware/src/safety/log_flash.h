#pragma once

/*
 * The flash that log_store.c keeps logs in. log_flash.c does it on the robot;
 * the tests supply an array that behaves like flash.
 *
 * Offsets are from the start of the log area. Both writes stop BOTH cores:
 * about 45 ms for an erase (400 ms at worst) and 8 ms for a program.
 */

#include <stdbool.h>
#include <stdint.h>

#define LOG_SECTOR 4096u
#define LOG_SLOTS 4u
/* One sector of header and events, then the samples. */
#define LOG_SLOT_SECTORS 101u
#define LOG_AREA_BYTES (LOG_SLOTS * LOG_SLOT_SECTORS * LOG_SECTOR)

/* False if the write was refused or failed. */
bool log_flash_erase(uint32_t offset);
bool log_flash_program(uint32_t offset, const uint8_t data[LOG_SECTOR]);

const uint8_t *log_flash_at(uint32_t offset);

/* Robot only. may_write is asked with the other core already stopped, so the
 * answer cannot go stale; done runs just before that core is let go. */
void log_flash_init(bool (*may_write)(void), void (*done)(void));
