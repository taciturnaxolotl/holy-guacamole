#include "fault_log.h"

static fault_record_t samples[FAULT_LOG_SAMPLES];
static fault_event_t  events[FAULT_LOG_EVENTS];
static uint32_t sample_head;   /* next write slot */
static uint32_t sample_total;  /* monotonic count */
static uint32_t event_head;
static uint32_t event_total;
static volatile bool paused;
static uint32_t worst_gap_us;

void fault_log_init(void) {
    sample_head = sample_total = 0;
    event_head = event_total = 0;
    worst_gap_us = 0;
    paused = false;
}

void fault_log_sample(const fault_record_t *r) {
    if (paused) return;
    fault_record_t rec = *r;
    if (rec.max_gap_us < worst_gap_us) rec.max_gap_us = (uint16_t)worst_gap_us;
    worst_gap_us = 0;
    samples[sample_head] = rec;
    sample_head = (sample_head + 1) % FAULT_LOG_SAMPLES;
    sample_total++;
}

void fault_log_event(uint32_t t_ms, uint16_t code, uint16_t arg) {
    if (paused) return;
    events[event_head].t_ms = t_ms;
    events[event_head].code = code;
    events[event_head].arg = arg;
    event_head = (event_head + 1) % FAULT_LOG_EVENTS;
    event_total++;
}

void fault_log_note_gap(uint32_t gap_us) {
    if (gap_us > worst_gap_us) worst_gap_us = gap_us;
}

uint32_t fault_log_sample_count(void) { return sample_total; }
uint32_t fault_log_event_count(void) { return event_total; }
uint32_t fault_log_samples_stored(void) {
    return sample_total < FAULT_LOG_SAMPLES ? sample_total : FAULT_LOG_SAMPLES;
}
uint32_t fault_log_events_stored(void) {
    return event_total < FAULT_LOG_EVENTS ? event_total : FAULT_LOG_EVENTS;
}

bool fault_log_get_sample(uint32_t i, fault_record_t *out) {
    if (i >= sample_total) return false;
    uint32_t cap = sample_total < FAULT_LOG_SAMPLES ? sample_total : FAULT_LOG_SAMPLES;
    if (i >= cap) return false;
    uint32_t oldest = sample_total <= FAULT_LOG_SAMPLES ? 0 : sample_head;
    *out = samples[(oldest + i) % FAULT_LOG_SAMPLES];
    return true;
}

bool fault_log_get_event(uint32_t i, fault_event_t *out) {
    if (i >= event_total) return false;
    uint32_t cap = event_total < FAULT_LOG_EVENTS ? event_total : FAULT_LOG_EVENTS;
    if (i >= cap) return false;
    uint32_t oldest = event_total <= FAULT_LOG_EVENTS ? 0 : event_head;
    *out = events[(oldest + i) % FAULT_LOG_EVENTS];
    return true;
}

void fault_log_pause(void) { paused = true; }
void fault_log_resume(void) { paused = false; }
