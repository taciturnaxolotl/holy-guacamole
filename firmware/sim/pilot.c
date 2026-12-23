#include "pilot.h"

#include "app/control_loop.h"
#include "math/angle.h"
#include "rng.h"

#include <math.h>
#include <stddef.h>

const tactic_t tactics[] = {
    { "Chase", "Cruise speed, full stick at the opponent from the start",
      1.0f, 0.0f,  0.0f, 0.0f,    0.0f, PATH_STRAIGHT },
    { "Pounce", "Full stick, attack button only within 0.8 m",
      1.0f, 0.0f,  0.8f, 0.0f,    0.0f, PATH_STRAIGHT },
    { "Flat out", "Attack held all match, full stick",
      1.0f, 0.0f, -1.0f, 0.0f,    0.0f, PATH_STRAIGHT },
    { "Light stick", "Attack held all match, 40% stick",
      0.4f, 0.0f, -1.0f, 0.0f,    0.0f, PATH_STRAIGHT },
    { "Hold ground", "Attack held, sit mid-arena and let them come",
      0.0f, 0.0f, -1.0f, 0.0f,    0.0f, PATH_STRAIGHT },
    { "Reset, full stick", "Light stick in; below 2000 rpm run at full stick until 3000",
      0.4f, 1.0f, -1.0f, 3000.0f, 2000.0f, PATH_STRAIGHT },
    { "Reset, light stick", "Light stick in; below 2000 rpm ease away until 3000",
      0.4f, 0.4f, -1.0f, 3000.0f, 2000.0f, PATH_STRAIGHT },
    { "Reset, no stick", "Light stick in; below 2000 rpm let go and just spin up",
      0.4f, 0.0f, -1.0f, 3000.0f, 2000.0f, PATH_STRAIGHT },
    { "Fast in, light strike", "Full stick across the arena, 40% for the last half metre",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_EASE_IN },
    { "Flank", "Circle to its side or back, then go in",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_FLANK },
    { "Spiral", "Circle while closing in",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_SPIRAL },
    { "Zigzag", "Weave on the way in",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_ZIGZAG },
    { "Sidestep", "Let it charge, slip aside, hit it as it passes",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_SIDESTEP },
    { "Fighter", "Read the situation: hit, slip, circle, wait or recover",
      1.0f, 0.0f, -1.0f, 0.0f, 0.0f, PATH_FIGHTER },
};
const int tactic_count = (int)(sizeof tactics / sizeof tactics[0]);

void driver_default(driver_t *d) {
    d->delay_s = 0.22f;
    d->aim_noise_m = 0.04f;
    d->rpm_noise = 0.08f;
    d->trims = true;
    camera_default(&d->camera);
    d->camera.on = false;
}

void driver_beginner(driver_t *d) {
    driver_default(d);
    d->delay_s = 0.35f;
    d->aim_noise_m = 0.12f;
    d->beginner = true;
}

void pilot_init(pilot_t *p, const tactic_t *t, const driver_t *d, uint64_t seed) {
    *p = (pilot_t){0};
    p->tactic = *t;
    p->driver = *d;
    brain_config_t bc;
    brain_config_default(&bc);
    brain_init(&p->brain, &bc);
    camera_init(&p->camera, &d->camera, seed);
    p->backing_off = t->go_rpm > 0.0f;   /* spin up before the first attack */
    p->side = 1.0f;
    p->rng = seed * 0x9E3779B97F4A7C15ULL + 1;
}

/* -1 to 1 */
static float wobble(pilot_t *p) { return 2.0f * rng_unit(&p->rng) - 1.0f; }

const sight_t *pilot_delayed(const pilot_t *p, float delay_s) {
    int back = (int)(delay_s / PILOT_PERIOD_S + 0.5f);
    if (back > p->filled - 1) back = p->filled - 1;
    if (back < 0) back = 0;
    return &p->seen[(p->head - 1 - back + 2 * PILOT_HISTORY) % PILOT_HISTORY];
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* Turn the direction to the opponent, (*ux, *uy), into the direction to travel
 * for the tactic's path. Returns the fraction of the approach speed to use. */
static float choose_path(pilot_t *p, const sight_t *s, float dist, float half,
                         float *ux, float *uy) {
    float dx = *ux, dy = *uy;
    /* 0 when in front of the opponent, +-pi behind it. */
    float bearing = wrap_pi(atan2f(-dy, -dx) - s->opp_heading);
    float side = p->side, in = 1.0f, across = 0.0f, speed = 1.0f;

    switch (p->tactic.path) {
    case PATH_FLANK:
        if (dist > 0.6f || fabsf(bearing) > 1.6f) break;
        side = bearing > 0.0f ? 1.0f : -1.0f;       /* the short way round */
        in = (dist - 0.38f) * 4.0f;
        across = 1.0f;
        break;
    case PATH_SPIRAL:
        if (dist > 0.8f) break;
        in = 0.6f;
        across = 0.8f;
        break;
    case PATH_ZIGZAG:
        if (dist < 0.3f) break;
        side = fmodf(p->t, 1.0f) < 0.5f ? 1.0f : -1.0f;
        across = 1.0f;
        break;
    case PATH_SIDESTEP: {
        float closing = -(s->opp_vx * dx + s->opp_vy * dy);
        bool charging = closing > 0.5f && fabsf(bearing) < 0.9f;
        if (charging && dist < 0.9f) {
            in = 0.0f;
            across = 1.0f;
        } else if (dist > 0.6f && fabsf(bearing) < 0.9f) {
            in = 0.0f;
            speed = 0.0f;       /* wait for it, spinning up */
        }
        break;
    }
    case PATH_EASE_IN:
        if (dist < 0.55f) speed = 0.4f;
        break;
    case PATH_FIGHTER:
    case PATH_STRAIGHT:
        break;
    }

    if (across > 0.0f && p->tactic.path != PATH_FLANK && p->tactic.path != PATH_ZIGZAG) {
        side = brain_side(side, (brain_vec_t){ dx, dy }, (brain_vec_t){ s->x, s->y }, half);
    }
    p->side = side;
    /* side = +1 raises the bearing: counter-clockwise round the opponent. */
    float x = in * dx + across * side * dy, y = in * dy - across * side * dx;
    float n = sqrtf(x * x + y * y);
    if (n > 1e-3f) { *ux = x / n; *uy = y / n; }
    return speed;
}

/* Hand the brain what a person sees, or what a camera does. */
static brain_output_t ask_brain(pilot_t *p, const sight_t *s, float rpm, float half) {
    float late = p->driver.delay_s < p->t ? p->driver.delay_s : p->t;
    p->brain.cfg.foe = s->opp_type;
    p->brain.cfg.half = half;
    brain_input_t in = {
        .now = p->t,
        .me = { s->x, s->y, late, true },
        .foe = { s->opp_x + p->err_x, s->opp_y + p->err_y, late, true },
        .spin = rpm / RAD_S_TO_RPM, .spin_age = late, .spin_valid = true,
        .led_error = s->led_error, .led_valid = p->driver.trims,
        .foe_heading = s->opp_heading, .foe_heading_valid = true,
        .foe_stunned = s->opp_stunned, .foe_stunned_valid = true,
        .foe_weapon_slow = s->opp_weapon_slow,
    };
    if (p->driver.camera.on) {
        late = p->driver.camera.delay_s < p->t ? p->driver.camera.delay_s : p->t;
        const sight_t *c = pilot_delayed(p, late);
        camera_view_t v = camera_look(&p->camera, c->x, c->y, c->opp_x, c->opp_y,
                                      c->rpm / RAD_S_TO_RPM, c->led_error, PILOT_PERIOD_S);
        in = (brain_input_t){
            .now = p->t,
            .me = { v.x, v.y, late, v.valid },
            .foe = { v.opp_x, v.opp_y, late, v.valid },
            .spin = v.spin, .spin_age = late, .spin_valid = v.valid,
            .led_error = v.led_error, .led_valid = v.led_valid,
        };
    }
    return brain_step(&p->brain, &in);
}

/* Keep the heading LED pointing forward with the trim stick. */
static float trim_stick(const driver_t *d, float led_error) {
    float trim = d->trims && fabsf(led_error) > 0.12f ? clampf(1.5f * led_error, -1.0f, 1.0f)
                                                      : 0.0f;
    return fabsf(trim) <= 0.15f ? 0.0f : trim;
}

pilot_out_t pilot_step(pilot_t *p, const sight_t *now, float half) {
    p->t += PILOT_PERIOD_S;
    p->seen[p->head] = *now;
    p->head = (p->head + 1) % PILOT_HISTORY;
    if (p->filled < PILOT_HISTORY) p->filled++;

    const tactic_t *t = &p->tactic;
    const driver_t *d = &p->driver;
    const sight_t *s = pilot_delayed(p, d->delay_s);

    /* Aim error wanders over about a third of a second. */
    p->err_x += 0.03f * (d->aim_noise_m * 7.0f * wobble(p) - p->err_x);
    p->err_y += 0.03f * (d->aim_noise_m * 7.0f * wobble(p) - p->err_y);
    float rpm = s->rpm * (1.0f + d->rpm_noise * wobble(p));

    if (t->path == PATH_FIGHTER) {
        brain_output_t o = ask_brain(p, s, rpm, half);
        p->out = (pilot_out_t){ o.stick_x, o.stick_y, o.trim, o.attack, o.brake };
        return p->out;
    }

    if (d->beginner) {
        float ex = s->opp_x - s->x + p->err_x, ey = s->opp_y - s->y + p->err_y;
        float far = sqrtf(ex * ex + ey * ey) + 1e-3f, off = fabsf(s->led_error);
        if (off > 0.6f) p->trimming = true;
        if (off < 0.15f) p->trimming = false;
        p->out = (pilot_out_t){ .stick_x = ex / far, .stick_y = ey / far, .attack = true,
                                .trim = p->trimming ? (s->led_error > 0.0f ? 0.6f : -0.6f) : 0.0f };
        return p->out;
    }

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
    } else {
        want *= choose_path(p, s, dist, half, &ux, &uy);
    }
    brain_vec_t stick = brain_stick((brain_vec_t){ ux, uy }, want, (brain_vec_t){ s->x, s->y },
                                    (brain_vec_t){ s->vx, s->vy }, half,
                                    BRAIN_WALL_ROOM);
    p->out.stick_x = stick.x;
    p->out.stick_y = stick.y;
    p->out.attack = t->attack_range_m < 0.0f || dist < t->attack_range_m;

    p->out.trim = trim_stick(d, s->led_error);
    return p->out;
}
