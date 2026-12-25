/*
 * The 3D match as something to learn from: train.py loads this as a library.
 *
 * The all-in-one driver keeps driving. An action adds to its stick, in a frame
 * pointing at the opponent, and can hold or release its brake; all zeros is the
 * driver as it is. What the network sees (`obs`) comes only from the driver's
 * own tracks, so it would be there on the real robot too. What only the
 * simulator knows goes in `priv`, for judging actions during training.
 *
 * One match at a time per process: the firmware keeps some state in statics.
 */

#include "match3d.h"

#include <assert.h>
#include <math.h>
#include <string.h>

#define ACTIONS 3        /* stick towards them, stick to their left, brake */
#define OBS 38
#define PRIV (32 + FOES)
#define BRAKE_REST 0.3f
#define PILOT_TICKS ((unsigned long)(PILOT_PERIOD_S / TICK_S + 0.5))
#define FOES (OPP_KIND_COUNT + ROBOT_COUNT)

static match3d_t m;
static bool open_;
static float last[ACTIONS], last_spin;
static double last_score, last_joules;
static int foe_;

/* For dashboard.py: 60 times a second, where every body is (x, y, z and a quaternion),
 * then the rules' stick, the stick as corrected, guac's spin and how worn each is. */
#define FILM_TICKS 33
#define FILM_EXTRA 7
static float *film;
static int film_most, film_n;
void env_film(float *rows, int most) { film = rows; film_most = most; film_n = 0; }
int env_filmed(void) { return film_n; }
int env_film_row(void) { return (open_ ? 7 * (int)m.w.m->nbody : 0) + FILM_EXTRA; }

int env_obs(void) { return OBS; }
int env_priv(void) { return PRIV; }
/* Name of opponent `k`, NULL for one without a body, "" past the end. */
const char *env_foe(int k) {
    if (k < 0 || k >= FOES) return "";
    if (k == OPP_KIND_COUNT + ROBOT_DOJO) return NULL;      /* nobody to beat there */
    return k < OPP_KIND_COUNT ? match3d_foe_name((opponent_kind_t)k)
                              : match3d_robot_name((robot_t)(k - OPP_KIND_COUNT));
}

static double ours(void);
static double theirs(void);
static void film_frame(void) {
    if (!film || film_n >= film_most || m.tick % FILM_TICKS) return;
    float *f = film + film_n++ * env_film_row();
    for (int k = 0; k < m.w.m->nbody; k++) {
        for (int j = 0; j < 3; j++) *f++ = (float)m.w.d->xpos[3 * k + j];
        for (int j = 0; j < 4; j++) *f++ = (float)m.w.d->xquat[4 * k + j];
    }
    *f++ = m.pilot.out.stick_x;
    *f++ = m.pilot.out.stick_y;
    *f++ = m.stick_x;
    *f++ = m.stick_y;
    *f++ = (float)world3d_rpm(&m.w);
    *f++ = (float)ours();
    *f = (float)theirs();
}

static double worst(double a, double b, double c) { return fmax(a, fmax(b, c)); }
/* How close each robot is to being broken, 0 to 1. */
static double ours(void) {
    return worst(m.wear[PART_FRAME], m.wear[PART_BOARD],
                 fmin(m.wear[PART_MOTOR_A], m.wear[PART_MOTOR_B]));
}
static double theirs(void) {
    return worst(m.wear[PART_FOE_FRAME], m.wear[PART_FOE_BOARD],
                 fmin(m.wear[PART_FOE_L], m.wear[PART_FOE_R]));
}

/* How the match stands, about -1 to 1. Half is how close each is to being broken, the
 * rest every part's wear, since one dead wheel or weapon counts too, and what else the
 * judges score. That part grows with the clock, or the first few seconds of chasing would
 * move it more than all the rest. Only its changes are rewarded. */
static double score(void) {
    double w[PART_COUNT];
    for (int k = 0; k < PART_COUNT; k++) w[k] = fmin(m.wear[k], 1.0);
    double us = 0.5 * fmin(ours(), 1.0) + 0.5 * (w[PART_FRAME] + w[PART_BOARD] + w[PART_MOTOR_A] + w[PART_MOTOR_B]) / 4.0;
    double them = 0.5 * fmin(theirs(), 1.0) + 0.5 * (w[PART_FOE_FRAME] + w[PART_FOE_BOARD] + w[PART_FOE_L] +
                                          w[PART_FOE_R] + w[PART_WEAPON]) / 5.0;
    double chase = (m.chase_us + 1.0) / (m.chase_us + m.chase_them + 2.0);
    double hold = (m.hold_us + 2.0) / (m.hold_us + m.hold_them + 4.0);
    return them - us + 0.2 * (chase - 0.5 + hold - 0.5) * fmin(match3d_time(&m) / MATCH3D_S, 1.0);
}

static float ahead(const brain_track_t *t, float *y) {
    float dt = fminf((float)((double)m.pilot.t - t->seen), 0.15f);
    *y = t->y + t->vy * dt;
    return t->x + t->vx * dt;
}

/* Unit vector from us to them, as the driver's tracks have it. */
static float towards(float *ux, float *uy) {
    const brain_t *b = &m.pilot.brain;
    float my, fy, mx = ahead(&b->me, &my), fx = ahead(&b->foe, &fy);
    float dx = fx - mx, dy = fy - my, d = hypotf(dx, dy);
    if (!b->me.known || !b->foe.known || d < 1e-3f) { *ux = 1.0f; *uy = 0.0f; return 1.0f; }
    *ux = dx / d;
    *uy = dy / d;
    return d;
}

/* Metres to the wall from (x, y) along (ux, uy). */
static float room(float x, float y, float ux, float uy) {
    float h = 1.22f, a = fabsf(ux) < 1e-4f ? 9.0f : ((ux > 0 ? h : -h) - x) / ux;
    float b = fabsf(uy) < 1e-4f ? 9.0f : ((uy > 0 ? h : -h) - y) / uy;
    return fminf(fmaxf(fminf(a, b), 0.0f), 3.0f);
}

static void look(float *o, float *p) {
    const brain_t *b = &m.pilot.brain;
    const pilot_out_t *r = &m.pilot.out;
    float ux, uy, my, fy, mx = ahead(&b->me, &my), fx = ahead(&b->foe, &fy);
    float d = towards(&ux, &uy);
    double now = m.pilot.t;
    int n = 0;
#define IN(x, y) o[n++] = (x) * ux + (y) * uy; o[n++] = -(x) * uy + (y) * ux
    o[n++] = d;
    IN(b->me.vx, b->me.vy);
    IN(b->foe.vx, b->foe.vy);
    bool front = b->front_seen > 0.0 && now - b->front_seen < 1.0;
    float face = b->front - atan2f(-uy, -ux);      /* 0: it faces us */
    o[n++] = front ? cosf(face) : 0.0f;
    o[n++] = front ? sinf(face) : 0.0f;
    float spin = fabsf(b->spin) / 419.0f;          /* 4,000 rpm */
    o[n++] = spin;
    o[n++] = 5.0f * (spin - last_spin);
    last_spin = spin;
    o[n++] = b->fast_spin / 419.0f;
    o[n++] = fminf(fmaxf((float)(b->stunned_until - now), 0.0f), 2.0f);
    o[n++] = room(mx, my, ux, uy);
    o[n++] = room(mx, my, -ux, -uy);
    o[n++] = room(mx, my, -uy, ux);
    o[n++] = room(mx, my, uy, -ux);
    o[n++] = room(fx, fy, ux, uy);
    o[n++] = fminf(room(fx, fy, -uy, ux), room(fx, fy, uy, -ux));
    IN(r->stick_x, r->stick_y);
    o[n++] = r->brake;
    o[n++] = b->recovering;
    for (int k = MOVE_RECOVER; k <= MOVE_LOST; k++) o[n++] = b->move == (move_t)k;
    for (int k = 0; k < ACTIONS; k++) o[n++] = last[k];
    o[n++] = b->led;
    o[n++] = fminf((float)(now - b->foe.seen), 1.0f);
    for (int k = FOE_PLAIN; k <= FOE_BAR; k++) o[n++] = b->cfg.foe == (foe_t)k;
    o[n++] = b->side;
    o[n++] = (float)(match3d_time(&m) / MATCH3D_S);
    assert(n == OBS);

    const world3d_t *w = &m.w;
    const mjtNum *q = w->d->qpos + w->melty_q, *v = w->d->qvel + w->melty_v;
    const mjtNum *f = w->d->qpos + w->foe_q, *u = w->d->qvel + w->foe_v;
    float *const keep = o;
    o = p;
    n = 0;
    IN((float)(f[0] - q[0]), (float)(f[1] - q[1]));
    IN((float)v[0], (float)v[1]);
    IN((float)u[0], (float)u[1]);
    IN(cosf(m.opp.heading), sinf(m.opp.heading));
    o = keep;
    p[n++] = (float)(q[2] * 5.0);
    p[n++] = (float)(f[2] * 5.0);
    p[n++] = (float)world3d_rpm(w) / 4000.0f;
    p[n++] = (float)world3d_up(w);
    p[n++] = (float)world3d_foe_up(w);
    p[n++] = m.opp.weapon;
    for (int k = 0; k < PART_COUNT; k++) p[n++] = (float)m.wear[k];
    p[n++] = (float)((m.hurt_foe - m.hurt_melty) / 150.0);
    p[n++] = (float)fmin(m.melty_slow_s / COUNT_OUT_S, 1.0);
    p[n++] = (float)fmin((match3d_time(&m) - m.melty_mark_t) / COUNT_OUT_S, 1.0);
    p[n++] = (float)fmin((match3d_time(&m) - m.foe_mark_t) / COUNT_OUT_S, 1.0);
    p[n++] = (float)fmin((m.stunned_until - match3d_time(&m)), 2.0) * (match3d_time(&m) < m.stunned_until);
    p[n++] = (float)((m.chase_us - m.chase_them + m.hold_us - m.hold_them) / 60.0);
    p[n++] = (float)(m.cfg.tyre_mu - 1.0);
    p[n++] = (float)(m.cfg.strength - 1.0);
    p[n++] = (float)m.cfg.foe_ease;
    for (int k = 0; k < FOES; k++) p[n++] = k == foe_;
    assert(n == PRIV);
#undef IN
}

/* Start a match. `quick` uses coarser physics, good enough to learn from. `rock` and
 * `flat` are rock_damp and steer_flat_rpm; flat below zero leaves the usual one. `spin`
 * is which way guac turns seen from above: -1 clockwise like the real one, or 1.
 * `ease` below 1 is a weaker opponent. */
int env_open(const char *dir, int foe, unsigned seed, int quick, int camera, float mu,
             float strength, float rock, float flat, float spin, float ease, float *obs, float *priv) {
    if (open_) match3d_free(&m);
    match3d_config_t c;
    match3d_config_default(&c);
    if (foe < OPP_KIND_COUNT) c.opponent = (opponent_kind_t)foe;
    else c.robot = (robot_t)(foe - OPP_KIND_COUNT);
    c.seed = seed;
    c.camera = camera;
    c.tyre_mu = mu;
    c.strength = strength;
    c.rock_damp = rock;
    c.spin_dir = spin;
    c.foe_ease = ease;
    if (flat >= 0.0f) c.steer_flat_rpm = flat;
    if (quick) { c.step_s = 1e-4; c.contact_s = 5e-4; }
    open_ = match3d_init(&m, &c, dir);
    if (!open_) return 0;
    memset(last, 0, sizeof last);
    last_spin = 0.0f;
    match3d_step(&m, NULL);         /* so that the driver has had a first look */
    foe_ = foe;
    last_joules = 0.0;
    last_score = score();
    look(obs, priv);
    return 1;
}

/* Hold an action for `looks` hundredths of a second. Returns 0 while running, 1
 * won, 2 lost, 3 void. Reward: how much the score() moved, and 1 for a win. */
int env_step(const float *a, int looks, float scale, float *obs, float *priv, float *reward) {
    const unsigned long ticks = (unsigned long)looks * PILOT_TICKS;
    bool same = a[0] == 0.0f && a[1] == 0.0f && a[2] == 0.0f;
    for (unsigned long i = 0; i < ticks && !m.end; i++) {
        pilot_out_t h = m.pilot.out;
        float ux, uy;
        towards(&ux, &uy);
        h.stick_x += scale * (a[0] * ux - a[1] * uy);
        h.stick_y += scale * (a[0] * uy + a[1] * ux);
        float n = hypotf(h.stick_x, h.stick_y);
        if (n > 1.0f) { h.stick_x /= n; h.stick_y /= n; }
        /* The brake for a share of the time, so that a little more does a little more. But
         * a small push does nothing, or practice noise would keep cutting the motors. */
        float share = (fabsf(a[2]) - BRAKE_REST) / (1.0f - BRAKE_REST);
        if ((float)i < share * (float)ticks) h.brake = a[2] > 0.0f;
        match3d_step(&m, same ? NULL : &h);
        film_frame();
    }
    memcpy(last, a, sizeof last);
    double now = score(), j = (m.hurt_foe - m.hurt_melty) / 150.0;
    *reward = (float)(now - last_score + 0.05 * (j - last_joules));
    last_score = now;
    last_joules = j;
    look(obs, priv);
    if (!m.end) return 0;
    if (m.end == END_VOID) { *reward = 0.0f; return 3; }
    bool won = match3d_won(m.end);
    *reward += won ? 1.0f : -1.0f;
    return won ? 1 : 2;
}

double env_time(void) { return match3d_time(&m); }
double env_dealt(void) { return m.hurt_foe; }
double env_taken(void) { return m.hurt_melty; }
