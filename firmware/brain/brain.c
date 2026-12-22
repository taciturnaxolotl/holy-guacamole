#include "brain.h"

#include <math.h>

#define RPM 9.549297f
#define TWO_PI 6.2831853f

/* Tracking: a position-and-velocity filter for irregular sightings. */
#define TRACK_POS_S 0.02f      /* smoothing times */
#define TRACK_VEL_S 0.06f
#define TRACK_SPEED_MAX 7.0f   /* m/s */
#define TRACK_JUMP_M 0.30f     /* further off than this is suspect */
#define TRACK_JUMP_COUNT 6     /* unless it keeps saying so */
#define TOUCHING_M 0.16f       /* centre to centre in contact */
#define MERGED_M 0.05f         /* two robots can't be this close: one blob */

/* A hard hit leaves the foe helpless for about this long per joule lost. */
#define INERTIA 1.39e-3f
#define STUN_S_PER_J 0.03f

const brain_tuning_t brain_tuning_default = {
    .slow_rpm = 1740.0f, .ready_rpm = 2180.0f, .finish_rpm = 1700.0f,
    .trade_rpm = 3890.0f,
    .evade_range = 0.83f, .evade_stick = 0.28f, .evade_out = 0.59f,
    .cross_stick = 0.94f, .strike_range = 0.46f, .strike_stick = 0.37f,
    .open_angle = 2.23f, .step_range = 0.64f, .step_stick = 0.72f, .step_in = -0.17f,
    .patience_s = 2.34f, .centre_stick = 0.05f, .circle = 0.72f,
    .press_stick = 0.4f,
};

void brain_config_default(brain_config_t *c) {
    c->foe = FOE_PLAIN;
    c->half = 1.22f;
    c->response_s = 0.0f;
    c->lost_s = 0.4f;
}

void brain_init(brain_t *b, const brain_config_t *c) {
    *b = (brain_t){0};
    b->cfg = *c;
    b->tune = brain_tuning_default;
    b->side = 1.0f;
    b->recovering = true;
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static float wrap(float a) {
    while (a > 0.5f * TWO_PI) a -= TWO_PI;
    while (a < -0.5f * TWO_PI) a += TWO_PI;
    return a;
}

/* ---- tracking ---- */

static float off_by(const brain_track_t *t, const brain_fix_t *f, float when) {
    float dt = when - t->seen;
    return hypotf(f->x - (t->x + t->vx * dt), f->y - (t->y + t->vy * dt));
}

static void track(brain_track_t *t, const brain_fix_t *f, float when) {
    float dt = when - t->seen;
    if (!t->known) {
        *t = (brain_track_t){ .x = f->x, .y = f->y, .seen = when, .known = true };
        return;
    }
    if (dt < 1e-4f) return;     /* the same picture again */
    if (dt > 0.3f) {            /* out of sight: the old speed means nothing */
        *t = (brain_track_t){ .x = f->x, .y = f->y, .seen = when, .known = true };
        return;
    }
    float ex = f->x - (t->x + t->vx * dt), ey = f->y - (t->y + t->vy * dt);
    if (hypotf(ex, ey) > TRACK_JUMP_M && ++t->rejected < TRACK_JUMP_COUNT) return;
    if (t->rejected >= TRACK_JUMP_COUNT) {
        *t = (brain_track_t){ .x = f->x, .y = f->y, .seen = when, .known = true };
        return;
    }
    t->rejected = 0;
    float a = dt / (dt + TRACK_POS_S), g = dt / (dt + TRACK_VEL_S);
    t->x += t->vx * dt + a * ex;
    t->y += t->vy * dt + a * ey;
    t->vx = clampf(t->vx + g * a * ex / dt, -TRACK_SPEED_MAX, TRACK_SPEED_MAX);
    t->vy = clampf(t->vy + g * a * ey / dt, -TRACK_SPEED_MAX, TRACK_SPEED_MAX);
    t->seen = when;
}

static void look(brain_t *b, const brain_input_t *in) {
    brain_fix_t me = in->me, foe = in->foe;
    float tm = in->now - me.age, tf = in->now - foe.age;

    if (me.valid && foe.valid && b->me.known && b->foe.known) {
        if (hypotf(me.x - foe.x, me.y - foe.y) < MERGED_M) {
            /* One blob: put them either side of it, as they last stood. */
            float dx = b->foe.x - b->me.x, dy = b->foe.y - b->me.y;
            float d = hypotf(dx, dy) + 1e-6f;
            float k = 0.5f * TOUCHING_M / d;
            me.x -= k * dx;  me.y -= k * dy;
            foe.x += k * dx; foe.y += k * dy;
        } else if (off_by(&b->me, &foe, tf) + off_by(&b->foe, &me, tm) + 0.1f <
                   off_by(&b->me, &me, tm) + off_by(&b->foe, &foe, tf)) {
            /* They make more sense the other way round. */
            brain_fix_t swap = me;
            me = foe;
            foe = swap;
        }
    }
    if (me.valid) track(&b->me, &me, tm);
    if (foe.valid) track(&b->foe, &foe, tf);
}

/* ---- what to do ---- */

typedef struct {
    float x, y, vx, vy;            /* us, by the time the stick acts */
    float dx, dy, dist;            /* unit vector and distance to them */
    float closing, bearing, rpm;   /* bearing: 0 in front of them, pi behind */
    bool  stunned, guarded;
} view_t;

/* Mix of closing (in) and going round (across), and how much stick. in and
 * across both 0 means towards the middle. */
typedef struct { float in, across, stick; } plan_t;

static plan_t to_centre(const brain_t *b, const view_t *v) {
    bool out = hypotf(v->x, v->y) > 0.25f;
    return (plan_t){ 0.0f, 0.0f, out ? b->tune.centre_stick : 0.0f };
}

static plan_t choose(brain_t *b, const view_t *v, float dt) {
    const brain_tuning_t *f = &b->tune;
    if (b->cfg.foe == FOE_BAR) {
        b->move = MOVE_STRIKE;
        return (plan_t){ 1.0f, 0.0f, f->press_stick };
    }
    if (v->rpm < f->slow_rpm) b->recovering = true;
    if (v->rpm > f->ready_rpm) b->recovering = false;
    bool finish = v->stunned && v->rpm > f->finish_rpm;
    bool open = !v->guarded || v->stunned || fabsf(v->bearing) > f->open_angle ||
                v->rpm > f->trade_rpm;

    if (b->recovering && !finish) {
        b->move = MOVE_RECOVER;
        b->waited = 0.0f;
        if (v->dist > f->evade_range) return to_centre(b, v);
        return (plan_t){ -f->evade_out, 1.0f, f->evade_stick };
    }
    if (open) {
        b->move = MOVE_STRIKE;
        b->waited = 0.0f;
        return (plan_t){ 1.0f, 0.0f,
                         v->dist < f->strike_range ? f->strike_stick : f->cross_stick };
    }
    if (v->closing > 0.4f && v->dist < f->step_range) {
        b->move = MOVE_SLIP;
        return (plan_t){ f->step_in, 1.0f, f->step_stick };
    }
    b->waited += dt;
    if (b->waited < f->patience_s) {
        b->move = MOVE_WAIT;
        return to_centre(b, v);
    }
    b->move = MOVE_CIRCLE;
    return (plan_t){ 1.0f - f->circle, f->circle, f->cross_stick };
}

/* Don't ask to go further into a wall that is already close. */
static float off_wall(float want, float pos, float half) {
    float room = half - fabsf(pos) - 0.12f;
    if (want * pos <= 0.0f || room > 0.35f) return want;
    return room <= 0.0f ? 0.0f : want * room / 0.35f;
}

/* Turn the plan into sticks. Full stick is worth about 1 m/s, so steer by the
 * difference between the speed wanted and the speed it has. */
static void steer(brain_t *b, const view_t *v, plan_t p, brain_output_t *out) {
    float half = b->cfg.half;
    float ux, uy;
    if (p.in == 0.0f && p.across == 0.0f) {
        float r = hypotf(v->x, v->y) + 1e-6f;
        ux = -v->x / r;
        uy = -v->y / r;
    } else {
        if (p.across > 0.0f) {
            /* Circle the other way rather than into a wall. */
            float nx = v->x + 0.35f * b->side * v->dy, ny = v->y - 0.35f * b->side * v->dx;
            if (fabsf(nx) > half - 0.12f || fabsf(ny) > half - 0.12f) b->side = -b->side;
        }
        ux = p.in * v->dx + p.across * b->side * v->dy;
        uy = p.in * v->dy - p.across * b->side * v->dx;
        float n = hypotf(ux, uy) + 1e-6f;
        ux /= n;
        uy /= n;
    }
    if (p.stick <= 0.0f) return;
    float wx = off_wall(p.stick * ux, v->x, half), wy = off_wall(p.stick * uy, v->y, half);
    float sx = wx + 0.8f * (wx - v->vx), sy = wy + 0.8f * (wy - v->vy);
    float n = hypotf(sx, sy), cap = p.stick > 0.6f ? 1.0f : p.stick + 0.3f;
    float k = n > cap ? cap / n : 1.0f;
    out->stick_x = k * sx;
    out->stick_y = k * sy;
}

brain_output_t brain_step(brain_t *b, const brain_input_t *in) {
    brain_output_t out = { 0.0f, 0.0f, true };
    float dt = clampf(in->now - b->last, 0.0f, 0.1f);
    b->last = in->now;
    look(b, in);

    if (in->spin_valid) {
        b->spin = fabsf(in->spin);
        b->spin_seen = in->now - in->spin_age;
    }

    float me_age = in->now - b->me.seen, foe_age = in->now - b->foe.seen;
    if (!b->me.known || !b->foe.known || me_age > b->cfg.lost_s ||
        foe_age > b->cfg.lost_s || in->now - b->spin_seen > b->cfg.lost_s) {
        b->move = MOVE_LOST;        /* spin in place until it can see again */
        return out;
    }

    /* Where both will be when the stick acts. */
    float am = me_age + b->cfg.response_s, af = foe_age + b->cfg.response_s;
    view_t v = { .vx = b->me.vx, .vy = b->me.vy, .rpm = b->spin * RPM };
    v.x = b->me.x + b->me.vx * am;
    v.y = b->me.y + b->me.vy * am;
    float dx = b->foe.x + b->foe.vx * af - v.x, dy = b->foe.y + b->foe.vy * af - v.y;
    v.dist = hypotf(dx, dy);
    if (v.dist < 1e-3f) v.dist = 1e-3f;
    v.dx = dx / v.dist;
    v.dy = dy / v.dist;
    v.closing = -(b->foe.vx * v.dx + b->foe.vy * v.dy);

    /* A sudden loss of spin close to them was a hit. */
    float spin = b->spin;
    if (spin < b->fast_spin - 30.0f) {
        float lost_j = 0.5f * INERTIA * (b->fast_spin * b->fast_spin - spin * spin);
        if (v.dist < 0.5f && in->now + STUN_S_PER_J * lost_j > b->stunned_until)
            b->stunned_until = in->now + STUN_S_PER_J * lost_j;
        b->fast_spin = spin;
    }
    b->fast_spin += (spin - b->fast_spin) * clampf(dt / 0.05f, 0.0f, 1.0f);
    v.stunned = in->foe_stunned_valid ? in->foe_stunned : in->now < b->stunned_until;

    /* Which way they face. Robots mostly drive forwards; one that is slow or
     * backing away is taken to be facing us. */
    float at_us = atan2f(-v.dy, -v.dx);
    if (in->foe_heading_valid) {
        b->front = in->foe_heading;
    } else if (hypotf(b->foe.vx, b->foe.vy) > 0.6f && v.closing > -0.3f && !v.stunned) {
        b->front = atan2f(b->foe.vy, b->foe.vx);
        b->front_seen = in->now;
    } else if (in->now - b->front_seen > 0.25f) {
        b->front = at_us;
    }
    v.bearing = wrap(at_us - b->front);
    v.guarded = (b->cfg.foe == FOE_VERTICAL && !in->foe_weapon_slow) ||
                b->cfg.foe == FOE_WEDGE;

    steer(b, &v, choose(b, &v, dt), &out);
    return out;
}
