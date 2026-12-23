#pragma once

/* Host stand-in for the TinyUSB calls that safety/usb_log.c makes. The test
 * implements them. */

#include <stdbool.h>
#include <stdint.h>

bool     tusb_init(void);
void     tud_task(void);
bool     tud_cdc_connected(void);
uint32_t tud_cdc_read(void *buf, uint32_t n);
uint32_t tud_cdc_write_available(void);
uint32_t tud_cdc_write(const void *buf, uint32_t n);
uint32_t tud_cdc_write_flush(void);
