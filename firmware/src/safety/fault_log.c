#include "fault_log.h"

static fault_record_t samples[FAULT_LOG_SAMPLES];
static fault_event_t  events[FAULT_LOG_EVENTS];
static volatile uint32_t sample_total;  /* monotonic count */
static uint32_t event_total;
static volatile bool hold[LOG_HOLDS];
static uint32_t worst_gap_us;
static uint32_t next_us;
static bool     was_fast, started;

/* Sessions. Core 1 counts arming edges and core 0 remembers which edge it has
 * dealt with, so each word has one writer. */
static volatile uint32_t arm_count;     /* core 1 */
static volatile uint32_t done_count;    /* core 0 */
static volatile uint32_t done_end;      /* core 0: samples already dealt with */
static uint32_t taken_count, taken_end; /* core 0 */
static volatile uint32_t session_first; /* core 1 */
static volatile uint32_t armed_ms;      /* core 1: total this session */
static volatile bool     armed;         /* core 1 */
static uint32_t armed_since_ms, armed_before_ms, disarmed_ms;

void fault_log_init(void) {
    sample_total = event_total = 0;
    worst_gap_us = 0;
    next_us = 0;
    was_fast = started = false;
    for (int i = 0; i < LOG_HOLDS; i++) hold[i] = false;
    arm_count = done_count = done_end = taken_count = taken_end = 0;
    session_first = armed_ms = 0;
    armed = false;
    armed_since_ms = armed_before_ms = disarmed_ms = 0;
}

/* ---- capture ---- */

bool fault_log_due(uint32_t now_us, uint32_t now_ms, bool test_rate) {
    /* disarmed_ms only means something once there has been a session. */
    bool tail = arm_count != 0 && now_ms - disarmed_ms < LOG_TEST_TAIL_MS;
    bool fast = test_rate && (armed || tail);
    if (fast != was_fast || !started) {
        was_fast = fast;
        started = true;
        next_us = now_us;
    }
    if ((int32_t)(now_us - next_us) < 0) return false;
    uint32_t period = fast ? LOG_TEST_PERIOD_US : LOG_FIGHT_PERIOD_US;
    next_us += period;
    /* More than one period behind: don't try to catch up. */
    if ((int32_t)(now_us - next_us) >= 0) next_us = now_us + period;
    return true;
}

void fault_log_sample(const fault_record_t *r) {
    if (hold[LOG_HOLD_USB] || hold[LOG_HOLD_SAVE]) return;
    fault_record_t *slot = &samples[sample_total % FAULT_LOG_SAMPLES];
    *slot = *r;
    uint32_t gap = (worst_gap_us + 49u) / 50u;
    slot->max_gap_50us = gap > 255u ? 255u : (uint8_t)gap;
    if (was_fast) slot->flags |= LOG_FAST;
    worst_gap_us = 0;
    sample_total++;
}

void fault_log_event(uint32_t t_ms, uint16_t code, uint16_t arg) {
    /* Not held for a save: it copies the events in one go, and losing an
     * arming that interrupts the save would be worse. */
    if (hold[LOG_HOLD_USB]) return;
    fault_event_t *slot = &events[event_total % FAULT_LOG_EVENTS];
    slot->t_ms = t_ms;
    slot->code = code;
    slot->arg = arg;
    event_total++;
}

void fault_log_note_gap(uint32_t gap_us) {
    if (gap_us > worst_gap_us) worst_gap_us = gap_us;
}

void fault_log_set_armed(bool now_armed, uint32_t now_ms) {
    if (now_armed && !armed) {
        bool forget = armed_before_ms < LOG_MIN_ARMED_MS &&
                      now_ms - disarmed_ms > LOG_BLIP_FORGET_MS;
        if (arm_count == done_count || forget) {    /* a new session */
            uint32_t total = sample_total;
            uint32_t first = total > LOG_PREROLL_SAMPLES ? total - LOG_PREROLL_SAMPLES : 0;
            session_first = first > done_end ? first : done_end;
            armed_before_ms = 0;
        }
        armed_since_ms = now_ms;
        armed_ms = armed_before_ms;
        armed = true;
        arm_count++;
    } else if (!now_armed && armed) {
        armed_before_ms = armed_ms;
        disarmed_ms = now_ms;
        armed = false;
    }
    if (armed) armed_ms = armed_before_ms + (now_ms - armed_since_ms);
}

/* ---- reading ---- */

uint32_t fault_log_end(void) { return sample_total; }
uint32_t fault_log_oldest(void) {
    return sample_total > FAULT_LOG_SAMPLES ? sample_total - FAULT_LOG_SAMPLES : 0;
}
uint32_t fault_log_events_stored(void) {
    return event_total < FAULT_LOG_EVENTS ? event_total : FAULT_LOG_EVENTS;
}

bool fault_log_get_sample(uint32_t i, fault_record_t *out) {
    if (i < fault_log_oldest() || i >= sample_total) return false;
    *out = samples[i % FAULT_LOG_SAMPLES];
    return true;
}

bool fault_log_get_event(uint32_t i, fault_event_t *out) {
    uint32_t stored = fault_log_events_stored();
    if (i >= stored) return false;
    *out = events[(event_total - stored + i) % FAULT_LOG_EVENTS];
    return true;
}

void fault_log_hold(log_hold_t who, bool on) { hold[who] = on; }
bool fault_log_held(log_hold_t who) { return hold[who]; }

/* ---- sessions ---- */

bool fault_log_session_ready(void) {
    return !armed && arm_count != done_count && armed_ms >= LOG_MIN_ARMED_MS;
}

void fault_log_session_take(uint32_t *first, uint32_t *end) {
    taken_count = arm_count;
    taken_end = sample_total;
    uint32_t oldest = fault_log_oldest();
    *first = session_first > oldest ? session_first : oldest;
    *end = taken_end;
}

void fault_log_session_done(void) {
    done_end = taken_end;
    done_count = taken_count;
}
