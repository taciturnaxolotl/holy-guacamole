#pragma once

/*
 * Flash image of the spin calibration table: magic, version, table, CRC.
 * Pure, so host tests cover blank and corrupted flash. cal_store.c does the
 * actual flash access.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "estimation/spin_cal.h"
#include "math/crc32.h"

#define CAL_IMAGE_MAGIC   0x4C414347u   /* "GCAL" */
#define CAL_IMAGE_VERSION 1u

typedef struct {
    uint32_t         magic;
    uint32_t         version;
    spin_cal_table_t table;
    uint32_t         crc;               /* over everything above */
} cal_image_t;

static inline uint32_t cal_image_crc(const cal_image_t *img) {
    return ~crc32_update(CRC32_INIT, img, offsetof(cal_image_t, crc));
}

static inline void cal_image_pack(cal_image_t *img, const spin_cal_table_t *t) {
    memset(img, 0, sizeof *img);
    img->magic = CAL_IMAGE_MAGIC;
    img->version = CAL_IMAGE_VERSION;
    img->table = *t;
    img->crc = cal_image_crc(img);
}

static inline bool cal_image_valid(const cal_image_t *img) {
    return img->magic == CAL_IMAGE_MAGIC && img->version == CAL_IMAGE_VERSION &&
           img->crc == cal_image_crc(img);
}
