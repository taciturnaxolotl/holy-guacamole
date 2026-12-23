#include "log_store.h"

#include <stddef.h>
#include <string.h>

#include "math/crc32.h"
#include "safety/log_flash.h"

#define LOG_MAGIC 0x474F4C47u   /* "GLOG" */
#define SAVE_TRIES 3u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t sample_size;
    uint32_t seq;
    uint32_t n_samples;
    uint32_t n_events;
    uint32_t crc;               /* over everything above and the events */
} log_header_t;

typedef struct {
    log_header_t  head;
    fault_event_t events[FAULT_LOG_EVENTS];
} log_front_t;

_Static_assert(sizeof(log_front_t) <= LOG_SECTOR, "header and events fit one sector");
_Static_assert(FAULT_LOG_SAMPLES * sizeof(fault_record_t) <=
               (LOG_SLOT_SECTORS - 1u) * LOG_SECTOR, "a full ring fits one slot");

/* Core 0 only. */
static uint32_t slot_seq[LOG_SLOTS];    /* 0 = no valid log */
static uint32_t target;                 /* slot for the next save */
static uint32_t blank_upto;             /* sectors of it known to be erased */
static bool     saving;
static uint32_t save_sector, save_sectors, save_first, save_end, tries;
static union {
    log_front_t front;
    uint8_t     bytes[LOG_SECTOR];
} page __attribute__((aligned(4)));

static uint32_t slot_offset(uint32_t slot, uint32_t sector) {
    return (slot * LOG_SLOT_SECTORS + sector) * LOG_SECTOR;
}

static const log_front_t *slot_front(uint32_t slot) {
    return (const log_front_t *)log_flash_at(slot_offset(slot, 0));
}

static uint32_t front_crc(const log_front_t *f) {
    uint32_t crc = crc32_update(CRC32_INIT, &f->head, offsetof(log_header_t, crc));
    return ~crc32_update(crc, f->events, f->head.n_events * sizeof(fault_event_t));
}

static bool front_valid(const log_front_t *f) {
    return f->head.magic == LOG_MAGIC && f->head.version == LOG_FORMAT_VERSION &&
           f->head.sample_size == sizeof(fault_record_t) && f->head.seq != 0 &&
           f->head.n_samples <= FAULT_LOG_SAMPLES &&
           f->head.n_events <= FAULT_LOG_EVENTS && f->head.crc == front_crc(f);
}

static uint32_t newest_seq(void) {
    uint32_t best = 0;
    for (uint32_t i = 0; i < LOG_SLOTS; i++) if (slot_seq[i] > best) best = slot_seq[i];
    return best;
}

/* An empty slot if there is one, else the oldest log. */
static void pick_target(void) {
    target = 0;
    for (uint32_t i = 1; i < LOG_SLOTS; i++) if (slot_seq[i] < slot_seq[target]) target = i;
    blank_upto = 0;
}

void log_store_init(void) {
    for (uint32_t i = 0; i < LOG_SLOTS; i++) {
        slot_seq[i] = front_valid(slot_front(i)) ? slot_front(i)->head.seq : 0;
    }
    saving = false;
    tries = 0;
    pick_target();
}

static bool sector_blank(uint32_t offset) {
    const uint32_t *w = (const uint32_t *)log_flash_at(offset);
    for (uint32_t i = 0; i < LOG_SECTOR / 4u; i++) if (w[i] != 0xFFFFFFFFu) return false;
    return true;
}

/* Make one more sector of the target slot blank. Sector 0 first, so a slot
 * that is only half erased no longer has a header. */
static bool erase_step(void) {
    uint32_t offset = slot_offset(target, blank_upto);
    if (!sector_blank(offset)) {
        if (!log_flash_erase(offset) || !sector_blank(offset)) return false;
    }
    if (blank_upto == 0) slot_seq[target] = 0;
    blank_upto++;
    return true;
}

static void fill_samples(uint32_t sector) {
    /* Records straddle sectors, so copy by byte position. */
    uint32_t at = (sector - 1u) * LOG_SECTOR;
    uint32_t total = (save_end - save_first) * (uint32_t)sizeof(fault_record_t);
    memset(page.bytes, 0xFF, sizeof page.bytes);
    for (uint32_t n = 0; n < LOG_SECTOR && at < total;) {
        fault_record_t r;
        fault_log_get_sample(save_first + at / sizeof r, &r);
        uint32_t skip = at % sizeof r, take = sizeof r - skip;
        if (take > LOG_SECTOR - n) take = LOG_SECTOR - n;
        memcpy(&page.bytes[n], (const uint8_t *)&r + skip, take);
        n += take;
        at += take;
    }
}

static void fill_front(uint32_t seq) {
    memset(page.bytes, 0xFF, sizeof page.bytes);
    log_header_t *h = &page.front.head;
    h->magic = LOG_MAGIC;
    h->version = LOG_FORMAT_VERSION;
    h->sample_size = sizeof(fault_record_t);
    h->seq = seq;
    h->n_samples = save_end - save_first;
    h->n_events = fault_log_events_stored();
    for (uint32_t i = 0; i < h->n_events; i++) fault_log_get_event(i, &page.front.events[i]);
    h->crc = front_crc(&page.front);
}

static bool write_page(uint32_t sector) {
    uint32_t offset = slot_offset(target, sector);
    return log_flash_program(offset, page.bytes) &&
           memcmp(log_flash_at(offset), page.bytes, LOG_SECTOR) == 0;
}

static void stop_saving(void) {
    saving = false;
    blank_upto = 0;     /* what was written has to be erased again */
    fault_log_hold(LOG_HOLD_SAVE, false);
}

static log_store_result_t save_failed(void) {
    stop_saving();
    if (++tries < SAVE_TRIES) return LOG_STORE_BUSY;
    tries = 0;
    fault_log_session_done();
    return LOG_STORE_FAILED;
}

static log_store_result_t save_step(void) {
    /* save_sector runs 1..save_sectors-1 for the samples, then 0. */
    if (save_sector == 1 && save_end == 0) {
        fault_log_session_take(&save_first, &save_end);
        uint32_t bytes = (save_end - save_first) * (uint32_t)sizeof(fault_record_t);
        save_sectors = 1u + (bytes + LOG_SECTOR - 1u) / LOG_SECTOR;
    }
    if (blank_upto < save_sectors) return erase_step() ? LOG_STORE_BUSY : save_failed();
    if (save_sector < save_sectors) {
        fill_samples(save_sector);
        if (!write_page(save_sector)) return save_failed();
        save_sector++;
        return LOG_STORE_BUSY;
    }
    uint32_t seq = newest_seq() + 1u;
    fill_front(seq);
    if (!write_page(0)) return save_failed();
    slot_seq[target] = seq;
    fault_log_session_done();
    stop_saving();
    tries = 0;
    pick_target();
    return LOG_STORE_SAVED;
}

log_store_result_t log_store_service(bool safe) {
    if (!safe) {
        if (saving) stop_saving();
        return LOG_STORE_IDLE;
    }
    if (saving) return save_step();
    if (fault_log_session_ready()) {
        /* Capture stops now. The next call reads the ring, by which time a
         * sample that core 1 was in the middle of has landed. */
        fault_log_hold(LOG_HOLD_SAVE, true);
        saving = true;
        save_sector = 1;
        save_end = 0;
        return LOG_STORE_BUSY;
    }
    if (blank_upto < LOG_SLOT_SECTORS) {
        /* Get the next slot ready. If the flash won't erase, stop asking. */
        if (!erase_step()) blank_upto = LOG_SLOT_SECTORS;
        return LOG_STORE_BUSY;
    }
    return LOG_STORE_IDLE;
}

bool log_store_get(uint32_t n, log_view_t *out) {
    uint32_t below = UINT32_MAX;
    for (;;) {
        uint32_t best = 0, slot = 0;
        for (uint32_t i = 0; i < LOG_SLOTS; i++) {
            if (slot_seq[i] < below && slot_seq[i] > best) { best = slot_seq[i]; slot = i; }
        }
        if (best == 0) return false;
        if (n-- == 0) {
            const log_front_t *f = slot_front(slot);
            *out = (log_view_t){ best, f->head.n_samples, f->head.n_events, f->events,
                (const fault_record_t *)log_flash_at(slot_offset(slot, 1)) };
            return true;
        }
        below = best;
    }
}
