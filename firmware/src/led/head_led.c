#include "head_led.h"
#include "hw_pins.h"
#include "hardware/pio.h"
#include "hardware/timer.h"
#include "head_led.pio.h"

static PIO          s_pio = pio1;
static uint         s_sm;
static bool         s_ok;
static led_sched_t  s_sched;

void head_led_init(void) {
    s_ok = false;
    led_sched_init(&s_sched, time_us_32());

    if (!pio_can_add_program(s_pio, &head_led_program)) return;
    int sm = pio_claim_unused_sm(s_pio, false);
    if (sm < 0) return;
    s_sm = (uint)sm;
    uint offset = pio_add_program(s_pio, &head_led_program);
    head_led_program_init(s_pio, s_sm, offset, PIN_HEAD_LED);
    pio_sm_set_enabled(s_pio, s_sm, true);
    s_ok = true;
}

static void pulse(uint32_t delay_us, uint32_t on_us) {
    uint32_t delay = delay_us / head_led_TICK_US;
    uint32_t on = on_us / head_led_TICK_US;
    /* The program's set instructions add 2 ticks to the on-time. */
    on = on > 2u ? on - 2u : 0u;
    if (delay > 0xFFFFu) delay = 0xFFFFu;
    if (on > 0xFFFFu) on = 0xFFFFu;
    pio_sm_put(s_pio, s_sm, (on << 16) | delay);
}

void head_led_set_status(head_led_status_t status) {
    led_sched_set_status(&s_sched, status);
}

void head_led_on_estimate(const heading_estimate_t *est, uint32_t now_us) {
    led_sched_on_estimate(&s_sched, est, now_us);
}

void head_led_ack(bool ok, uint32_t now_us) {
    led_sched_ack(&s_sched, ok, now_us);
}

void head_led_tick(uint32_t now_us) {
    if (!s_ok) return;
    led_pulse_t p;
    if (led_sched_tick(&s_sched, now_us, &p)) pulse(p.delay_us, p.on_us);
}
