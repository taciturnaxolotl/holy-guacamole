/*
 * WebAssembly front for match3d.h. It shares memory with MuJoCo's own
 * WebAssembly build, so mjModel and mjData are the real ones. The page supplies
 * the MuJoCo calls that do heavy work; the small ones are here, because crossing
 * into JavaScript for each would cost more than the physics.
 */

#include "match3d.h"
#include "app/rc_command.h"
#include "app/rc_map.h"
#include "safety/arming.h"
#include <string.h>

#define EXPORT(name) __attribute__((export_name(#name))) name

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
int strncmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++)
        if (*a != *b || !*a) return (unsigned char)*a - (unsigned char)*b;
    return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, (size_t)-1); }

/* --- the parts of MuJoCo's interface that world3d.c calls often --- */

void mju_zero(mjtNum *r, int n) { while (n--) *r++ = 0; }
void mju_copy(mjtNum *r, const mjtNum *v, int n) { while (n--) *r++ = *v++; }
void mju_sub3(mjtNum r[3], const mjtNum a[3], const mjtNum b[3]) { for (int i = 0; i < 3; i++) r[i] = a[i] - b[i]; }
void mju_add3(mjtNum r[3], const mjtNum a[3], const mjtNum b[3]) { for (int i = 0; i < 3; i++) r[i] = a[i] + b[i]; }
void mju_scl3(mjtNum r[3], const mjtNum v[3], mjtNum s) { for (int i = 0; i < 3; i++) r[i] = v[i] * s; }
mjtNum mju_norm3(const mjtNum v[3]) { return sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
mjtNum mju_clip(mjtNum x, mjtNum lo, mjtNum hi) { return x < lo ? lo : x > hi ? hi : x; }
mjtNum mju_dot(const mjtNum *a, const mjtNum *b, int n) {
    mjtNum sum = 0;
    while (n--) sum += *a++ * *b++;
    return sum;
}
void mju_addToScl(mjtNum *r, const mjtNum *v, mjtNum s, int n) { while (n--) *r++ += *v++ * s; }
void mju_cross(mjtNum r[3], const mjtNum a[3], const mjtNum b[3]) {
    r[0] = a[1] * b[2] - a[2] * b[1];
    r[1] = a[2] * b[0] - a[0] * b[2];
    r[2] = a[0] * b[1] - a[1] * b[0];
}
void mju_mulQuat(mjtNum r[4], const mjtNum a[4], const mjtNum b[4]) {
    mjtNum q[4] = {
        a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3],
        a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
        a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1],
        a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0],
    };
    mju_copy(r, q, 4);
}

int mj_name2id(const mjModel *m, int type, const char *name) {
    const int *adr;
    int n;
    switch (type) {
        case mjOBJ_JOINT:    adr = m->name_jntadr;      n = (int)m->njnt;    break;
        case mjOBJ_GEOM:     adr = m->name_geomadr;     n = (int)m->ngeom;   break;
        case mjOBJ_SITE:     adr = m->name_siteadr;     n = (int)m->nsite;   break;
        case mjOBJ_ACTUATOR: adr = m->name_actuatoradr; n = (int)m->nu;      break;
        case mjOBJ_SENSOR:   adr = m->name_sensoradr;   n = (int)m->nsensor; break;
        default: return -1;
    }
    for (int i = 0; i < n; i++)
        if (strcmp(m->names + adr[i], name) == 0) return i;
    return -1;
}

/* Elliptic cones only, which arena.xml asks for. */
void mj_contactForce(const mjModel *m, const mjData *d, int id, mjtNum force[6]) {
    (void)m;
    const mjContact *c = d->contact + id;
    mju_zero(force, 6);
    if (c->efc_address >= 0) mju_copy(force, d->efc_force + c->efc_address, c->dim);
}

/* World axes only. */
void mj_objectVelocity(const mjModel *m, const mjData *d, int type, int body, mjtNum v[6], int local) {
    (void)type;
    (void)local;
    mjtNum arm[3], turn[3];
    const mjtNum *c = d->cvel + 6 * body;
    mju_sub3(arm, d->xpos + 3 * body, d->subtree_com + 3 * m->body_rootid[body]);
    mju_cross(turn, c, arm);
    mju_copy(v, c, 3);
    mju_add3(v + 3, c + 3, turn);
}

/* A force and no torque. */
void mj_applyFT(const mjModel *m, mjData *d, const mjtNum force[3], const mjtNum torque[3],
                const mjtNum point[3], int body, mjtNum *qfrc) {
    (void)torque;
    mjtNum arm[3], turn[3];
    mju_sub3(arm, point, d->subtree_com + 3 * m->body_rootid[body]);
    while (body && !m->body_dofnum[body]) body = m->body_parentid[body];
    if (!body) return;
    for (int i = m->body_dofadr[body] + m->body_dofnum[body] - 1; i >= 0; i = m->dof_parentid[i]) {
        const mjtNum *axis = d->cdof + 6 * i;
        mju_cross(turn, axis, arm);
        for (int k = 0; k < 3; k++) qfrc[i] += force[k] * (axis[3 + k] + turn[k]);
    }
}

/* M is kept as L'DL, each row of L ending in its diagonal. */
void mj_solveM(const mjModel *m, mjData *d, mjtNum *x, const mjtNum *y, int n) {
    (void)n;                               /* always 1 here */
    int nv = (int)m->nv;
    mju_copy(x, y, nv);
    for (int i = nv - 1; i >= 0; i--)
        for (int k = m->M_rowadr[i], end = k + m->M_rownnz[i] - 1; k < end; k++)
            x[m->M_colind[k]] -= d->qLD[k] * x[i];
    for (int i = 0; i < nv; i++) x[i] *= d->qLDiagInv[i];
    for (int i = 0; i < nv; i++)
        for (int k = m->M_rowadr[i], end = k + m->M_rownnz[i] - 1; k < end; k++)
            x[i] -= d->qLD[k] * x[m->M_colind[k]];
}

/* Small models keep the Jacobian dense. */
void mj_mulJacVec(const mjModel *m, const mjData *d, mjtNum *r, const mjtNum *v) {
    int nv = (int)m->nv;
    for (int i = 0; i < d->nefc; i++) {
        r[i] = 0;
        for (int k = 0; k < nv; k++) r[i] += d->efc_J[i * nv + k] * v[k];
    }
}

/* --- what the page calls --- */

/* Where this program's data and stack lie, for the page to check. */
extern unsigned char __global_base, __heap_base;
const void *EXPORT(lowest)(void) { return &__global_base; }
const void *EXPORT(highest)(void) { return &__heap_base; }

static match3d_t m;
static bool ready;
static float view[60];

/* Must match FIELDS in game.js. */
static const float *look(void) {
    world3d_t *w = &m.w;
    const mjtNum *q = w->d->qpos + w->melty_q, *f = w->d->qpos + w->foe_q, *v = w->d->qvel + w->melty_v;
    int n = 0;
    for (int i = 0; i < 7; i++) view[n++] = (float)q[i];
    for (int i = 0; i < 7; i++) view[n++] = (float)f[i];
    int swings = w->has_weapon ? w->weapon_q : w->arm_q;
    view[n++] = swings >= 0 ? (float)fmod(w->d->qpos[swings], 6.283185307179586) : 0.0f;
    view[n++] = (float)world3d_rpm(w) * w->cfg.spin_dir;     /* + is counter-clockwise from above */
    view[n++] = w->led_error;
    view[n++] = (float)hypot(v[0], v[1]);
    view[n++] = (float)(m.hurt_melty + (m.hit_melty >= BIG_HIT3D_J ? m.hit_melty : 0.0));
    view[n++] = (float)(m.hurt_foe + (m.hit_foe >= BIG_HIT3D_J ? m.hit_foe : 0.0));
    view[n++] = (float)match3d_time(&m);
    view[n++] = (float)m.end;
    view[n++] = m.pilot.out.stick_x;
    view[n++] = m.pilot.out.stick_y;
    view[n++] = (float)m.pilot.brain.move;
    view[n++] = w->state.no_steer_s > 0.0f || w->state.holding;
    view[n++] = (float)match3d_count(&m);
    view[n++] = (float)m.dead;
    view[n++] = (float)m.biggest_foe;
    view[n++] = (float)m.biggest_melty;
    view[n++] = (float)m.pins;
    for (int i = 0; i < JUDGES; i++) {
        view[n++] = (float)m.cards[i].aggression;
        view[n++] = (float)m.cards[i].control;
        view[n++] = (float)m.cards[i].damage;
    }
    for (int k = 0; k < PART_COUNT; k++) view[n++] = (float)m.wear[k];
    for (int i = 0; i < 2; i++) {          /* where each was struck since the last look */
        for (int k = 0; k < 3; k++) view[n++] = (float)w->hit_at[i][k];
        view[n++] = (float)w->hit_most[i];
        w->hit_most[i] = 0.0;
    }
    view[n++] = (float)w->tricks.phase;
    view[n++] = (float)m.pinned_s;
    view[n++] = (float)m.parted;
    return view;
}

/* The page has loaded this opponent's model for mj_loadXML() to return. `quick`: the
 * coarser steps that docs/driving.md counts wins with, for a slow device. */
int EXPORT(start)(int opponent, int robot, int tactic, double mu, int steer_cut, int hold,
                  int calm, unsigned seed, int quick, int practice) {
    if (ready) match3d_free(&m);
    match3d_config_t c;
    match3d_config_default(&c);
    c.opponent = (opponent_kind_t)opponent;
    c.robot = (robot_t)robot;
    c.tactic = tactic;
    c.tyre_mu = mu;
    c.play_out = true;
    c.practice = practice;
    c.seed = seed;
    c.spin_dir = SPIN_CW;       /* like the real robot, so its ring is as drawn */
    if (quick) {
        c.step_s = 1e-4;
        c.contact_s = 5e-4;
    }
    if (!steer_cut) c.steer_slip_max = 0.0;
    if (hold) c.hold_below = 0.45;
    if (calm) c.wobble_max = 0.2;       /* steering alone rocks it by up to 0.15 */
    c.learn_creep = true;
    ready = match3d_init(&m, &c, "");
    m.w.cfg.tricks = true;
    return ready;
}

/* The dojo's loose things: how many, all we have lost hitting anything and where last,
 * then where each one is, as in qpos. */
const float *EXPORT(props)(void) {
    static float at[5 + 7 * MAX_PROPS];
    const world3d_t *w = &m.w;
    int n = 0;
    at[n++] = (float)w->props;
    at[n++] = (float)w->knocked;
    for (int k = 0; k < 3; k++) at[n++] = (float)w->knocked_at[k];
    for (int i = 0; i < w->props; i++)
        for (int k = 0; k < 7; k++) at[n++] = (float)w->d->qpos[w->prop_q[i] + k];
    return at;
}
/* The dojo's things in `what` (LAY_*) at home, the others out of sight. */
void EXPORT(lay)(int what) { world3d_lay(&m.w, what); }

/* A real radio, read by the robot's own code. Channels run -1 to 1. Calibration
 * and the logs aren't simulated, so SB (ch7) is left out. Returns the arming state,
 * then the mode << 2, attack << 4 and the trick << 5. */
static arming_t arming;
static app_command_t told;
static float told_trim;
int EXPORT(radio)(int link, float c1, float c2, float c4, float c5, float c6, float c8, float c10) {
    const float at[CRSF_NUM_CHANNELS] = { c1, c2, 0.0f, c4, c5, c6, -1.0f, c8, -1.0f, c10 };
    crsf_state_t rc = { .valid = link };
    for (int i = 0; i < CRSF_NUM_CHANNELS; i++)
        rc.channels[i] = (uint16_t)(CRSF_CH_MID + at[i] * (CRSF_CH_MAX - CRSF_CH_MID) + 0.5f);
    rc_command_t in = rc_to_command(&rc, link);
    told = in.cmd;
    told.armed = arming_update(&arming, link, in.arm_low, in.arm_high);
    told_trim = rc_trim_curve(rc_trim_stick(&rc, link));
    return (int)arming.state | (int)told.mode << 2 | told.attack << 4 | (int)told.trick << 5;
}

/* `manual`: 0 the simulated driver, 1 a person, 2 a person with the simulated
 * driver on the trim stick, 3 a person on the radio above, 4 the same with the
 * simulated driver trimming whenever the radio's trim stick is centred. `trick`: trick_t, from a
 * person without a radio only. */
const float *EXPORT(run)(int ticks, int manual, float x, float y, float trim, int trick) {
    if (m.w.waiting) world3d_lay_step(&m.w);
    trick_phase_t p = m.w.tricks.phase;
    /* Nobody can tell which way it thinks it faces while it stands on its rim or stops. */
    bool blind = p >= COIN_ROCK && p <= CAR_CHECK && p != CAR_SLOW && p != CAR_DRIVE;
    bool radio = manual >= 3, helped = manual == 2 || (manual == 4 && told_trim == 0.0f);
    m.w.radio = radio ? &told : NULL;
    m.w.trick = radio ? told.trick : manual ? (trick_t)trick : TRICK_NONE;
    if (radio) {
        x = told.stick_x;
        y = told.stick_y;
        trim = told_trim;
    }
    if (helped && (p == CAR_STOP || p == CAR_DRIVE)) world3d_line_up(&m.w);
    for (int i = 0; i < ticks; i++) {
        pilot_out_t hand = { .stick_x = x, .stick_y = y,
                             .trim = !helped ? trim : blind ? 0.0f : m.pilot.out.trim, .attack = true };
        match3d_step(&m, manual ? &hand : NULL);
    }
    return look();
}
