#pragma once

/*
 * Spin calibration in on-board flash, so it survives a battery swap and a
 * firmware update.
 */

#include <stdbool.h>

#include "estimation/spin_cal.h"

/* Read the stored table. False if there is none or it fails its CRC. */
bool cal_store_read(spin_cal_table_t *out);

/* Erase and rewrite the stored table. Stops BOTH cores for the erase (tens
 * of milliseconds, up to a few hundred), so call it only while disarmed and
 * stationary. Core 1 must have called flash_safe_execute_core_init(). */
bool cal_store_write(const spin_cal_table_t *t);
