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
#define TRACK_FRESH_S 0.3f     /* an older track says nothing about now */
#define SWAP_MAX_S 1.2f        /* names stay swapped for less than this */

/* A hard hit leaves the foe helpless for about this long per joule lost. */
#define INERTIA 1.39e-3f
#define STUN_S_PER_J 0.03f

#define RECOIL_ANGLE 2.6f      /* rad from the way in to the way we are thrown */
#define REACH 0.17f            /* between centres at a hit, m */
#define SWING_LOOK 0.6f

#define LED_SMOOTH_S 0.1f
#define LED_CLOSE 0.12f        /* rad; near enough to leave alone */

const brain_tuning_t brain_tuning_default = {
    .slow_rpm = 1740.0f, .ready_rpm = 2180.0f, .finish_rpm = 1700.0f,
    .trade_rpm = 2180.0f,
    .evade_range = 0.83f, .evade_stick = 0.28f, .evade_out = 0.59f,
    .cross_stick = 0.94f, .strike_range = 0.46f, .strike_stick = 0.37f,
    .open_angle = 2.23f, .step_range = 0.64f, .step_stick = 0.72f, .step_in = -0.17f,
    .patience_s = 2.34f, .centre_stick = 0.05f, .circle = 0.72f,
    .press_stick = 0.4f, .bar_slow_rpm = 2000.0f, .wall_room = 0.6f, .brake_s = 0.5f,
    /* A bar's slow_rpm + 400 must stay below top_rpm, or it never goes in again.
     * On matches it had not seen, top_rpm won more and swing on top of it did not. */
    .swing = 0.0f, .swing_room = 1.3f, .top_rpm = 2600.0f,
};

/* In the struct's order. */
const char *const brain_tuning_names[BRAIN_TUNINGS] = {
    "slow_rpm", "ready_rpm", "finish_rpm", "trade_rpm", "evade_range", "evade_stick",
    "evade_out", "cross_stick", "strike_range", "strike_stick", "open_angle",
    "step_range", "step_stick", "step_in", "patience_s", "centre_stick", "circle",
    "press_stick", "bar_slow_rpm", "wall_room", "brake_s",
    "swing", "swing_room", "top_rpm"
};

void brain_config_default(brain_config_t *c) {
    c->foe = FOE_PLAIN;
    c->half = 1.22f;
    c->spin_dir = 1.0f;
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

static float off_by(const brain_track_t *t, const brain_fix_t *f, double when) {
    float dt = (float)(when - t->seen);
    return hypotf(f->x - (t->x + t->vx * dt), f->y - (t->y + t->vy * dt));
}

static void track_start(brain_track_t *t, const brain_fix_t *f, double when) {
    *t = (brain_track_t){ .x = f->x, .y = f->y, .seen = when, .known = true };
}

static void track(brain_track_t *t, const brain_fix_t *f, double when) {
    float dt = (float)(when - t->seen);
    if (!t->known || dt > TRACK_FRESH_S) {
        track_start(t, f, when);
        return;
    }
    if (dt < 1e-4f) return;     /* the same picture again */
    float ex = f->x - (t->x + t->vx * dt), ey = f->y - (t->y + t->vy * dt);
    if (hypotf(ex, ey) > TRACK_JUMP_M) {
        if (++t->rejected >= TRACK_JUMP_COUNT) track_start(t, f, when);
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

static bool fresh(const brain_track_t *t, double when) {
    return t->known && when - t->seen < TRACK_FRESH_S;
}

static void look(brain_t *b, const brain_input_t *in) {
    brain_fix_t me = in->me, foe = in->foe;
    double tm = in->now - me.age, tf = in->now - foe.age;

    if (me.valid && foe.valid && fresh(&b->me, tm) && fresh(&b->foe, tf)) {
        bool swapped = false;
        if (hypotf(me.x - foe.x, me.y - foe.y) < MERGED_M) {
            /* One blob: put them either side of it, as they last stood. */
            float dx = b->foe.x - b->me.x, dy = b->foe.y - b->me.y;
            float k = 0.5f * TOUCHING_M / (hypotf(dx, dy) + 1e-6f);
            me.x -= k * dx;  me.y -= k * dy;
            foe.x += k * dx; foe.y += k * dy;
        } else {
            /* Do they make more sense the other way round? */
            swapped = off_by(&b->me, &foe, tf) + off_by(&b->foe, &me, tm) + 0.1f <
                      off_by(&b->me, &me, tm) + off_by(&b->foe, &foe, tf);
        }
        if (!swapped) {
            b->swapped_since = 0.0;
        } else if (b->swapped_since == 0.0) {
            b->swapped_since = in->now;
        }
        if (swapped && in->now - b->swapped_since > SWAP_MAX_S) {
            /* It is the tracks that are crossed, not the names. */
            b->me.known = b->foe.known = false;
            b->swapped_since = 0.0;
        } else if (swapped) {
            me = in->foe;
            foe = in->me;
        }
    }
    if (me.valid) track(&b->me, &me, tm);
    if (foe.valid) track(&b->foe, &foe, tf);
}

/* ---- sliding and bouncing ---- */

/* A spinning ring climbs any wall it touches, so how it leaves depends on its
 * spin and hardly at all on how hard it arrived. Fitted to simulated matches. */
#define SLIDE_DRAG 3.3f        /* m/s^2, tyres dragging sideways */
#define BOUNCE_OUT 0.0021f     /* m/s off the wall per rpm */
#define BOUNCE_ALONG 0.0009f   /* m/s along it per rpm; which way depends on the spin */
#define BOUNCE_KEEPS 0.6f      /* of the speed along the wall */
#define ROBOT_R 0.09f

typedef struct { float x, y, vx, vy; } motion_t;

/* Where a sliding robot is after `dt`. rpm is + counter-clockwise from above; 0 is
 * one that isn't spinning, which a wall just stops. */
static motion_t slide(const brain_track_t *t, float dt, float half, float rpm) {
    motion_t m = { t->x, t->y, t->vx, t->vy };
    const float step = 0.01f, edge = half - ROBOT_R;
    for (; dt > 0.0f; dt -= step) {
        float h = dt < step ? dt : step, v = hypotf(m.vx, m.vy);
        float keep = v > SLIDE_DRAG * h ? 1.0f - SLIDE_DRAG * h / v : 0.0f;
        m.vx *= keep;
        m.vy *= keep;
        m.x += m.vx * h;
        m.y += m.vy * h;
        if (fabsf(m.x) > edge && m.x * m.vx > 0.0f) {
            float s = m.x > 0.0f ? 1.0f : -1.0f;
            m.x = s * edge;
            m.vx = -s * BOUNCE_OUT * fabsf(rpm);
            m.vy = BOUNCE_KEEPS * m.vy - s * BOUNCE_ALONG * rpm;
            rpm *= 0.5f;
        }
        if (fabsf(m.y) > edge && m.y * m.vy > 0.0f) {
            float s = m.y > 0.0f ? 1.0f : -1.0f;
            m.y = s * edge;
            m.vy = -s * BOUNCE_OUT * fabsf(rpm);
            m.vx = BOUNCE_KEEPS * m.vx + s * BOUNCE_ALONG * rpm;
            rpm *= 0.5f;
        }
    }
    return m;
}

/* Slower than this is driving, not sliding. */
#define BRAKE_SPEED 1.0f       /* m/s */

static bool soon(float pos, float vel, float edge, float time) {
    float room = edge - (vel > 0.0f ? pos : -pos);
    return fabsf(vel) > BRAKE_SPEED && room > 0.0f && room < fabsf(vel) * time;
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
    bool bar = b->cfg.foe == FOE_BAR;
    float slow = bar ? f->bar_slow_rpm : f->slow_rpm;
    float ready = bar ? slow + 400.0f : f->ready_rpm;
    if (v->rpm < slow) b->recovering = true;
    if (v->rpm >= ready || slow <= 0.0f) b->recovering = false;
    if (bar && !b->recovering) {
        b->move = MOVE_STRIKE;
        return (plan_t){ 1.0f, 0.0f, f->press_stick };
    }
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
static float off_wall(float want, float pos, float half, float slowing) {
    float room = half - fabsf(pos) - 0.12f;
    if (want * pos <= 0.0f || room > slowing) return want;
    return room <= 0.0f ? 0.0f : want * room / slowing;
}

brain_vec_t brain_stick(brain_vec_t dir, float want, brain_vec_t pos, brain_vec_t vel,
                        float half, float room) {
    if (want <= 0.0f) return (brain_vec_t){ 0.0f, 0.0f };
    /* Steer by the difference between the speed wanted and the speed it has, or
     * it orbits and overshoots. */
    float wx = off_wall(want * dir.x, pos.x, half, room);
    float wy = off_wall(want * dir.y, pos.y, half, room);
    float sx = wx + 0.8f * (wx - vel.x), sy = wy + 0.8f * (wy - vel.y);
    float n = hypotf(sx, sy), cap = want > 0.6f ? 1.0f : want + 0.3f;
    float k = n > cap ? cap / n : 1.0f;
    return (brain_vec_t){ k * sx, k * sy };
}

/* Room left at the next point on the way round. */
static float side_room(float side, brain_vec_t to, brain_vec_t pos, float half) {
    float x = fabsf(pos.x + 0.35f * side * to.y), y = fabsf(pos.y - 0.35f * side * to.x);
    return half - 0.12f - (x > y ? x : y);
}

float brain_side(float side, brain_vec_t to, brain_vec_t pos, float half) {
    bool blocked = side_room(side, to, pos, half) < 0.0f;
    return blocked && side_room(-side, to, pos, half) >= 0.0f ? -side : side;
}

static brain_vec_t turned(brain_vec_t d, float by) {
    float c = cosf(by), s = sinf(by);
    return (brain_vec_t){ c * d.x - s * d.y, s * d.x + c * d.y };
}

/* How far from a wall we would be thrown by hitting them while moving along `to`.
 * The teeth always come round the same way, so a hit throws us back and to the
 * side they come from: to the left when spinning clockwise. */
static float thrown_room(const brain_t *b, brain_vec_t them, brain_vec_t to) {
    brain_vec_t out = turned(to, -b->cfg.spin_dir * RECOIL_ANGLE);
    float edge = b->cfg.half - ROBOT_R;
    float x = them.x - to.x * REACH, y = them.y - to.y * REACH;
    float rx = (edge - x * (out.x > 0 ? 1.0f : -1.0f)) / (fabsf(out.x) + 1e-3f);
    float ry = (edge - y * (out.y > 0 ? 1.0f : -1.0f)) / (fabsf(out.y) + 1e-3f);
    return clampf(rx < ry ? rx : ry, 0.0f, 4.0f * edge);
}

/* Goes round them, on the way in, to where a hit throws us into the open. */
static brain_vec_t swing(const brain_t *b, const view_t *v, brain_vec_t dir) {
    brain_vec_t to = { v->dx, v->dy }, them = { v->x + v->dx * v->dist, v->y + v->dy * v->dist };
    float now = thrown_room(b, them, to), best = now + 0.1f, side = 0.0f;
    if (now >= b->tune.swing_room) return dir;
    for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
        float room = thrown_room(b, them, turned(to, s * SWING_LOOK));
        if (room > best) { best = room; side = -s; }
    }
    float by = b->tune.swing * side * (1.0f - now / b->tune.swing_room);
    return (brain_vec_t){ dir.x - by * to.y, dir.y + by * to.x };
}

/* Turn the plan into sticks. */
static brain_vec_t steer(brain_t *b, const view_t *v, plan_t p) {
    float half = b->cfg.half;
    brain_vec_t pos = { v->x, v->y }, vel = { v->vx, v->vy }, to = { v->dx, v->dy }, dir;
    if (p.in == 0.0f && p.across == 0.0f) {
        dir = (brain_vec_t){ -v->x, -v->y };
    } else {
        if (p.across > 0.0f) b->side = brain_side(b->side, to, pos, half);
        dir.x = p.in * to.x + p.across * b->side * to.y;
        dir.y = p.in * to.y - p.across * b->side * to.x;
    }
    if (b->move == MOVE_STRIKE && b->tune.swing > 0.0f) dir = swing(b, v, dir);
    float n = hypotf(dir.x, dir.y) + 1e-6f;
    dir.x /= n;
    dir.y /= n;
    return brain_stick(dir, p.stick, pos, vel, half, b->tune.wall_room);
}

/* Stick that brings the LED dot back to the front. */
static float trim(brain_t *b, const brain_input_t *in, float dt) {
    if (in->led_valid) {
        b->led += wrap(in->led_error - b->led) * clampf(dt / LED_SMOOTH_S, 0.0f, 1.0f);
        b->led = wrap(b->led);
        b->led_seen = in->now;
    }
    if (in->now - b->led_seen > b->cfg.lost_s || fabsf(b->led) < LED_CLOSE) return 0.0f;
    return clampf(1.5f * b->led, -1.0f, 1.0f);
}

brain_output_t brain_step(brain_t *b, const brain_input_t *in) {
    brain_output_t out = { .attack = true };
    float dt = clampf((float)(in->now - b->last), 0.0f, 0.1f);
    b->last = in->now;
    look(b, in);
    out.trim = trim(b, in, dt);

    if (in->spin_valid) {
        b->spin = fabsf(in->spin);
        b->spin_seen = in->now - in->spin_age;
    }

    float me_age = (float)(in->now - b->me.seen), foe_age = (float)(in->now - b->foe.seen);
    if (!b->me.known || !b->foe.known || me_age > b->cfg.lost_s ||
        foe_age > b->cfg.lost_s || in->now - b->spin_seen > b->cfg.lost_s) {
        b->move = MOVE_LOST;        /* spin in place until it can see again */
        return out;
    }

    /* Where both will be when the stick acts. */
    float am = me_age + b->cfg.response_s, af = foe_age + b->cfg.response_s;
    view_t v = { .rpm = b->spin * RPM };
    motion_t me = slide(&b->me, am, b->cfg.half, b->cfg.spin_dir * v.rpm);
    /* Theirs is driven, not sliding: only the walls change it. */
    float edge = b->cfg.half - ROBOT_R;
    v.x = me.x; v.y = me.y; v.vx = me.vx; v.vy = me.vy;
    float dx = clampf(b->foe.x + b->foe.vx * af, -edge, edge) - v.x;
    float dy = clampf(b->foe.y + b->foe.vy * af, -edge, edge) - v.y;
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

    brain_vec_t stick = steer(b, &v, choose(b, &v, dt));
    out.stick_x = stick.x;
    out.stick_y = stick.y;
    out.brake = soon(me.x, me.vx, edge, b->tune.brake_s) ||
                soon(me.y, me.vy, edge, b->tune.brake_s) ||
                (b->tune.top_rpm > 0.0f && v.rpm > b->tune.top_rpm);
    return out;
}
