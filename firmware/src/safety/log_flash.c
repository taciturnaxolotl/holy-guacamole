#include "log_flash.h"

#include "hardware/flash.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

/* A fixed place inside the first 2 MB. Seeed lists the XIAO RP2350 with 2 MB of
 * flash but the pico-sdk board file says 4 MB, and this works for both: on a
 * 2 MB chip, cal_store.c's sector near the "4 MB" end lands in the last two
 * sectors of the 2 MB, which are left alone. CMakeLists.txt sets the offset and
 * makes the linker check that the firmware ends below it. */
_Static_assert(LOG_SECTOR == FLASH_SECTOR_SIZE, "flash sector size");
_Static_assert(LOG_AREA_OFFSET + LOG_AREA_BYTES <= 2u * 1024u * 1024u - 2u * FLASH_SECTOR_SIZE,
               "log area must leave the end of a 2 MB chip free");

static bool (*may_write)(void);
static void (*write_done)(void);

typedef struct {
    uint32_t offset;
    const uint8_t *data;    /* NULL to erase */
    bool ok;
} flash_job_t;

/* Runs with the other core parked and interrupts off. */
static void run_locked(void *arg) {
    flash_job_t *job = arg;
    if (!may_write()) return;
    if (job->data) flash_range_program(LOG_AREA_OFFSET + job->offset, job->data, LOG_SECTOR);
    else           flash_range_erase(LOG_AREA_OFFSET + job->offset, LOG_SECTOR);
    write_done();
    job->ok = true;
}

static bool run(uint32_t offset, const uint8_t *data) {
    flash_job_t job = { offset, data, false };
    return flash_safe_execute(run_locked, &job, 100) == PICO_OK && job.ok;
}

void log_flash_init(bool (*may)(void), void (*done)(void)) {
    may_write = may;
    write_done = done;
}

bool log_flash_erase(uint32_t offset) { return run(offset, NULL); }
bool log_flash_program(uint32_t offset, const uint8_t data[LOG_SECTOR]) {
    return run(offset, data);
}
const uint8_t *log_flash_at(uint32_t offset) {
    return (const uint8_t *)(XIP_BASE + LOG_AREA_OFFSET + offset);
}
