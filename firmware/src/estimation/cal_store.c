#include "estimation/cal_store.h"

#include "estimation/cal_image.h"

#include "hardware/flash.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

/* Second-to-last sector: the RP2350-E10 workaround block in UF2 files can
 * erase the last one. */
#define CAL_FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE)

#define CAL_PAGES_BYTES \
    (((sizeof(cal_image_t) + FLASH_PAGE_SIZE - 1u) / FLASH_PAGE_SIZE) * FLASH_PAGE_SIZE)

/* Whole pages, padded with erased bytes. */
static union {
    cal_image_t img;
    uint8_t     bytes[CAL_PAGES_BYTES];
} page_buf;

static const cal_image_t *stored(void) {
    return (const cal_image_t *)(XIP_BASE + CAL_FLASH_OFFSET);
}

bool cal_store_read(spin_cal_table_t *out) {
    if (!cal_image_valid(stored())) return false;
    *out = stored()->table;
    return true;
}

static void write_locked(void *arg) {
    (void)arg;
    flash_range_erase(CAL_FLASH_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(CAL_FLASH_OFFSET, page_buf.bytes, sizeof page_buf.bytes);
}

bool cal_store_write(const spin_cal_table_t *t) {
    memset(&page_buf, 0xFF, sizeof page_buf);
    cal_image_pack(&page_buf.img, t);
    if (flash_safe_execute(write_locked, NULL, 100) != PICO_OK) return false;
    return memcmp(stored(), &page_buf.img, sizeof page_buf.img) == 0;
}
