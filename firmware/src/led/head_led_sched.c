#include "head_led_sched.h"

#include "math/angle.h"

#include <math.h>

/* Tunables. */
#define SPIN_OMEGA_MIN   10.0f     /* rad/s; below this the robot is "idle" */
/* Heading at which the LED points forward. The same on its back, where both the
 * LED and the stick are mirrored. */
#define REF_HEADING      (DRIVER_FORWARD - HEAD_LED_BODY_ANGLE)
#define STALE_US         200000u   /* no estimate for this long => idle */
#define STROBE_US        400u      /* spec window is 300-500 us */
#define STROBE_LEAD_US   2000u     /* queue a strobe this close to its start */

/* The PIO holds the pin low for 3x the on-time after each pulse. */
#define PULSE_CYCLE_US(on_us) (4u * (on_us))

/* `count` blinks of `on_ms`, starting every `on_ms + gap_ms`, repeated every
 * `period_ms`. Keep gap_ms >= 3 * on_ms so the PIO off-time never stretches
 * the pattern. */
typedef struct {
    uint16_t period_ms;
    uint8_t  count;
    uint16_t on_ms;
    uint16_t gap_ms;
} blink_pattern_t;

static const blink_pattern_t PATTERNS[] = {
    [HEAD_LED_NO_LINK]     = { 2000, 1,  50,   0 },
    [HEAD_LED_DISARMED]    = { 1000, 1,  50,   0 },
    [HEAD_LED_ARMED]       = { 1000, 2,  50, 150 },
    [HEAD_LED_LOW_BATTERY] = {  200, 1,  40,   0 },
    [HEAD_LED_FAILSAFE]    = { 1500, 3,  50, 150 },
    /* The spec's 1 s on / 1 s off is 50% duty, over the 25% cap. */
    [HEAD_LED_IMU_FAULT]   = { 2000, 1, 400,   0 },
    [HEAD_LED_LOG_SAVED]   = { 1500, 5,  50, 150 },
};

/* Signed difference so the 32-bit microsecond clock can wrap. */
static bool reached(uint32_t now_us, uint32_t t_us) {
    return (int32_t)(now_us - t_us) >= 0;
}

/* Saved: dark 0-600 ms. Rejected: dark 0-200 and 400-600 ms. */
static bool ack_dark(led_sched_t *s, uint32_t now_us) {
    if (s->ack == 0) return false;
    uint32_t ms = (now_us - s->ack_us) / 1000u;
    if (ms >= 600u) { s->ack = 0; return false; }
    return s->ack == 1 || ms < 200u || ms >= 400u;
}

static bool tick_strobe(led_sched_t *s, uint32_t now_us, led_pulse_t *out) {
    if (ack_dark(s, now_us)) return false;
    if (!reached(now_us, s->busy_until_us)) return false;

    /* Extrapolate heading to "now" so the dot stays put between the
     * (slower) estimate updates, then find how long until it sweeps past
     * the reference in the direction of rotation. */
    float dt = (float)(now_us - s->update_us) * 1e-6f;
    float heading = s->heading + s->omega * dt;
    float ang = s->omega > 0.0f ? wrap_0_2pi(REF_HEADING - heading)
                               : wrap_0_2pi(heading - REF_HEADING);
    float until_us = ang / fabsf(s->omega) * 1e6f - (float)STROBE_US / 2.0f;
    if (until_us > (float)STROBE_LEAD_US) return false;

    uint32_t delay_us = until_us > 0.0f ? (uint32_t)until_us : 0u;
    out->delay_us = delay_us;
    out->on_us = STROBE_US;
    s->busy_until_us = now_us + delay_us + PULSE_CYCLE_US(STROBE_US);
    return true;
}

static bool tick_status(led_sched_t *s, uint32_t now_us, led_pulse_t *out) {
    const blink_pattern_t *p = &PATTERNS[s->status];

    if (s->blink_idx >= p->count) {
        if (!reached(now_us, s->period_start_us + p->period_ms * 1000u)) return false;
        s->blink_idx = 0;
    }
    if (s->blink_idx == 0) {
        if (!reached(now_us, s->busy_until_us)) return false;
        s->period_start_us = now_us;
    }

    uint32_t start_us = s->period_start_us +
                        (uint32_t)s->blink_idx * (p->on_ms + p->gap_ms) * 1000u;
    if (!reached(now_us, start_us)) return false;

    out->delay_us = 0;
    out->on_us = p->on_ms * 1000u;
    s->busy_until_us = now_us + PULSE_CYCLE_US(p->on_ms * 1000u);
    s->blink_idx++;
    return true;
}

void led_sched_init(led_sched_t *s, uint32_t now_us) {
    *s = (led_sched_t){0};
    s->status = HEAD_LED_NO_LINK;
    s->busy_until_us = now_us;
}

void led_sched_set_status(led_sched_t *s, head_led_status_t status) {
    if (status == s->status) return;
    s->status = status;
    s->blink_idx = 0;
}

void led_sched_on_estimate(led_sched_t *s, const heading_estimate_t *est,
                           uint32_t now_us) {
    s->heading = est->heading;
    s->omega = est->omega;
    s->update_us = now_us;
    s->have_estimate = true;
}

void led_sched_ack(led_sched_t *s, bool ok, uint32_t now_us) {
    s->ack = ok ? 1u : 2u;
    s->ack_us = now_us;
}

bool led_sched_tick(led_sched_t *s, uint32_t now_us, led_pulse_t *out) {
    bool stale = !s->have_estimate || (now_us - s->update_us) > STALE_US;
    if (!stale && fabsf(s->omega) > SPIN_OMEGA_MIN) {
        s->blink_idx = 0;
        return tick_strobe(s, now_us, out);
    }
    return tick_status(s, now_us, out);
}
