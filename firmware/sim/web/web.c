/*
 * WebAssembly front for match.h: a handful of flat functions that index.html
 * calls, plus the two C library functions the simulator needs.
 */

#include "match.h"
#include <stdlib.h>
#include <string.h>

#define EXPORT(name) __attribute__((export_name(#name))) name

/* match_t owns one plant at a time, so one static block is the whole heap. */
static _Alignas(16) unsigned char heap[8192];
static bool heap_used;

void *calloc(size_t n, size_t size) {
    if (heap_used || n * size > sizeof heap) return NULL;
    heap_used = true;
    return memset(heap, 0, sizeof heap);
}
void free(void *p) {
    if (p) heap_used = false;
}
__attribute__((no_builtin("memset"))) void *memset(void *d, int c, size_t n) {
    unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}
__attribute__((no_builtin("memcpy"))) void *memcpy(void *d, const void *s, size_t n) {
    unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) *p++ = *q++;
    return d;
}

static match_t m;
static float view[32];

/* Must match FIELDS in index.html. */
static void fill_view(void) {
    float x, y, vx, vy;
    plant_position(m.plant, &x, &y);
    plant_velocity(m.plant, &vx, &vy);
    const float v[] = {
        x, y, vx, vy, plant_true_heading(m.plant), match_rpm(&m), m.led_error,
        m.opp.x, m.opp.y, m.opp.heading, m.opp.weapon, m.opp.stun_left > 0.0f,
        m.motors.throttle_a, m.motors.throttle_b,
        plant_battery_volts(m.plant), plant_battery_mah(m.plant),
        plant_wheel_slip(m.plant), m.t, (float)m.result, m.dealt_big_j, m.taken_j,
        (float)m.hit_count, (float)m.pins, m.pilot.out.stick_x, m.pilot.out.stick_y,
        m.pilot.out.attack, m.pilot.backing_off, (float)m.pilot.brain.move,
    };
    memcpy(view, v, sizeof v);
}

/* tactic 0.. as listed in pilot.c. grip: 0 turns grip control off.
 * head_start: seconds the opponent waits while the melty spins up. mu: tyre grip. */
int EXPORT(start)(int opponent, int tactic, int grip, float head_start, float mu, float arena_half, unsigned seed) {
    if (m.plant) match_free(&m);
    match_config_t c;
    match_config_default(&c);
    c.opponent = (opponent_kind_t)opponent;
    if (!grip) c.control.slip_margin = 0.0f;
    c.plant.arena_half_m = arena_half;
    c.head_start_s = head_start;
    c.plant.tyre_mu = mu;
    c.seed = seed;
    if (!match_init(&m, &c, &tactics[tactic])) return 0;
    fill_view();
    return 1;
}

/* Run `ticks` firmware ticks. manual: 0 = simulated driver, 1 = person, 2 =
 * person with the simulated driver on the trim stick. Then returns the view. */
float *EXPORT(run)(int ticks, int manual, float sx, float sy, float trim, int attack) {
    for (int i = 0; i < ticks && m.result == MATCH_RUNNING; i++) {
        pilot_out_t in = match_autopilot(&m);
        if (manual) {
            in.stick_x = sx;
            in.stick_y = sy;
            in.attack = attack != 0;
            if (manual == 1) in.trim = trim;
        }
        match_step(&m, &in);
    }
    fill_view();
    return view;
}

float *EXPORT(hit)(int i) {
    static float h[5];
    const hit_t *q = &m.hits[i];
    h[0] = q->t; h[1] = q->rpm_before; h[2] = q->rpm_after;
    h[3] = q->dealt_j; h[4] = q->taken_j;
    return h;
}
