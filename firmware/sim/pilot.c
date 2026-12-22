#include "pilot.h"

#include <math.h>
#include <stddef.h>

const tactic_t tactics[] = {
    { "Chase", "Cruise speed, full stick at the opponent from the start",
      1.0f, 0.0f,  0.0f, 0.0f,    0.0f },
    { "Pounce", "Full stick, attack button only within 0.8 m",
      1.0f, 0.0f,  0.8f, 0.0f,    0.0f },
    { "Flat out", "Attack held all match, full stick",
      1.0f, 0.0f, -1.0f, 0.0f,    0.0f },
    { "Light stick", "Attack held all match, 40% stick",
      0.4f, 0.0f, -1.0f, 0.0f,    0.0f },
    { "Hold ground", "Attack held, sit mid-arena and let them come",
      0.0f, 0.0f, -1.0f, 0.0f,    0.0f },
    { "Reset, full stick", "Light stick in; below 2000 rpm run at full stick until 3000",
      0.4f, 1.0f, -1.0f, 3000.0f, 2000.0f },
    { "Reset, light stick", "Light stick in; below 2000 rpm ease away until 3000",
      0.4f, 0.4f, -1.0f, 3000.0f, 2000.0f },
    { "Reset, no stick", "Light stick in; below 2000 rpm let go and just spin up",
      0.4f, 0.0f, -1.0f, 3000.0f, 2000.0f },
};
const int tactic_count = (int)(sizeof tactics / sizeof tactics[0]);

void driver_default(driver_t *d) {
    d->delay_s = 0.22f;
    d->aim_noise_m = 0.04f;
    d->rpm_noise = 0.08f;
    d->trims = true;
}

static float uniform(uint64_t *s) {
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return (float)((x * 0x2545F4914F6CDD1DULL) >> 40) / (float)(1 << 24) * 2.0f - 1.0f;
}

void pilot_init(pilot_t *p, const tactic_t *t, const driver_t *d, uint64_t seed) {
    *p = (pilot_t){0};
    p->tactic = *t;
    p->driver = *d;
    p->backing_off = t->go_rpm > 0.0f;   /* spin up before the first attack */
    p->rng = seed * 0x9E3779B97F4A7C15ULL + 1;
}

const sight_t *pilot_delayed(const pilot_t *p, float delay_s) {
    int back = (int)(delay_s / PILOT_PERIOD_S + 0.5f);
    if (back > p->filled - 1) back = p->filled - 1;
    if (back < 0) back = 0;
    return &p->seen[(p->head - 1 - back + 2 * PILOT_HISTORY) % PILOT_HISTORY];
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* Don't ask to go further into a wall that is already close. */
static float off_wall(float want, float pos, float half) {
    float room = half - fabsf(pos) - 0.12f;
    bool outward = want * pos > 0.0f;
    if (!outward || room > 0.35f) return want;
    return room <= 0.0f ? 0.0f : want * room / 0.35f;
}

pilot_out_t pilot_step(pilot_t *p, const sight_t *now, float half) {
    p->seen[p->head] = *now;
    p->head = (p->head + 1) % PILOT_HISTORY;
    if (p->filled < PILOT_HISTORY) p->filled++;

    const tactic_t *t = &p->tactic;
    const driver_t *d = &p->driver;
    const sight_t *s = pilot_delayed(p, d->delay_s);

    /* Aim error wanders over about a third of a second. */
    p->err_x += 0.03f * (d->aim_noise_m * 7.0f * uniform(&p->rng) - p->err_x);
    p->err_y += 0.03f * (d->aim_noise_m * 7.0f * uniform(&p->rng) - p->err_y);
    float rpm = s->rpm * (1.0f + d->rpm_noise * uniform(&p->rng));

    /* People do lead a moving target, by roughly their own reaction time. */
    float dx = s->opp_x + s->opp_vx * d->delay_s + p->err_x - (s->x + s->vx * d->delay_s);
    float dy = s->opp_y + s->opp_vy * d->delay_s + p->err_y - (s->y + s->vy * d->delay_s);
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 1e-3f) dist = 1e-3f;

    if (t->go_rpm > 0.0f) {
        if (rpm < t->quit_rpm) p->backing_off = true;
        if (rpm > t->go_rpm) p->backing_off = false;
    }

    /* Where to go, as a velocity. Full stick is worth about 1 m/s. */
    float speed = sqrtf(s->vx * s->vx + s->vy * s->vy);
    float ux = dx / dist, uy = dy / dist, want = t->approach_stick;
    if (p->backing_off) {
        /* A light push cannot stop a slide; let the tyres do it. */
        ux = -ux; uy = -uy;
        want = speed > 1.2f ? 0.0f : t->reset_stick;
    } else if (want <= 0.0f) {
        /* Holding ground: only ease back to the middle. */
        float r = sqrtf(s->x * s->x + s->y * s->y);
        if (r > 1e-3f) { ux = -s->x / r; uy = -s->y / r; }
        want = r > 0.3f ? 0.4f : 0.0f;
    }
    float wx = off_wall(want * ux, s->x, half), wy = off_wall(want * uy, s->y, half);

    /* Steer by the difference between that and how it is moving, or it orbits
     * and overshoots. */
    float sx = 0.0f, sy = 0.0f;
    if (want > 0.0f) {
        sx = wx + 0.8f * (wx - s->vx);
        sy = wy + 0.8f * (wy - s->vy);
    }
    float n = sqrtf(sx * sx + sy * sy);
    float cap = want > 0.6f ? 1.0f : want + 0.3f;
    if (n > cap) { sx *= cap / n; sy *= cap / n; }
    p->out.stick_x = sx;
    p->out.stick_y = sy;
    p->out.attack = t->attack_range_m < 0.0f || dist < t->attack_range_m;

    float e = s->led_error;
    p->out.trim = d->trims && fabsf(e) > 0.12f ? clampf(1.5f * e, -1.0f, 1.0f) : 0.0f;
    if (fabsf(p->out.trim) <= 0.15f) p->out.trim = 0.0f;
    return p->out;
}
