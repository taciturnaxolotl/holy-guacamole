#include "match3d.h"

#include <math.h>
#include <stdio.h>

#define PILOT_TICKS ((unsigned long)(PILOT_PERIOD_S / TICK_S + 0.5))
#define START_X 0.9
#define LYING_RPM 480.0       /* slower than this for COUNT_OUT_S is counted out */
#define PIN_RPM 1200.0
#define PIN_M 0.20
#define LET_GO_M_S 0.8f
#define UP_RPM 2800.0         /* our weapon is back up to speed */
#define CONTROL_S 2.0         /* what happens this long after a touch is its doing */
#define ARM_UP 1.5            /* rad, a lifting arm */
#define TIPPED_S 0.15         /* s, how soon a driver sees that it is tipped up */
#define OPP_DELAY_S 0.22f     /* the other driver's reaction time */

/* The weapons of foes/<name>.xml. */
static const struct {
    const char *name;
    double full, torque;      /* rad/s, N m */
    bool   stuck_over;        /* cannot drive on its back */
} foes[OPP_KIND_COUNT] = {
    [OPP_RAMMER]  = { "rammer",     0.0, 0.0, false },
    [OPP_VERT]    = { "vertical", 1257.0, 0.08, true },
    [OPP_WEDGE]   = { "wedge",      0.0, 0.0, false },
    [OPP_BAR]     = { "bar",       838.0, 0.08, false },
    [OPP_DRUM]    = { "drum",     1675.0, 0.05, false },
};

const char *match3d_foe_name(opponent_kind_t k) { return foes[k].name; }

/* Robots that exist, driven like the kind they are closest to. docs/opponents.md
 * says which numbers are published and which are not. */
static const struct {
    const char *name;
    opponent_kind_t kind;
    double full, torque;      /* rad/s, N m */
    float  top_speed;         /* m/s, from the motors' free speed on 3S */
    bool   stuck_over;
    bool   reverses;          /* turns its weapon the other way when on its back */
    bool   lifter, all_round; /* see opponent_t */
} robots[ROBOT_COUNT] = {
    [ROBOT_VIPER_WEDGE] = { "viper_wedge", OPP_WEDGE,    0.0, 0.0, 1.57f, .stuck_over = false },
    [ROBOT_VIPER_BAR]   = { "viper_bar",   OPP_BAR,   1152.0, 0.1, 1.57f, .stuck_over = false },
    [ROBOT_VIPER_DRUM]  = { "viper_drum",  OPP_DRUM,  1089.0, 0.1, 1.57f, .stuck_over = true },
    [ROBOT_DDT]         = { "ddt",         OPP_BAR,   1152.0, 0.1, 2.05f, .stuck_over = false },
    [ROBOT_FORKED_VERT] = { "forked_vert", OPP_VERT,  2210.0, 0.08, 3.7f, .reverses = true },
    [ROBOT_VIPER_LIFTER] = { "viper_lifter", OPP_WEDGE,  0.0, 0.0, 1.57f, .lifter = true },
    [ROBOT_HELIX]       = { "helix",       OPP_BAR,    584.0, 0.12, 2.0f, .all_round = true },
    [ROBOT_DOJO]        = { "dojo",        OPP_RAMMER,  0.0, 0.0, 1.0f, .stuck_over = false },
};

const char *match3d_robot_name(robot_t r) { return robots[r].name; }

const char *match3d_end_name(end_t e) {
    static const char *const name[] = { "running", "we broke", "they broke", "we were counted out",
                                        "they were counted out", "we led at time", "they led at time",
                                        "we tapped out", "they tapped out", "void" };
    return name[e];
}

bool match3d_won(end_t e) {
    return e == END_THEY_BROKE || e == END_THEY_STOPPED || e == END_WE_LED ||
           e == END_THEY_TAPPED;
}

void match3d_config_default(match3d_config_t *c) {
    *c = (match3d_config_t){ .opponent = OPP_VERT, .tactic = tactic_count - 1, .strength = 1.0, .foe_ease = 1.0,
                             .tyre_mu = 1.0, .floor = 1.0, .contact_s = 2e-4, .contact_damping = 0.32, .build = build3d_default, .throttle = 0.75,
                             .battery_a = 5.0, .steer_slip_max = 0.2, .steer_flat_rpm = 4000.0,
                             .hold_until = 0.62, .shake = true, .spin_dir = 1.0, .step_s = 4e-5, .speed_cal_error = 0.001, .seed = 1,
                             .tune = brain_tuning_default };
}

double match3d_time(const match3d_t *m) { return (double)m->tick * TICK_S; }

bool match3d_init(match3d_t *m, const match3d_config_t *c, const char *xml_dir) {
    *m = (match3d_t){ .cfg = *c };
    const robot_t r = c->robot;
    if (r == ROBOT_DOJO) m->cfg.practice = true;
    opponent_kind_t kind = r ? robots[r].kind : c->opponent;
    if (!foes[kind].name) {
        fprintf(stderr, "that opponent has no 3D body\n");
        return false;
    }
    char xml[600];
    snprintf(xml, sizeof xml, "%s/%s.xml", xml_dir, r ? robots[r].name : foes[kind].name);
    if (!world3d_init(&m->w, xml, c->tyre_mu * c->floor)) return false;
    world3d_foe_grip(&m->w, c->floor);
    world3d_t *w = &m->w;
    w->m->opt.timestep = c->step_s;
    if (r && c->blade_z != 0.0) world3d_raise_weapon(w, c->blade_z);
    world3d_contacts(w, c->contact_s, c->contact_damping);
    world3d_build(w, &c->build);
    w->cfg.attack_throttle_max = (float)c->throttle;
    w->battery_limit_a = (float)c->battery_a;
    w->cfg.spin_dir = (float)c->spin_dir;
    w->cfg.steer_slip_max = (float)c->steer_slip_max;
    w->cfg.steer_flat_rpm = (float)c->steer_flat_rpm;
    w->cfg.wobble_max = (float)c->wobble_max;
    w->cfg.rock_damp = (float)c->rock_damp;
    w->cfg.hold_below = (float)c->hold_below;
    w->cfg.hold_until = (float)c->hold_until;
    w->cfg.shake = c->shake;
    w->cfg.learn_creep = c->learn_creep;
    w->cfg.follow_tilt = !c->ignore_tilt;
    w->weapon_full = c->foe_ease * (r ? robots[r].full : foes[kind].full);
    for (int k = 0; k < 2; k++) {
        mjtNum *push = w->m->actuator_forcerange + 2 * w->foe_wheel_u[k];
        push[0] *= c->foe_ease;
        push[1] *= c->foe_ease;
    }
    if (w->arm_u >= 0) {
        w->m->actuator_forcerange[2 * w->arm_u] *= c->foe_ease;
        w->m->actuator_forcerange[2 * w->arm_u + 1] *= c->foe_ease;
    }
    w->weapon_torque = c->foe_ease * (r ? robots[r].torque : foes[kind].torque);
    w->weapon_brake = w->weapon_torque;      /* the same motor stops it */
    w->accel_gain = (float)(1.0 + 2.0 * (c->seed % 2 ? -1.0 : 1.0) * c->speed_cal_error);

    world3d_place_foe(w, START_X, 0.0, 3.14159265, 0.0, 0.0);
    w->weapon_target = w->weapon_full;
    world3d_place(w, -START_X, 0.0, 0.0, 6.2831853 * fmod(c->seed * 0.618, 1.0), false);

    driver_t driver;
    if (c->beginner) driver_beginner(&driver);
    else driver_default(&driver);
    driver.camera.on = c->camera;
    pilot_init(&m->pilot, &tactics[c->tactic], &driver, c->seed);
    m->pilot.brain.tune = c->tune;
    m->pilot.brain.cfg.spin_dir = (float)c->spin_dir;
    opponent_init(&m->opp, kind);
    if (r) {
        m->opp.top_speed = robots[r].top_speed;
        m->opp.lifter = robots[r].lifter;
        m->opp.all_round = robots[r].all_round;
    }
    m->since_contact = m->since_blow = 1.0;
    m->last_x = m->melty_mark_x = -START_X;
    m->foe_mark_x = START_X;
    return true;
}

void match3d_free(match3d_t *m) { world3d_free(&m->w); }

static bool stuck_over(const match3d_config_t *c) {
    return c->robot ? robots[c->robot].stuck_over : foes[c->opponent].stuck_over;
}

/* Both drivers look and decide. */
static void drivers(match3d_t *m) {
    world3d_t *w = &m->w;
    const mjtNum *q = w->d->qpos + w->melty_q, *v = w->d->qvel + w->melty_v;
    const mjtNum *f = w->d->qpos + w->foe_q, *u = w->d->qvel + w->foe_v;
    const mjtNum *R = w->d->xmat + 9 * w->foe_body;
    opponent_t *o = &m->opp;
    o->x = (float)f[0];
    o->y = (float)f[1];
    o->vx = (float)u[0];
    o->vy = (float)u[1];
    o->heading = (float)atan2(R[3], R[0]);
    o->omega = (float)(R[6] * u[3] + R[7] * u[4] + R[8] * u[5]);
    o->weapon = w->has_weapon ? (float)fabs(w->d->qvel[w->weapon_v] / w->weapon_full) : 0.0f;

    sight_t s = {
        .x = (float)q[0], .y = (float)q[1], .vx = (float)v[0], .vy = (float)v[1],
        .rpm = (float)world3d_rpm(w),
        .opp_x = o->x, .opp_y = o->y, .opp_vx = o->vx, .opp_vy = o->vy,
        .opp_heading = o->heading,
        .opp_type = o->wedge ? FOE_WEDGE : o->weapon_type == WEAPON_VERTICAL ? FOE_VERTICAL
                  : o->weapon_type == WEAPON_BAR ? FOE_BAR : FOE_PLAIN,
        .opp_weapon_slow = o->weapon < 0.4f,
        .opp_stunned = match3d_time(m) < m->stunned_until || f[2] > 0.05 || world3d_foe_up(w) * world3d_foe_up(w) < 0.5,
        .led_error = w->led_error,
    };
    pilot_step(&m->pilot, &s, (float)1.22);
    const sight_t *late = pilot_delayed(&m->pilot, OPP_DELAY_S);
    opponent_steer(o, late->x, late->y, late->vx, late->vy, late->rpm / RAD_S_TO_RPM, 1.22f,
                   PILOT_PERIOD_S);
    if (f[2] > 0.05) o->turn_fix = 0.0f;       /* in the air */
    bool down = world3d_foe_up(w) < 0.0 && f[2] < 0.08;
    m->foe_down_s = down ? m->foe_down_s + (double)PILOT_PERIOD_S : 0.0;
    /* A spinning weapon is a gyroscope: it can hold the robot up on an edge,
     * where it cannot steer. Drivers brake the weapon to drop flat. */
    double flat = fabs(world3d_foe_up(w));
    m->foe_tilt_s = flat < 0.95 || f[2] > 0.05 ? m->foe_tilt_s + (double)PILOT_PERIOD_S : 0.0;
    if (m->foe_tilt_s > TIPPED_S) m->foe_settling = true;
    else if (flat > 0.97 && f[2] < 0.05) m->foe_settling = false;
    /* On its back its weapon reaches the floor. Blips of it can kick the robot
     * over again, as real drums and vertical spinners do. */
    bool over = stuck_over(&m->cfg) && m->foe_down_s > 0.3;
    bool blip = over && fmod(m->foe_down_s, 1.2) < 0.6;
    bool off = over ? !blip : m->foe_settling;
    if (over) o->weapon = 1.0f;
    bool backwards = m->cfg.robot && robots[m->cfg.robot].reverses && world3d_foe_up(w) < 0.0;
    w->weapon_target = off ? 0.0 : backwards ? -w->weapon_full : w->weapon_full;
    bool lift = opponent_lift(o, late->x, late->y, down, PILOT_PERIOD_S);
    w->arm_target = lift ? ARM_UP : 0.0;
    if (m->cfg.practice) {
        o->cmd_speed = o->cmd_turn = 0.0f;
        w->weapon_target = w->arm_target = 0.0;
    }
    if (match3d_time(m) < m->cfg.head_start_s) {
        m->pilot.out.stick_x = m->pilot.out.stick_y = 0.0f;
        o->cmd_speed = o->cmd_turn = 0.0f;
    }
    if (m->dead || m->end) {
        /* Nobody hits a robot that is being counted out. */
        m->pilot.out.stick_x = m->pilot.out.stick_y = 0.0f;
        o->cmd_speed = o->cmd_turn = 0.0f;
        if (m->dead == 2 || m->end) w->weapon_target = 0.0;
        w->arm_target = 0.0;
    }
    if (match3d_time(m) < m->let_go_until) {
        const mjtNum *q = w->d->qpos + w->melty_q, *f = w->d->qpos + w->foe_q, *R = w->d->xmat + 9 * w->foe_body;
        bool ahead = R[0] * (q[0] - f[0]) + R[3] * (q[1] - f[1]) > 0.0;
        o->cmd_speed = ahead ? -LET_GO_M_S : LET_GO_M_S;
        o->cmd_turn = 0.0f;
    }
    if (match3d_time(m) < m->stunned_until) o->cmd_speed = o->cmd_turn = 0.0f;
    world3d_drive_foe(w, (double)o->cmd_speed, (double)o->cmd_turn);
}

/* A blow below `shrug` only marks a part: it springs back. Past that the rest
 * of the blow bends or cracks it, and `life` of that breaks it. J. The
 * electronics are not here: world3d.c shakes them to bits. `life` is set to
 * bring how many matches end early nearer to real ones: see docs/driving.md. */
static const struct { double shrug, life; } parts[PART_COUNT] = {
    [PART_MOTOR_A] = { 4.0, 45.0 },   [PART_MOTOR_B] = { 4.0, 45.0 },
    [PART_FOE_L] = { 5.0, 75.0 },     [PART_FOE_R] = { 5.0, 75.0 },
    [PART_WEAPON] = { 10.0, 180.0 },
    /* Ours counts from the hardened steel ring; see SHELL. A 1 lb opponent is mostly
     * plastic. */
    [PART_FRAME] = { 12.0, 270.0 },    [PART_FOE_FRAME] = { 8.0, 210.0 },
};

/* J of slicing that finishes our frame, and theirs: a guess that a twentieth of the
 * nylon can go, at 5 mm3 a joule. Ours has 132 cm3; theirs perhaps 60. */
static const double cut_life[2] = { 1300.0, 600.0 };
/* A joule into our bare nylon counts as this many into the ring, which spreads it
 * over six bolts. */
#define SHELL 2.5
/* A part about to break still does this much of its job: a bent motor drags, a
 * bent weapon has to run slower, a torn wheel slips. */
#define MOTOR_WORN 0.5
#define WEAPON_WORN 0.65
#define WHEEL_WORN 0.5

static double left(double wear, double worn) { return 1.0 - (1.0 - worn) * wear; }

/* 0 to 1, unrelated from one match, part or judge to the next. */
static double luck(unsigned seed, int what) {
    uint64_t x = ((uint64_t)seed << 32 | (unsigned)what) + 0x9e3779b97f4a7c15u;
    x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9u;
    x = (x ^ x >> 27) * 0x94d049bb133111ebu;
    return (double)((x ^ x >> 31) >> 11) * 0x1p-53;
}

/* No two parts are equally strong: 0.75 to 1.25 times as given. */
static double strength_of(const match3d_t *m, int part) {
    bool foe = part == PART_FOE_L || part == PART_FOE_R || part == PART_WEAPON ||
               part == PART_FOE_FRAME;
    return m->cfg.strength * (foe ? m->cfg.foe_ease : 1.0) * (0.75 + 0.5 * luck(m->cfg.seed, part));
}

/* Wear from shaking goes as the strength to the power 6.4, like the life itself. Ease
 * stays out of that power, or a tap would finish an opponent at 0.3. */
static void tire(match3d_t *m, int part, double ease, double *used) {
    double strength = strength_of(m, part);
    if (*used > 0.0 && strength > 0.0)
        m->wear[part] = fmin(1.0, m->wear[part] + *used * pow(strength, -FATIGUE) / ease);
    *used = 0.0;
}

/* Blows wear out the part they land on, and every knock shakes the electronics. */
static void wear_parts(match3d_t *m) {
    world3d_t *w = &m->w;
    double frame = w->hurt_melty - w->cut[0] + (SHELL - 1.0) * w->hurt_shell;
    double theirs = w->hurt_foe - w->cut[1];
    double *const hurt[] = { &w->hurt_motor[0], &w->hurt_motor[1], &w->hurt_foe_wheel[0],
                             &w->hurt_foe_wheel[1], &w->hurt_weapon, &frame, &theirs };
    m->since_blow = w->hurt_melty + w->hurt_foe > 1e-3 ? 0.0 : m->since_blow + TICK_S;
    for (int k = PART_MOTOR_A; k <= PART_FOE_FRAME; k++) {
        if (m->since_blow < BLOW_GAP_S) {
            m->blow[k] += *hurt[k];
            continue;
        }
        double strength = strength_of(m, k), past = m->blow[k] - parts[k].shrug * strength;
        if (strength > 0.0 && past > 0.0)
            m->wear[k] = fmin(1.0, m->wear[k] + past / (parts[k].life * strength));
        m->blow[k] = 0.0;
    }
    /* Cutting tears nylon off from the first joule, but the rest still holds. */
    for (int k = 0; k < 2; k++) {
        int part = k ? PART_FOE_FRAME : PART_FRAME;
        double strength = strength_of(m, part);
        if (strength > 0.0)
            m->wear[part] = fmin(1.0, m->wear[part] + w->cut[k] / (cut_life[k] * strength));
        w->cut[k] = 0.0;
    }
    bool arena = w->tired_melty_arena > 0.5 * w->tired_melty;
    double before = m->wear[PART_BOARD];
    tire(m, PART_BOARD, 1.0, &w->tired_melty);
    if (arena) m->board_arena += m->wear[PART_BOARD] - before;
    w->tired_melty_arena = 0.0;
    tire(m, PART_FOE_BOARD, m->cfg.foe_ease, &w->tired_foe);
    for (int k = PART_MOTOR_A; k <= PART_WEAPON; k++) *hurt[k] = 0.0;
    w->hurt_shell = 0.0;
    for (int k = 0; k < 2; k++) {
        w->motor_dead[k] = m->wear[PART_MOTOR_A + k] >= 1.0;
        w->motor_left[k] = left(m->wear[PART_MOTOR_A + k], MOTOR_WORN);
        w->foe_wheel_left[k] = left(m->wear[PART_FOE_L + k], WHEEL_WORN);
        if (!w->foe_wheel_dead[k] && m->wear[PART_FOE_L + k] >= 1.0) world3d_foe_wheel(w, k, false);
    }
    w->weapon_left = left(m->wear[PART_WEAPON], WEAPON_WORN);
    w->weapon_dead = m->wear[PART_WEAPON] >= 1.0;
    if (w->weapon_dead) m->opp.weapon_type = WEAPON_NONE;     /* it rams instead */
}

static void score_hits(match3d_t *m) {
    world3d_t *w = &m->w;
    if (w->hurt_melty > 1e-3 || w->hurt_foe > 1e-3) m->since_contact = 0.0;
    else m->since_contact += TICK_S;
    wear_parts(m);
    m->hit_melty += w->hurt_melty;
    m->hit_foe += w->hurt_foe;
    w->hurt_melty = w->hurt_foe = 0.0;
    if (m->since_contact < HIT3D_GAP_S) return;
    if (m->hit_melty >= BIG_HIT3D_J) {
        m->hurt_melty += m->hit_melty;
        m->hits_melty++;
        m->biggest_melty = fmax(m->biggest_melty, m->hit_melty);
    }
    if (m->hit_foe >= BIG_HIT3D_J) {
        m->hurt_foe += m->hit_foe;
        m->hits_foe++;
        m->biggest_foe = fmax(m->biggest_foe, m->hit_foe);
        m->stunned_until = fmax(m->stunned_until,
                                match3d_time(m) + m->cfg.stun_s_per_j * m->hit_foe);
    }
    m->hit_melty = m->hit_foe = 0.0;
}

/* Back to the starting spots, stopped, each still the way up it was. */
static void part(match3d_t *m) {
    world3d_t *w = &m->w;
    double x = w->d->qpos[w->melty_q] < w->d->qpos[w->foe_q] ? START_X : -START_X;
    if (world3d_foe_up(w) > 0.0) world3d_place_foe(w, x, 0.0, x > 0 ? 3.14159265 : 0.0, 0.0, 0.0);
    w->weapon_target = w->weapon_full;
    world3d_place(w, -x, 0.0, 0.0, 0.0, world3d_up(w) < 0.0);
    m->parted++;
    m->pinned_s = 0.0;
    m->foe_mark_t = match3d_time(m);
    m->melty_mark_t = match3d_time(m);
}

static int split(double share, int points, double swing) {
    int n = (int)floor(share * points + swing + 0.5);
    return n < 0 ? 0 : n > points ? points : n;
}

/* Each judge sees it a little differently. */
static void judge(match3d_t *m) {
    /* Broken parts first, but they see the lesser hits land too. */
    double ours = 0.1 + (m->hurt_melty + m->hit_melty) / 400.0,
           theirs = 0.1 + (m->hurt_foe + m->hit_foe) / 400.0;
    for (int k = 0; k < PART_COUNT; k++)
        *(k <= PART_MOTOR_B || k == PART_FRAME || k == PART_BOARD ? &ours : &theirs) += m->wear[k];
    double damage = theirs / (ours + theirs);
    double chase = (m->chase_us + 1.0) / (m->chase_us + m->chase_them + 2.0);
    double hold = (m->hold_us + 2.0) / (m->hold_us + m->hold_them + 4.0);
    for (int i = 0; i < JUDGES; i++) {
        double swing = luck(m->cfg.seed, PART_COUNT + i) - 0.5;
        m->cards[i] = (card_t){ split(chase, 5, 0.6 * swing), split(hold, 6, -0.8 * swing),
                                split(damage, 6, 0.6 * swing) };
        /* Nobody can attack a full-body spinner without driving into its weapon, so
         * SPARC gives such a robot at least 2 of the 5 for aggression. */
        if (m->cards[i].aggression < 2) m->cards[i].aggression = 2;
        if (m->opp.all_round && m->cards[i].aggression > 3) m->cards[i].aggression = 3;
    }
}

static int judged(const match3d_t *m) {
    int ours = 0;
    for (int i = 0; i < JUDGES; i++)
        ours += m->cards[i].aggression + m->cards[i].control + m->cards[i].damage;
    return ours;
}

/* Counting out, pins and the clock. */
static void referee(match3d_t *m) {
    world3d_t *w = &m->w;
    const mjtNum *q = w->d->qpos + w->melty_q, *f = w->d->qpos + w->foe_q;
    double t = match3d_time(m), rpm = fabs(world3d_rpm(w));
    const mjtNum *v = w->d->qvel + w->melty_v;
    bool driving = w->tricks.phase == CAR_DRIVE && hypot(v[0], v[1]) > 0.2;

    m->melty_slow_s = rpm < LYING_RPM && !driving ? m->melty_slow_s + TICK_S : 0.0;
    /* Spinning on the spot is not moving: it has to travel when told to. */
    if (hypot((double)m->stick_x, (double)m->stick_y) > 0.2) m->melty_wants_s += TICK_S;
    if (hypot(q[0] - m->melty_mark_x, q[1] - m->melty_mark_y) > 0.1) {
        m->melty_mark_x = q[0];
        m->melty_mark_y = q[1];
        m->melty_mark_t = t;
        m->melty_wants_s = 0.0;
    }
    if (fabsf(m->opp.cmd_speed) > 0.2f) m->foe_wants_s += TICK_S;
    if (hypot(f[0] - m->foe_mark_x, f[1] - m->foe_mark_y) > 0.1) {
        m->foe_mark_x = f[0];
        m->foe_mark_y = f[1];
        m->foe_mark_t = t;
        m->foe_wants_s = 0.0;
    }
    /* Shoving each other about is not a pin: a pinned robot goes nowhere. */
    bool pinned = rpm < PIN_RPM && hypot(v[0], v[1]) < 0.3 && hypot(q[0] - f[0], q[1] - f[1]) < PIN_M &&
                  world3d_foe_up(w) > 0.0;
    m->pinned_s = pinned ? m->pinned_s + TICK_S : 0.0;
    if (pinned || t < m->let_go_until) {     /* nobody is counted out while held */
        m->melty_mark_t = m->foe_mark_t = t;
        m->melty_wants_s = m->foe_wants_s = m->melty_slow_s = 0.0;
    }
    if (m->pinned_s > PIN3D_S && m->pinned_s <= PIN3D_S + TICK_S) {
        m->pins++;
        m->let_go_until = t + 2.0;
    }
    if (m->pinned_s > UNSTICK_S) part(m);

    /* Broken frame, dead electronics, or left with nothing to drive with. */
    bool we_broke = m->wear[PART_FRAME] >= 1.0 || m->wear[PART_BOARD] >= 1.0 ||
                    (w->motor_dead[0] && w->motor_dead[1]);
    bool they_broke = m->wear[PART_FOE_FRAME] >= 1.0 || m->wear[PART_FOE_BOARD] >= 1.0 ||
                      (w->foe_wheel_dead[0] && w->foe_wheel_dead[1]);
    const mjWarningStat *bad = w->d->warning;
    if (bad[mjWARN_BADQPOS].number || bad[mjWARN_BADQVEL].number || bad[mjWARN_BADQACC].number)
        m->end = END_VOID;
    else if (we_broke && they_broke) {       /* both are down, so it is up to the judges */
        judge(m);
        m->end = 2 * judged(m) > JUDGES * JUDGE_POINTS ? END_WE_LED : END_THEY_LED;
    } else if (m->dead) {
        double out = t - m->dead_at;
        if (out >= COUNT_OUT_S || t >= MATCH3D_S) m->end = m->dead == 1 ? END_WE_STOPPED : END_THEY_STOPPED;
        else if (out >= m->tap_after) m->end = m->dead == 1 ? END_WE_TAPPED : END_THEY_TAPPED;
    } else if (m->cfg.play_out && (we_broke || they_broke)) {
        m->dead = we_broke ? 1 : 2;
        m->dead_at = t;
        /* A third of drivers sit out the whole count. */
        m->tap_after = 3.0 + 10.5 * fmod(m->cfg.seed * 0.414, 1.0);
    } else if (we_broke) m->end = END_WE_BROKE;
    else if (they_broke) m->end = END_THEY_BROKE;
    else if (m->melty_slow_s > COUNT_OUT_S ||
             (t - m->melty_mark_t > COUNT_OUT_S && m->melty_wants_s > 0.8 * COUNT_OUT_S))
        m->end = END_WE_STOPPED;
    /* Stuck, not waiting: it has been trying to drive. */
    else if (t - m->foe_mark_t > COUNT_OUT_S && m->foe_wants_s > 0.8 * COUNT_OUT_S)
        m->end = END_THEY_STOPPED;
    else if (t >= MATCH3D_S) {
        judge(m);
        m->end = 2 * judged(m) > JUDGES * JUDGE_POINTS ? END_WE_LED : END_THEY_LED;
    }
}

/* What judges look at besides damage, after SPARC's guidelines. */
static void watch(match3d_t *m) {
    const world3d_t *w = &m->w;
    const mjtNum *q = w->d->qpos + w->melty_q, *v = w->d->qvel + w->melty_v;
    const mjtNum *f = w->d->qpos + w->foe_q, *u = w->d->qvel + w->foe_v;
    double dx = f[0] - q[0], dy = f[1] - q[1], far = hypot(dx, dy) + 1e-6;
    double up = world3d_foe_up(w);
    bool us_flying = q[2] > w->wheel_r + 0.02, them_flying = f[2] > w->foe_wheel_r + 0.03;

    /* Aggression is driving at the other one. Being thrown at it is not. */
    bool we_drive = !us_flying && hypot((double)m->stick_x, (double)m->stick_y) > 0.2;
    bool they_drive = !them_flying && fabsf(m->opp.cmd_speed) > 0.2f;
    if (we_drive && (v[0] * dx + v[1] * dy) / far > 0.15) m->chase_us += TICK_S;
    if (they_drive && (u[0] * dx + u[1] * dy) / far < -0.15) m->chase_them += TICK_S;

    /* Control is leaving the other one helpless: thrown, tipped up or stopped. One
     * that drives on its back is not, nor is one that only has to spin up again. */
    double rpm = fabs(world3d_rpm(w)), blade = (double)m->opp.weapon;
    if (m->since_contact == 0.0) {
        if (rpm < 0.6 * UP_RPM) m->slowed_us = true;
        if (blade < 0.5) m->slowed_them = true;
    }
    /* So is getting a weapon back up to speed after a hit. */
    if (m->slowed_us && rpm > UP_RPM) {
        m->hold_us += CONTROL_S;
        m->slowed_us = false;
    }
    if (m->slowed_them && m->opp.weapon_type != WEAPON_NONE && blade > 0.9) {
        m->hold_them += CONTROL_S;
        m->slowed_them = false;
    }
    if (m->since_contact > CONTROL_S) return;
    bool they_are_helpless = them_flying || fabs(up) < 0.7 ||
                     (up < 0.0 && they_drive && hypot(u[0], u[1]) < 0.1);
    bool we_are_helpless = us_flying || (rpm < PIN_RPM && far < 0.3);
    if (they_are_helpless && !we_are_helpless) m->hold_us += TICK_S;
    if (we_are_helpless && !they_are_helpless) m->hold_them += TICK_S;
}

double match3d_count(const match3d_t *m) {
    double t = match3d_time(m);
    if (m->end) return 0.0;
    if (m->dead) return m->dead == 1 ? -(t - m->dead_at) : t - m->dead_at;
    double them = m->foe_wants_s > 0.8 * (t - m->foe_mark_t) ? t - m->foe_mark_t : 0.0;
    double us = m->melty_wants_s > 0.8 * (t - m->melty_mark_t) ? t - m->melty_mark_t : 0.0;
    us = fmax(us, m->melty_slow_s);
    return us > them ? -us : them;
}

static void count_flips(match3d_t *m) {
    double up = world3d_up(&m->w), foe = world3d_foe_up(&m->w);
    if (m->over_melty ? up > 0.7 : up < -0.7) {
        m->over_melty = !m->over_melty;
        m->flips_melty++;
    }
    if (m->over_foe ? foe > 0.7 : foe < -0.7) {
        m->over_foe = !m->over_foe;
        m->flips_foe++;
    }
}

void match3d_step(match3d_t *m, const pilot_out_t *hand) {
    world3d_t *w = &m->w;
    if (m->tick % PILOT_TICKS == 0) {
        drivers(m);
        const mjtNum *q = w->d->qpos + w->melty_q;
        m->path += hypot(q[0] - m->last_x, q[1] - m->last_y);
        m->last_x = q[0];
        m->last_y = q[1];
    }
    const pilot_out_t *in = hand ? hand : &m->pilot.out;
    m->stick_x = in->stick_x;
    m->stick_y = in->stick_y;
    w->motors = !m->end && m->dead != 1;
    w->brake = in->brake;
    world3d_tick(w, in->stick_x, in->stick_y, in->trim);
    m->tick++;
    m->rpm_sum += fabs(world3d_rpm(w));
    m->air_max = fmax(m->air_max, w->d->qpos[w->melty_q + 2] - w->wheel_r);
    if (m->end || m->cfg.practice) return;
    count_flips(m);
    score_hits(m);
    watch(m);
    referee(m);
}
