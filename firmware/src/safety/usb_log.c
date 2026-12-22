#include "usb_log.h"

#include "tusb.h"

#include <stdio.h>
#include <string.h>

#include "fault_log.h"
#include "dshot/dshot.h"

/* Published snapshot for STATUS and the dump header. */
static struct {
    uint32_t now_ms;
    uint16_t rc_age_ms, est_age_ms, batt_mv;
    uint16_t esc1_rpm, esc2_rpm, faults, esc_dropped;
    uint8_t  armed, mode, esc_ok, motor_fault;
    float    heading_deg, omega;
    uint8_t  imu_who[3];
    float    raw_z[7];
    uint8_t  cal_locked, cal_stationary;
    uint32_t cal_quiet;
    struct {
        uint8_t init; uint32_t sent; uint16_t dropped, reads, errors;
        uint32_t age_ms, rpm; int8_t temp_c; uint16_t volt_cv, curr_ca;
    } esc[2];
} s_dash;

/* Bounded TX ring: written only by usb_log_service's single context,
 * drained only as CDC space allows. */
#define TX_RING 4096
static char txbuf[TX_RING];
static uint32_t tx_head, tx_tail, tx_count;

static void tx_push(const char *s, uint32_t n) {
    if (n > TX_RING - tx_count) return;      /* drop, never block */
    for (uint32_t i = 0; i < n; i++) {
        txbuf[tx_head] = s[i];
        tx_head = (tx_head + 1) % TX_RING;
    }
    tx_count += n;
}

static void tx_push_str(const char *s) {
    uint32_t n = (uint32_t)strlen(s);
    tx_push(s, n);
}

void usb_log_line(const char *s) {
    tx_push_str(s);
    tx_push("\n", 1);
}

void usb_log_init(void) {
    memset(&s_dash, 0, sizeof s_dash);
    tx_head = tx_tail = tx_count = 0;
    tusb_init();
}

void usb_log_notice(uint32_t now_ms) {
    s_dash.now_ms = now_ms;
}

void usb_log_imu(const uint8_t who[3]) {
    s_dash.imu_who[0] = who[0];
    s_dash.imu_who[1] = who[1];
    s_dash.imu_who[2] = who[2];
}

void usb_log_meas(const float z[7], bool cal_locked, bool cal_stationary, uint32_t quiet_count) {
    for (int i = 0; i < 7; i++) s_dash.raw_z[i] = z[i];
    s_dash.cal_locked = cal_locked ? 1 : 0;
    s_dash.cal_stationary = cal_stationary ? 1 : 0;
    s_dash.cal_quiet = quiet_count;
}

void usb_log_esc(uint8_t idx, const struct dshot_esc *esc, uint32_t now_ms) {
    if (idx > 1) return;
    s_dash.esc[idx].init = esc->initialized ? 1 : 0;
    s_dash.esc[idx].sent = esc->sent;
    s_dash.esc[idx].dropped = esc->dropped;
    s_dash.esc[idx].reads = esc->telemetry.reads;
    s_dash.esc[idx].errors = esc->telemetry.errors;
    s_dash.esc[idx].age_ms = esc->last_tele_ms ? now_ms - esc->last_tele_ms : 0xFFFFFFFFu;
    s_dash.esc[idx].rpm = esc->telemetry.rpm;
    s_dash.esc[idx].temp_c = esc->telemetry.temp_c;
    s_dash.esc[idx].volt_cv = esc->telemetry.voltage_cv;
    s_dash.esc[idx].curr_ca = esc->telemetry.current_ca;
}

void usb_log_set(uint16_t rc_age, uint16_t est_age, uint16_t mv,
                 uint16_t esc1_rpm, uint16_t esc2_rpm,
                 uint16_t faults, uint16_t esc_dropped,
                 uint8_t armed, uint8_t mode, uint8_t esc_ok, uint8_t motor_fault,
                 float heading_deg, float omega) {
    s_dash.rc_age_ms = rc_age;
    s_dash.est_age_ms = est_age;
    s_dash.batt_mv = mv;
    s_dash.esc1_rpm = esc1_rpm;
    s_dash.esc2_rpm = esc2_rpm;
    s_dash.faults = faults;
    s_dash.esc_dropped = esc_dropped;
    s_dash.armed = armed;
    s_dash.mode = mode;
    s_dash.esc_ok = esc_ok;
    s_dash.motor_fault = motor_fault;
    s_dash.heading_deg = heading_deg;
    s_dash.omega = omega;
}

/* Written by core 0, read here. A torn read could only garble one CAL
 * listing, since the table changes once per saved point. */
static spin_cal_table_t s_cal_table;
static float s_cal_trim = 1.0f;
static bool  s_cal_unsaved;
static volatile bool s_cal_clear_req;

void usb_log_cal(const spin_cal_table_t *t, float trim, bool unsaved) {
    s_cal_table = *t;
    s_cal_trim = trim;
    s_cal_unsaved = unsaved;
}

bool usb_log_take_cal_clear(void) {
    if (!s_cal_clear_req) return false;
    s_cal_clear_req = false;
    return true;
}

static char line[192];

static void queue_cal(void) {
    uint32_t count = s_cal_table.count;
    if (count > SPIN_CAL_MAX_POINTS) count = SPIN_CAL_MAX_POINTS;
    int n = snprintf(line, sizeof line, "CAL points=%lu trim=%.4f unsaved=%u\n",
                     (unsigned long)count, (double)s_cal_trim, s_cal_unsaved ? 1u : 0u);
    if (n > 0) tx_push(line, (uint32_t)n);
    for (uint32_t i = 0; i < count; i++) {
        const spin_cal_point_t *p = &s_cal_table.points[i];
        n = snprintf(line, sizeof line,
                     "  rpm=%.0f a=%.1fg*%.4f b=%.1fg*%.4f c=%.1fg*%.4f\n",
                     (double)(p->omega * 9.5493f),
                     (double)p->raw_g[0], (double)p->factor[0],
                     (double)p->raw_g[1], (double)p->factor[1],
                     (double)p->raw_g[2], (double)p->factor[2]);
        if (n > 0) tx_push(line, (uint32_t)n);
    }
}

static void queue_imu(void) {
    int n = snprintf(line, sizeof line,
        "IMU cal=%u zupt=%u quiet=%lu gz=%.4f a=%.2f/%.2f b=%.2f/%.2f c=%.2f/%.2f\n",
        s_dash.cal_locked, s_dash.cal_stationary, (unsigned long)s_dash.cal_quiet,
        (double)s_dash.raw_z[2],
        (double)s_dash.raw_z[0], (double)s_dash.raw_z[1],
        (double)s_dash.raw_z[3], (double)s_dash.raw_z[4],
        (double)s_dash.raw_z[5], (double)s_dash.raw_z[6]);
    if (n > 0) tx_push(line, (uint32_t)n);
}

static void queue_esc(void) {
    for (int i = 0; i < 2; i++) {
        int n = snprintf(line, sizeof line,
            "ESC %c init=%u sent=%lu drop=%u tele=%u err=%u age=%ld rpm=%lu temp=%d volt=%u curr=%u\n",
            'A' + i, s_dash.esc[i].init, (unsigned long)s_dash.esc[i].sent,
            s_dash.esc[i].dropped, s_dash.esc[i].reads, s_dash.esc[i].errors,
            s_dash.esc[i].age_ms == 0xFFFFFFFFu ? -1L : (long)s_dash.esc[i].age_ms,
            (unsigned long)s_dash.esc[i].rpm, s_dash.esc[i].temp_c,
            s_dash.esc[i].volt_cv, s_dash.esc[i].curr_ca);
        if (n > 0) tx_push(line, (uint32_t)n);
    }
}

static void queue_status(void) {
    int n = snprintf(line, sizeof line,
        "STATUS t=%lums armed=%u mode=%u faults=0x%04x esc_ok=%u motor_fault=%u drop=%u imu=%02x/%02x/%02x\n",
        (unsigned long)s_dash.now_ms, s_dash.armed, s_dash.mode,
        s_dash.faults, s_dash.esc_ok, s_dash.motor_fault, s_dash.esc_dropped,
        s_dash.imu_who[0], s_dash.imu_who[1], s_dash.imu_who[2]);
    if (n > 0) tx_push(line, (uint32_t)n);
    n = snprintf(line, sizeof line,
        "  rc_age=%ums est_age=%ums batt=%umV esc=%u/%u rpm hdg=%.1fdeg w=%.1f\n",
        s_dash.rc_age_ms, s_dash.est_age_ms, s_dash.batt_mv,
        s_dash.esc1_rpm, s_dash.esc2_rpm,
        (double)s_dash.heading_deg, (double)s_dash.omega);
    if (n > 0) tx_push(line, (uint32_t)n);
}

typedef enum {
    ST_IDLE = 0,
    ST_HEADER,
    ST_EVENTS,
    ST_SAMPLES,
    ST_TAIL,
    ST_B_BEGIN_HDR,
    ST_B_BEGIN_EVENTS,
    ST_B_CHUNK_HDR,
    ST_B_CHUNK_SAMPLES,
    ST_B_CRC,
} dump_state_t;

static dump_state_t st = ST_IDLE;
static uint32_t dump_idx;
static uint32_t bchunk_start, bchunk_end;
static bool bdump_paused;
static uint32_t bdump_crc;
static bool was_connected;
static char rxbuf[32];
static uint8_t rxlen;

static uint32_t crc32_update(uint32_t crc, const void *data, uint32_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
        }
    }
    return crc;
}

static void begin_dump(void) {
    fault_log_pause();
    fault_log_event(0, EVT_DUMP_START, 0);
    st = ST_HEADER;
    dump_idx = 0;
}

static void finish_dump(void) {
    if (!bdump_paused) {
        fault_log_resume();
        fault_log_event(0, EVT_DUMP_END, 0);
    }
    st = ST_IDLE;
}

static void finish_bdump_session(void) {
    if (bdump_paused) {
        bdump_paused = false;
        fault_log_resume();
        fault_log_event(0, EVT_DUMP_END, 0);
    }
    st = ST_IDLE;
}

static void drain_tx(void) {
    bool flushed = false;
    while (tx_count > 0) {
        uint32_t avail = tud_cdc_write_available();
        if (avail == 0) break;
        uint32_t n = tx_count < avail ? tx_count : avail;
        uint32_t first = TX_RING - tx_tail;
        if (n > first) n = first;
        uint32_t written = tud_cdc_write(&txbuf[tx_tail], n);
        if (written == 0) break;
        tx_tail = (tx_tail + written) % TX_RING;
        tx_count -= written;
        flushed = true;
    }
    if (flushed) tud_cdc_write_flush();
}

static void service_commands(void) {
    if (!tud_cdc_connected()) { rxlen = 0; return; }
    uint8_t b;
    for (int budget = 0; budget < 32 && tud_cdc_read(&b, 1) == 1; budget++) {
        if (b == '\r' || b == '\n') {
            rxbuf[rxlen] = 0;
            if (st == ST_IDLE) {
                unsigned long arg_s = 0, arg_n = 0;
                if (!strcmp(rxbuf, "DUMP")) begin_dump();
                else if (!strcmp(rxbuf, "BBEGIN")) {
                    if (!bdump_paused) {
                        fault_log_pause();
                        fault_log_event(0, EVT_DUMP_START, 0);
                        bdump_paused = true;
                    }
                    st = ST_B_BEGIN_HDR;
                    dump_idx = 0;
                    bdump_crc = 0xFFFFFFFFu;
                } else if (sscanf(rxbuf, "BREAD %lu %lu", &arg_s, &arg_n) == 2) {
                    uint32_t stored = fault_log_samples_stored();
                    if (arg_s > stored) arg_s = stored;
                    if (arg_n > 128) arg_n = 128;
                    if (arg_s + arg_n > stored) arg_n = stored - arg_s;
                    bchunk_start = (uint32_t)arg_s;
                    bchunk_end = (uint32_t)(arg_s + arg_n);
                    dump_idx = bchunk_start;
                    bdump_crc = 0xFFFFFFFFu;
                    st = ST_B_CHUNK_HDR;
                } else if (!strcmp(rxbuf, "BEND")) {
                    finish_bdump_session();
                    tx_push_str("OK\n");
                } else if (!strcmp(rxbuf, "STATUS")) queue_status();
                else if (!strcmp(rxbuf, "ESC")) queue_esc();
                else if (!strcmp(rxbuf, "IMU")) queue_imu();
                else if (!strcmp(rxbuf, "CAL")) queue_cal();
                else if (!strcmp(rxbuf, "CALCLEAR")) {
                    if (s_dash.armed) {
                        tx_push_str("disarm first\n");
                    } else {
                        s_cal_clear_req = true;
                        tx_push_str("OK\n");
                    }
                }
                else if (!strcmp(rxbuf, "HELP") || !strcmp(rxbuf, "?"))
                    tx_push_str("cmds: STATUS, ESC, IMU, CAL, CALCLEAR, DUMP, BBEGIN/BREAD/BEND, HELP\n");
            }
            rxlen = 0;
        } else if (rxlen < sizeof rxbuf - 1) {
            rxbuf[rxlen++] = (char)b;
        } else {
            rxlen = 0;
        }
    }
}

/* Emit at most one line per tick into the ring while it has room, so a
 * full dump streams as fast as the host drains without ever blocking. */
static void service_dump(void) {
    switch (st) {
    case ST_IDLE:
        return;
    case ST_HEADER: {
        int n = snprintf(line, sizeof line, "BEGIN DUMP samples=%lu events=%lu\n",
                         (unsigned long)fault_log_samples_stored(),
                         (unsigned long)fault_log_events_stored());
        if ((uint32_t)n > TX_RING - tx_count) return;
        tx_push(line, (uint32_t)n);
        st = ST_EVENTS;
        dump_idx = 0;
        return;
    }
    case ST_EVENTS: {
        fault_event_t ev;
        if (!fault_log_get_event(dump_idx, &ev)) { st = ST_SAMPLES; dump_idx = 0; return; }
        int n = snprintf(line, sizeof line, "EV %lu %u %u\n",
                         (unsigned long)ev.t_ms, ev.code, ev.arg);
        if ((uint32_t)n > TX_RING - tx_count) return;
        tx_push(line, (uint32_t)n);
        dump_idx++;
        return;
    }
    case ST_SAMPLES: {
        fault_record_t r;
        if (!fault_log_get_sample(dump_idx, &r)) { st = ST_TAIL; return; }
        int n = snprintf(line, sizeof line,
                         "S %lu %u %u %u %u %04x %d %d %u %u %u %u\n",
                         (unsigned long)r.t_ms, r.rc_age_ms, r.est_age_ms,
                         r.batt_mv, r.max_gap_us, r.faults,
                         r.heading_cdeg, r.omega_crads, r.rpm_a, r.rpm_b,
                         (unsigned)r.armed, (unsigned)r.mode);
        if ((uint32_t)n > TX_RING - tx_count) return;
        tx_push(line, (uint32_t)n);
        dump_idx++;
        return;
    }
    case ST_TAIL:
        if (TX_RING - tx_count < 16) return;
        tx_push_str("END DUMP\n");
        finish_dump();
        return;
    case ST_B_BEGIN_HDR: {
        struct __attribute__((packed)) {
            char     magic[4];
            uint16_t version;
            uint16_t sample_size;
            uint32_t n_events;
            uint32_t n_samples;
        } hdr = {
            { 'G', 'U', 'A', 'C' },
            1u,
            (uint16_t)sizeof(fault_record_t),
            fault_log_events_stored(),
            fault_log_samples_stored(),
        };
        if (TX_RING - tx_count < sizeof hdr) return;
        tx_push((const char *)&hdr, (uint32_t)sizeof hdr);
        bdump_crc = crc32_update(bdump_crc, &hdr, (uint32_t)sizeof hdr);
        st = ST_B_BEGIN_EVENTS;
        dump_idx = 0;
        return;
    }
    case ST_B_BEGIN_EVENTS: {
        for (int k = 0; k < 16 && TX_RING - tx_count >= sizeof(fault_event_t); k++) {
            fault_event_t ev;
            if (!fault_log_get_event(dump_idx, &ev)) { st = ST_B_CRC; return; }
            tx_push((const char *)&ev, (uint32_t)sizeof ev);
            bdump_crc = crc32_update(bdump_crc, &ev, (uint32_t)sizeof ev);
            dump_idx++;
        }
        return;
    }
    case ST_B_CHUNK_HDR: {
        struct __attribute__((packed)) {
            char     magic[4];
            uint32_t start;
            uint16_t count;
            uint16_t reserved;
        } chdr = {
            { 'G', 'C', 'H', 'K' },
            bchunk_start,
            (uint16_t)(bchunk_end - bchunk_start),
            0u,
        };
        if (TX_RING - tx_count < sizeof chdr) return;
        tx_push((const char *)&chdr, (uint32_t)sizeof chdr);
        bdump_crc = crc32_update(bdump_crc, &chdr, (uint32_t)sizeof chdr);
        st = ST_B_CHUNK_SAMPLES;
        return;
    }
    case ST_B_CHUNK_SAMPLES: {
        /* 16 records/tick (~384 B per 500 us) keeps peak rate inside macOS's
         * TTY buffer so Web Serial never drops bytes and triggers retries. */
        for (int k = 0; k < 16 && TX_RING - tx_count >= sizeof(fault_record_t); k++) {
            if (dump_idx >= bchunk_end) { st = ST_B_CRC; return; }
            fault_record_t r;
            if (!fault_log_get_sample(dump_idx, &r)) { st = ST_B_CRC; return; }
            tx_push((const char *)&r, (uint32_t)sizeof r);
            bdump_crc = crc32_update(bdump_crc, &r, (uint32_t)sizeof r);
            dump_idx++;
        }
        return;
    }
    case ST_B_CRC: {
        if (TX_RING - tx_count < sizeof(uint32_t)) return;
        uint32_t final_crc = ~bdump_crc;
        tx_push((const char *)&final_crc, (uint32_t)sizeof final_crc);
        st = ST_IDLE;
        return;
    }
    }
}

void usb_log_service(void) {
    tud_task();

    bool conn = tud_cdc_connected();
    if (conn && !was_connected) queue_status();   /* fresh host: show status */
    if (!conn && was_connected) {                 /* host dropped mid-dump */
        if (st != ST_IDLE) finish_dump();
        if (bdump_paused) finish_bdump_session();
        tx_head = tx_tail = tx_count = 0;
    }
    was_connected = conn;

    service_commands();
    service_dump();
    drain_tx();
}
