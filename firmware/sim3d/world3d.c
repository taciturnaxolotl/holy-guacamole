#include "world3d.h"

#include "estimation/heading_ekf.h"
#include "estimation/imu_geom.h"
#include "math/angle.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Drivetrain, as in sim/plant.c. */
#define MOTOR_K (60.0f / (6.2831853f * 1100.0f))   /* V per rad/s, and N m per A */
#define MOTOR_R 0.20f
#define PHASE_LIMIT_A 20.0f
#define BATTERY_LIMIT_A 5.0f
#define ESC_STOPPED_RADS 14.7   /* a motor slower than this has stopped, to its ESC */
#define LIMIT_AVERAGE_S 0.025f
#define LIMIT_GAIN 2.0f                            /* duty per second, per amp over */
#define ESC_TAU_S 0.001f
#define BATTERY_V 12.9f
#define BATTERY_R 0.08f
#define TYRE_STIFFNESS 25.0                         /* per unit slip */
#define SLIP_SPEED_FLOOR 0.5                        /* m/s */
#define TREAD_K 40e3                                /* N/m each: 2.5 mm of 40A rubber, roughly */
#define TREAD_C 14.0                                /* N s/m: loses about a seventh, as soft urethane does */
#define TREAD_POINTS 8
#define WHEEL_R 0.021
#define WHEEL_OFFSET 0.05745

#define DRIFT_PHASE 0.7f                          /* sends it where the stick points, here */

#define MAX_ROWS 800                                /* njmax in arena.xml */
#define ARM_RAD_S 6.5                               /* the lifter's servo: 0.16 s per 60 degrees */
#define FAR_M 0.24                                  /* apart: nothing hard can touch */
#define FAR_STEPS 5                                 /* bigger steps then */

/* Electronics. Joints fail by fatigue: life goes as the size of a swing to the
 * power FATIGUE (Steinberg). docs/driving.md, "Damage by part", works the speeds out. */
#define BOARD_DAMPING 0.05
#define SWING_STEP_S 4e-5
static const struct { double at[3], hz[3], breaks[3]; } boards[BOARDS] = {
    /* Held at its two ends, so it bends easily up and down but not sideways. */
    [BOARD_MAIN] = { { 0.0, 0.013, 0.0 }, { 1500, 1500, 550 }, { 22.0, 22.0, 7.2 } },
    /* Small, standing on edge against the bay wall. */
    [BOARD_ESC]  = { { 0.0, -0.040, 0.0 }, { 1500, 1500, 1500 }, { 22.0, 22.0, 22.0 } },
    /* Small boards wrapped in tape or foam. */
    [BOARD_FOE]  = { { -0.02, 0.0, 0.0 }, { 250, 250, 250 }, { 22.0, 22.0, 22.0 } },
};

/* Yield strength, MPa, of shapes whose model gives none. The softer side of a hit
 * crushes further under the same force, so it takes more of the energy. */
#define NYLON 50.0
#define CUT_PA 40e6           /* pushing a steel edge through nylon: see docs/driving.md */
#define CUT_CELL_M 0.002      /* an edge is felt at points this far apart, and removes cubes this big */
#define CUT_WIDE 88           /* cubes across a robot */
#define CUT_HIGH 28           /* and up it */
#define CUT_SLOW_M_S 2.0      /* the push fades below this, or it would shake */
#define MAX_JOINTS 64
#define SLOW_RPM 150.0
#define FRAME_STEPS 5         /* arena.xml draws our frame as this many cylinders in a row */
#define MOUNTS 400.0          /* and whatever it is made of, what holds it gives this much */

/* How much of each cube of nylon has been cut away, 255 = all of it, for us and them. */
static unsigned char gone[2][CUT_HIGH][CUT_WIDE][CUT_WIDE];

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static int joint(const mjModel *m, const char *name) {
    return mj_name2id(m, mjOBJ_JOINT, name);
}

/* Whether anything can touch the walls and roof. */
static void set_walls(mjModel *m, int solid) {
    static const char *const wall[] = { "wall_e", "wall_w", "wall_n", "wall_s", "roof" };
    for (int i = 0; i < 5; i++) {
        int g = mj_name2id(m, mjOBJ_GEOM, wall[i]);
        m->geom_contype[g] = solid;
        m->geom_conaffinity[g] = solid ? 13 : 0;     /* see arena.xml */
    }
}

static const char *const foot[] = { "foot_n", "foot_s" };

static void set_feet(mjModel *m, bool on) {
    for (int k = 0; k < 2; k++) {
        int g = mj_name2id(m, mjOBJ_GEOM, foot[k]);
        m->geom_contype[g] = m->geom_conaffinity[g] = on;
    }
}

bool world3d_init(world3d_t *w, const char *xml, double tyre_mu) {
    char err[500] = "";
    *w = (world3d_t){0};
    w->m = mj_loadXML(xml, NULL, err, sizeof err);
    if (!w->m) {
        fprintf(stderr, "%s\n", err);
        return false;
    }
    mjModel *m = w->m;
    static const char *const site[] = { "imu_a", "imu_b", "imu_c" };
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        int id = mj_name2id(m, mjOBJ_SITE, site[i]);
        mjtNum *pos = m->site_pos + 3 * id;
        m->site_sameframe[id] = mjSAMEFRAME_NONE;    /* or the new place is ignored */
        pos[0] = (mjtNum)(imu_geom[i].radius_m * cosf(imu_geom[i].angle_rad));
        pos[1] = (mjtNum)(imu_geom[i].radius_m * sinf(imu_geom[i].angle_rad));
    }
    w->tyre_mu = tyre_mu;
    w->tread_k = TREAD_K;
    w->tread_c = TREAD_C;
    w->tyre_geom[0] = mj_name2id(m, mjOBJ_GEOM, "tyre_a");
    w->tyre_geom[1] = mj_name2id(m, mjOBJ_GEOM, "tyre_b");
    w->floor_geom = mj_name2id(m, mjOBJ_GEOM, "floor");
    w->frame_geom = mj_name2id(m, mjOBJ_GEOM, "frame");
    static const char *const motor[] = { "motor_a", "motor_b" }, *const side[] = { "foe_l", "foe_r" };
    for (int i = 0; i < 2; i++) {
        w->motor_u[i] = mj_name2id(m, mjOBJ_ACTUATOR, motor[i]);
        w->foe_wheel_u[i] = mj_name2id(m, mjOBJ_ACTUATOR, side[i]);
    }
    w->weapon_u = mj_name2id(m, mjOBJ_ACTUATOR, "weapon");
    w->arm_u = mj_name2id(m, mjOBJ_ACTUATOR, "foe_arm");
    static const char *const acc[] = { "acc_a", "acc_b", "acc_c" };
    for (int i = 0; i < IMU_COUNT_GEOM; i++)
        w->acc_s[i] = m->sensor_adr[mj_name2id(m, mjOBJ_SENSOR, acc[i])];
    w->gyro_s = m->sensor_adr[mj_name2id(m, mjOBJ_SENSOR, "gyro")];
    w->d = mj_makeData(m);
    int j = joint(m, "melty"), f = joint(m, "foe"), k = joint(m, "weapon");
    w->melty_body = m->jnt_bodyid[j];
    w->foe_body = m->jnt_bodyid[f];
    w->melty_q = m->jnt_qposadr[j];
    w->melty_v = m->jnt_dofadr[j];
    w->foe_q = m->jnt_qposadr[f];
    w->foe_v = m->jnt_dofadr[f];
    for (int i = 0; i < m->njnt && w->props < MAX_PROPS; i++) {
        if (i == j || i == f || m->jnt_type[i] != mjJNT_FREE) continue;
        w->prop_q[w->props] = m->jnt_qposadr[i];
        w->prop_v[w->props++] = m->jnt_dofadr[i];
    }
    w->has_weapon = k >= 0;
    if (w->has_weapon) {
        w->weapon_q = m->jnt_qposadr[k];
        w->weapon_v = m->jnt_dofadr[k];
    }
    w->weapon_full = 1257.0;         /* 12,000 rpm, reached in about 0.5 s */
    w->weapon_torque = 0.08;
    w->weapon_brake = 0.03;
    w->accel_gain = 1.0f;
    w->battery_limit_a = BATTERY_LIMIT_A;
    w->phase_limit_a = PHASE_LIMIT_A;
    w->motor_k = MOTOR_K;
    w->motor_r = MOTOR_R;
    w->wheel_r = WHEEL_R;
    w->wheel_out = WHEEL_OFFSET;
    w->wheel_v[0] = m->jnt_dofadr[joint(m, "wheel_a")];
    w->wheel_v[1] = m->jnt_dofadr[joint(m, "wheel_b")];

    w->foe_wheel_v[0] = m->jnt_dofadr[joint(m, "foe_wl")];
    w->foe_wheel_v[1] = m->jnt_dofadr[joint(m, "foe_wr")];
    int left = m->jnt_bodyid[joint(m, "foe_wl")];
    w->foe_wheel_r = m->geom_size[3 * m->body_geomadr[left]];
    w->foe_track = 2.0 * m->body_pos[3 * left + 1];
    int arm = joint(m, "foe_arm"), sweep = mj_name2id(m, mjOBJ_GEOM, "weapon_sweep");
    w->arm_q = arm >= 0 ? m->jnt_qposadr[arm] : -1;
    if (sweep >= 0) {
        const mjtNum *at = m->body_pos + 3 * m->geom_bodyid[sweep];
        w->foe_reach = hypot(at[0], at[1]) + m->geom_size[3 * sweep];
    }
    m->opt.enableflags |= mjENBL_ENERGY;
    if (m->ngeom > MAX_GEOMS || m->nv > MAX_JOINTS) {
        fprintf(stderr, "more than %d shapes or %d joints\n", MAX_GEOMS, MAX_JOINTS);
        world3d_free(w);
        return false;
    }
    for (int g = 0; g < m->ngeom; g++) {
        double yield = m->nuser_geom ? m->geom_user[g * m->nuser_geom] : 0.0;
        w->give[g] = 1.0 / (yield > 0.0 ? yield : NYLON) + 1.0 / MOUNTS;
        int them = m->body_rootid[m->geom_bodyid[g]] == w->foe_body, bits = m->geom_conaffinity[g];
        if (m->geom_bodyid[g] == 0) continue;
        if (m->geom_type[g] == mjGEOM_BOX && m->geom_contype[g] == (them ? 2 : 8) && w->teeth[them] < 2)
            w->tooth[them][w->teeth[them]++] = g;
        /* Nylon is what leaves out the other's teeth. */
        if ((m->geom_type[g] == mjGEOM_BOX || m->geom_type[g] == mjGEOM_CYLINDER) &&
            m->geom_contype[g] == 1 && !(bits & (them ? 8 : 2)) && yield <= 0.0 &&
            m->geom_bodyid[g] == (them ? w->foe_body : w->melty_body))
            w->nylon[them][w->nylons[them]++] = g;
    }

    set_feet(m, false);
    app_config_default(&w->cfg);
    w->cfg.drift_phase = DRIFT_PHASE;
    w->cfg.slip_margin = 0.18f;
    world3d_reset(w);
    return true;
}

void world3d_contacts(world3d_t *w, double time_s, double damping) {
    mjModel *m = w->m;
    for (int g = 0; g < m->ngeom; g++) {
        mjtNum *ref = m->geom_solref + mjNREF * g;
        if (ref[0] > 1e-3) continue;             /* tyres stay as they are */
        ref[0] = time_s;
        ref[1] = damping;
    }
}

#define RING_KG 0.126

const build3d_t build3d_default = { .wheel_inertia = 1, .wheel_r = 1, .wheel_out = 1, .kv = 1,
                                    .motor_size = 1, .rim = 1, .tilt = 1, .size = 1,
                                    .tooth = 1, .tread = 1 };

void world3d_build(world3d_t *w, const build3d_t *b) {
    mjModel *m = w->m;
    set_feet(m, true);              /* or MuJoCo will not take the new numbers */
    double out = b->wheel_out * b->size;
    w->wheel_r *= b->wheel_r;
    w->wheel_out *= out;
    w->motor_k /= (float)b->kv;
    w->motor_r /= (float)(b->kv * b->kv * b->motor_size);
    /* The firmware's own idea of the gearing and of the spin at full throttle. */
    double gearing = out / b->wheel_r;
    w->cfg.wheel_per_body *= (float)gearing;
    w->cfg.omega_free *= (float)(b->kv / gearing);

    mjtNum *I = m->body_inertia + 3 * w->melty_body;
    I[0] *= b->tilt * b->size * b->size;
    I[1] *= b->tilt * b->size * b->size;
    I[2] *= b->rim * b->size * b->size;
    for (int k = 0; k < 2; k++) {
        int g = w->tyre_geom[k], body = m->geom_bodyid[g];
        m->body_inertia[3 * body] *= b->wheel_inertia;
        m->geom_size[3 * g] *= b->wheel_r;
        m->geom_rbound[g] *= b->wheel_r;
        m->body_pos[3 * body] *= out;
    }
    w->tread_k *= b->tread;
    w->tread_c *= sqrt(b->tread);
    int frame = mj_name2id(m, mjOBJ_GEOM, "frame"), ring = mj_name2id(m, mjOBJ_GEOM, "ring");
    for (int k = 0; k < FRAME_STEPS; k++) {
        m->geom_size[3 * (frame + k)] *= b->size;
        m->geom_rbound[frame + k] *= b->size;
    }
    m->geom_size[3 * ring] *= b->size;
    m->geom_rbound[ring] *= b->size;
    static const char *const tooth[] = { "tooth_n", "tooth_s" };
    for (int k = 0; k < 2; k++) {
        int g = mj_name2id(m, mjOBJ_GEOM, tooth[k]);
        double tip = 0.078 * b->size + 0.012 * b->tooth, root = 0.074 * b->size;
        m->geom_pos[3 * g + 1] = (k ? -0.5 : 0.5) * (tip + root);
        m->geom_size[3 * g + 1] = 0.5 * (tip - root);
        m->geom_rbound[g] = mju_norm3(m->geom_size + 3 * g);
        m->geom_pos[3 * g + 2] = b->ring_z;
    }
    /* A ring off the middle moves the balance point with it, and makes tipping slower. */
    m->geom_pos[3 * ring + 2] = b->ring_z;
    m->body_ipos[3 * w->melty_body + 2] += RING_KG / m->body_mass[w->melty_body] * b->ring_z;
    for (int k = 0; k < 2; k++)
        I[k] += RING_KG * (1.0 - RING_KG / m->body_mass[w->melty_body]) * b->ring_z * b->ring_z;
    for (int k = 0; k < 2; k++) {
        int g = mj_name2id(m, mjOBJ_GEOM, foot[k]);
        m->geom_pos[3 * g + 1] *= b->size;
        m->geom_pos[3 * g + 2] = 0.0055 - w->wheel_r;
    }
    mj_setConst(m, w->d);
    set_feet(m, b->feet);
    world3d_reset(w);
}

void world3d_raise_weapon(world3d_t *w, double z) {
    if (!w->has_weapon) return;
    w->m->body_pos[3 * w->m->dof_bodyid[w->weapon_v] + 2] += z;
    mj_setConst(w->m, w->d);
    world3d_reset(w);
}

void world3d_foe_grip(world3d_t *w, double scale) {
    for (int k = 0; k < 2; k++) {
        int body = w->m->dof_bodyid[w->foe_wheel_v[k]], g = w->m->body_geomadr[body];
        for (int n = w->m->body_geomnum[body]; n > 0; g++, n--) w->m->geom_friction[3 * g] *= scale;
    }
}

void world3d_foe_wheel(world3d_t *w, int k, bool on) {
    int body = w->m->dof_bodyid[w->foe_wheel_v[k]];
    w->foe_wheel_dead[k] = !on;
    for (int g = w->m->body_geomadr[body], n = w->m->body_geomnum[body]; n > 0; g++, n--)
        {
            w->m->geom_contype[g] = on;
            w->m->geom_conaffinity[g] = on ? 9 : 0;     /* see arena.xml */
        }
}

void world3d_reset(world3d_t *w) {
    mj_resetData(w->m, w->d);
    memset(gone, 0, sizeof gone);
    set_walls(w->m, 1);
    w->state = (app_state_t){0};
    w->tricks = (tricks_t){ .rest_z = 9.81f, .learned_s = SIDE_LEARN_S };
    w->accel_z = 9.81f;
    w->trick = TRICK_NONE;
    w->told[0] = w->told[1] = 0;
    w->way[0] = w->way[1] = 1.0f;
    w->est = (heading_estimate_t){0};
    for (int i = 0; i < 2; i++) {
        w->duty[i] = w->amps[i] = 0.0f;
        w->ceil[i] = 1.0f;
    }
    w->volts = BATTERY_V;
    w->led_error = w->shown_prev = 0.0f;
    w->power = w->motors = true;
    w->hurt_melty = w->hurt_foe = w->lost_wall = w->lost_floor = w->hurt_weapon = 0.0;
    w->cut[0] = w->cut[1] = w->hurt_shell = w->tired_melty = w->tired_foe = w->tired_melty_arena = 0.0;
    w->hit_most[0] = w->hit_most[1] = 0.0;
    w->knocked = 0.0;
    w->since_foe = 1.0;
    w->weapon_dead = false;
    w->weapon_left = 1.0;
    for (int k = 0; k < BOARDS; k++) {
        board_t *b = &w->board[k];
        *b = (board_t){ .body = k == BOARD_FOE ? w->foe_body : w->melty_body,
                        .v = k == BOARD_FOE ? w->foe_v : w->melty_v };
        for (int i = 0; i < 3; i++) {
            b->at[i] = boards[k].at[i];
            b->rate[i] = 6.283185307 * boards[k].hz[i];
            b->breaks[i] = boards[k].breaks[i];
        }
    }
    for (int k = 0; k < 2; k++) {
        w->hurt_motor[k] = w->hurt_foe_wheel[k] = 0.0;
        w->motor_dead[k] = false;
        w->motor_left[k] = w->foe_wheel_left[k] = 1.0;
    }
    for (int k = 0; k < 2; k++) world3d_foe_wheel(w, k, true);
    world3d_drive_foe(w, 0.0, 0.0);
    w->never_flips = false;
}

void world3d_open_floor(world3d_t *w) {
    set_walls(w->m, 0);
    world3d_place_foe(w, 50.0, 50.0, 0.0, 0.0, 0.0);
}

void world3d_free(world3d_t *w) {
    mj_deleteData(w->d);
    mj_deleteModel(w->m);
}

void world3d_place(world3d_t *w, double x, double y, double rpm, double heading,
                   bool inverted) {
    mjtNum *q = w->d->qpos + w->melty_q, *v = w->d->qvel + w->melty_v;
    double spin = w->cfg.spin_dir * rpm / 9.549297, c = cos(0.5 * heading), s = sin(0.5 * heading);
    q[0] = x;  q[1] = y;  q[2] = w->wheel_r + 0.0001;
    /* Turned over about its wheel axle first. */
    q[3] = inverted ? 0 : c;  q[4] = inverted ? c : 0;
    q[5] = inverted ? s : 0;  q[6] = inverted ? 0 : s;
    mju_zero(v, 6);
    /* The angular part is in the body's own frame. */
    v[5] = inverted ? -spin : spin;
    w->d->qvel[w->wheel_v[0]] = w->d->qvel[w->wheel_v[1]] = spin * w->wheel_out / w->wheel_r;
    ekf_init(&w->ekf, (float)v[5]);
    attitude_init(&w->attitude, inverted);
    w->board[BOARD_MAIN].ready = w->board[BOARD_ESC].ready = false;   /* moving it is no knock */
    mj_forward(w->m, w->d);
}

void world3d_turn_over(world3d_t *w) {
    mjtNum *q = w->d->qpos + w->melty_q, *v = w->d->qvel + w->melty_v;
    /* Half a turn about the wheel axle; the angular part of v is in the body's
     * own frame. */
    mjtNum half[4] = { 0, 1, 0, 0 }, now[4];
    mju_copy(now, q + 3, 4);
    mju_mulQuat(q + 3, now, half);
    v[4] = -v[4];
    v[5] = -v[5];
    w->board[BOARD_MAIN].ready = w->board[BOARD_ESC].ready = false;
    mj_forward(w->m, w->d);
}

void world3d_place_foe(world3d_t *w, double x, double y, double heading, double share,
                       double speed) {
    mjtNum *q = w->d->qpos + w->foe_q, *v = w->d->qvel + w->foe_v;
    q[0] = x;  q[1] = y;  q[2] = w->foe_wheel_r + 0.0001;
    q[3] = cos(0.5 * heading);  q[4] = q[5] = 0;  q[6] = sin(0.5 * heading);
    mju_zero(v, 6);
    w->board[BOARD_FOE].ready = false;
    v[0] = speed * cos(heading);
    v[1] = speed * sin(heading);
    w->d->qvel[w->foe_wheel_v[0]] = w->d->qvel[w->foe_wheel_v[1]] = speed / w->foe_wheel_r;
    w->weapon_target = share * w->weapon_full;
    if (w->has_weapon) w->d->qvel[w->weapon_v] = w->weapon_target;
    mj_forward(w->m, w->d);
}

/* Which tyre is on the floor in this contact, or -1. */
static int tyre_on_floor(const world3d_t *w, const mjContact *c) {
    for (int k = 0; k < 2; k++)
        for (int side = 0; side < 2; side++)
            if (c->geom[side] == w->floor_geom && c->geom[1 - side] == w->tyre_geom[k])
                return k;
    return -1;
}

bool world3d_pressed(const world3d_t *w) {
    for (int i = 0; i < w->d->ncon; i++)
        if (tyre_on_floor(w, w->d->contact + i) < 0 && w->d->contact[i].dist < 0.0) return true;
    return false;
}

double world3d_up(const world3d_t *w) {
    return w->d->xmat[9 * w->melty_body + 8];
}

double world3d_foe_up(const world3d_t *w) {
    return w->d->xmat[9 * w->foe_body + 8];
}

void world3d_drive_foe(world3d_t *w, double speed, double turn) {
    /* On its back the wheels push the other way and have changed sides. */
    double ahead = world3d_foe_up(w) < 0.0 ? -speed : speed, across = 0.5 * w->foe_track * turn;
    for (int k = 0; k < 2; k++) {
        double v = (ahead + (k ? across : -across)) / w->foe_wheel_r;
        /* A dead motor turns freely: ask for the speed it already has. */
        w->d->ctrl[w->foe_wheel_u[k]] =
            w->foe_wheel_dead[k] ? w->d->qvel[w->foe_wheel_v[k]] : v * w->foe_wheel_left[k];
    }
}

double world3d_rpm(const world3d_t *w) {
    const mjtNum *R = w->d->xmat + 9 * w->melty_body, *v = w->d->qvel + w->melty_v + 3;
    return (R[6] * v[0] + R[7] * v[1] + R[8] * v[2]) * 9.549297 * w->cfg.spin_dir;
}

/* What the IMUs report over the tick, in the filter's terms: radial positive
 * towards the spin centre, tangential counter-clockwise. */
static void measure(const mjtNum acc[IMU_COUNT_GEOM][3], double gyro, float gain, mat_t *z) {
    static const int radial[] = { MEAS_A_RADIAL, MEAS_B_RADIAL, MEAS_C_RADIAL };
    static const int tangential[] = { MEAS_A_TANGENTIAL, MEAS_B_TANGENTIAL,
                                      MEAS_C_TANGENTIAL };
    mat_zero(z, MEAS_DIM, 1);
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        float c = cosf(imu_geom[i].angle_rad), s = sinf(imu_geom[i].angle_rad);
        float ax = gain * (float)acc[i][0], ay = gain * (float)acc[i][1];
        float rail = i == 0 ? LSM6_FULL_SCALE_MS2 : H3LIS_FULL_SCALE_MS2;
        mat_set(z, radial[i], 0, clampf(-(ax * c + ay * s), -rail, rail));
        mat_set(z, tangential[i], 0, clampf(ay * c - ax * s, -rail, rail));
    }
    mat_set(z, MEAS_A_GYRO, 0,
            clampf((float)gyro, -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS));
}

/* As AM32 does: a command counts once it has come 6 times in a row, and only while
 * the motor is stopped. */
static void hear(world3d_t *w, int i, uint8_t command) {
    bool turning = fabs(w->d->qvel[w->wheel_v[i]]) > ESC_STOPPED_RADS;
    if (!command || turning) w->told[i] = 0;
    else if (++w->told[i] >= 6) w->way[i] = command == ESC_CMD_REVERSED ? -1.0f : 1.0f;
}

static void drive_motors(world3d_t *w, const app_motors_t *u, float dt) {
    float want[2] = { u->throttle_a, u->throttle_b }, total = 0.0f;
    for (int i = 0; i < 2; i++) {
        float dir = w->cfg.spin_dir * w->way[i];
        float duty = want[i] < w->ceil[i] ? want[i] : w->ceil[i];
        w->duty[i] += (duty - w->duty[i]) * dt / (ESC_TAU_S + dt);
        float amps = 0.0f;
        if (w->duty[i] >= 0.001f && !w->motor_dead[i]) {
            amps = (w->duty[i] * w->volts - w->motor_k * dir * (float)w->d->qvel[w->wheel_v[i]]) / w->motor_r;
            amps = clampf(amps, -w->phase_limit_a, w->phase_limit_a);
        }
        w->d->ctrl[w->motor_u[i]] =
            dir * w->motor_k * amps * (amps > 0.0f ? (float)w->motor_left[i] : 1.0f);
        float from_battery = amps * w->duty[i];
        total += from_battery;
        w->amps[i] += (from_battery - w->amps[i]) * dt / LIMIT_AVERAGE_S;
        w->ceil[i] = clampf(w->ceil[i] + LIMIT_GAIN * (w->battery_limit_a - w->amps[i]) * dt,
                            0.05f, 1.0f);
    }
    w->volts = BATTERY_V - total * BATTERY_R;
}

/* The tyres on the floor. The tread is a spring, squashed a little by the robot's
 * weight, so it stays down while steering rocks the robot. A contact solver only
 * holds things apart, which let the tyres skip: they carried nothing two thirds of
 * the time. It is felt at points across the width, as the outer edge has further to
 * go when the robot turns on the spot.
 * A rolling tyre creeps: its grip grows with slip and levels off at mu times the
 * load. Plain sliding friction would drag the robot to a near halt, because its
 * wheels are pulled sideways twice a turn. Same law as sim/plant.c. */
static void tyres(world3d_t *w) {
    const mjModel *m = w->m;
    mjData *d = w->d;
    /* A force held through a long RK4 step lags by half of it, which would feed
     * the bounce. The other integrator does not mind. */
    double ahead = m->opt.integrator == mjINT_RK4 ? 0.5 * m->opt.timestep : 0.0;
    mju_zero(d->qfrc_applied, m->nv);
    for (int k = 0; k < 2; k++) {
        int g = w->tyre_geom[k], body = m->geom_bodyid[g];
        const mjtNum *R = d->geom_xmat + 9 * g, *hub = d->geom_xpos + 3 * g;
        double r = m->geom_size[3 * g], half = m->geom_size[3 * g + 1];
        mjtNum axle[3] = { R[2], R[5], R[8] }, down[3], v[6];
        for (int i = 0; i < 3; i++) down[i] = axle[2] * axle[i] - (i == 2);
        double flat = mju_norm3(down);
        if (flat < 1e-6 || hub[2] > r + half) continue;        /* lying on its side, or up */
        mj_objectVelocity(m, d, mjOBJ_XBODY, body, v, 0);
        for (int i = 0; i < TREAD_POINTS; i++) {
            double across = half * ((2 * i + 1.0) / TREAD_POINTS - 1.0);
            mjtNum arm[3], turn[3], slip[3], force[3], at[3];
            for (int n = 0; n < 3; n++) arm[n] = across * axle[n] + r / flat * down[n];
            mju_add3(at, hub, arm);
            mju_cross(turn, v, arm);             /* the rim's speed about the hub */
            mju_add3(slip, v + 3, turn);
            double sinking = -slip[2], deep = -at[2] + ahead * sinking;
            if (at[2] >= 0.0) continue;
            double press = (w->tread_k * deep + w->tread_c * sinking) / TREAD_POINTS;
            if (press <= 0.0) continue;          /* rubber does not pull */
            slip[2] = 0.0;
            double s = mju_norm3(slip);
            double roll = fmax(fmax(hypot(turn[0], turn[1]), hypot(v[3], v[4])), SLIP_SPEED_FLOOR);
            double q = TYRE_STIFFNESS / roll;
            mju_scl3(force, slip, -w->tyre_mu * press * q / sqrt(1.0 + q * q * s * s));
            force[2] = press;
            at[2] = 0.0;
            mj_applyFT(m, d, force, NULL, at, body, d->qfrc_applied);
        }
    }
}

/* Where a point is, seen from a body. */
static void in_body(const mjData *d, int body, const mjtNum *point, mjtNum *out) {
    const mjtNum *R = d->xmat + 9 * body;
    mjtNum from[3];
    mju_sub3(from, point, d->xpos + 3 * body);
    for (int k = 0; k < 3; k++) out[k] = R[k] * from[0] + R[3 + k] * from[1] + R[6 + k] * from[2];
}

/* A hit between the robots took `lost` J at a point, `ours` of it from us. */
static void tally(world3d_t *w, const mjtNum *point, double lost, double ours) {
    w->knocked += lost;
    mju_copy(w->knocked_at, point, 3);
    w->since_foe = 0.0;
    w->hurt_melty += ours * lost;
    w->hurt_foe += (1.0 - ours) * lost;
    for (int k = 0; k < 2; k++) {
        double took = (k ? 1.0 - ours : ours) * lost;
        if (took <= w->hit_most[k]) continue;
        w->hit_most[k] = took;
        in_body(w->d, k ? w->foe_body : w->melty_body, point, w->hit_at[k]);
    }
}

/* And which parts felt it, if it did not just slice in. `on_us` and `on_foe` are
 * the shapes that met. */
static void share_out(world3d_t *w, int on_us, int on_foe, const mjtNum *point, double lost, double ours) {
    const mjModel *m = w->m;
    const mjData *d = w->d;
    int struck_us = m->geom_bodyid[on_us], struck = m->geom_bodyid[on_foe];
    tally(w, point, lost, ours);
    if (on_us >= w->frame_geom && on_us < w->frame_geom + FRAME_STEPS) w->hurt_shell += ours * lost;

    /* A hit near one end of the axle shakes the motor there, and one on the
     * wheel goes straight into it. */
    mjtNum at[3];
    in_body(d, w->melty_body, point, at);
    double along = at[0] / (hypot(at[0], at[1]) + 1e-9);
    if (fabs(along) > 0.7)
        w->hurt_motor[along > 0.0] += (struck_us == w->melty_body ? 0.5 : 1.0) * ours * lost;
    /* Theirs: a wheel if that is what was struck, and the weapon takes
     * what lands on it and half of what lands on the arms that hold it. */
    int dof = m->body_dofadr[struck];
    in_body(d, w->foe_body, point, at);
    if (dof == w->foe_wheel_v[0] || dof == w->foe_wheel_v[1])
        w->hurt_foe_wheel[dof == w->foe_wheel_v[1]] += (1.0 - ours) * lost;
    else if (w->has_weapon && struck == m->dof_bodyid[w->weapon_v]) w->hurt_weapon += (1.0 - ours) * lost;
    else if (w->has_weapon && at[0] > 0.02) w->hurt_weapon += 0.5 * (1.0 - ours) * lost;
}

/* Energy lost where the robots touch. Both feel the same force, so each takes a
 * share by how easily what was struck gives way, whoever was moving. */
static void count_damage(world3d_t *w) {
    const mjModel *m = w->m;
    const mjData *d = w->d;
    static mjtNum after[MAX_ROWS];
    bool ready = false;
    for (int i = 0; i < d->ncon; i++) {
        const mjContact *c = d->contact + i;
        int b[2] = { m->geom_bodyid[c->geom[0]], m->geom_bodyid[c->geom[1]] };
        int root[2] = { m->body_rootid[b[0]], m->body_rootid[b[1]] };
        int us = root[0] == w->melty_body ? 0 : root[1] == w->melty_body ? 1 : -1;
        if (us < 0 || d->nefc > MAX_ROWS) continue;
        /* Of what our wheels touch, only a low blade can hurt them. */
        bool weapon = w->has_weapon && b[1 - us] == m->dof_bodyid[w->weapon_v];
        if (b[us] != w->melty_body && !weapon) continue;
        if (!ready) mj_mulJacVec(m, d, after, d->qvel);
        ready = true;
        /* Force times how fast the surfaces moved together, halfway through
         * the step: a hit is only a few steps long. */
        double lost = 0.0;
        for (int k = 0; c->efc_address >= 0 && k < c->dim; k++) {
            int row = c->efc_address + k;
            lost -= d->efc_force[row] * 0.5 * (d->efc_vel[row] + after[row]) * m->opt.timestep;
        }
        if (root[1 - us] != w->foe_body) {
            if (root[1 - us] != 0) {             /* something loose */
                w->knocked += lost;
                mju_copy(w->knocked_at, c->pos, 3);
                continue;
            }
            *(c->geom[1 - us] == w->floor_geom ? &w->lost_floor : &w->lost_wall) += lost;
            continue;
        }
        double soft_us = w->give[c->geom[us]], soft_foe = w->give[c->geom[1 - us]];
        double ours = soft_us / (soft_us + soft_foe);
        share_out(w, c->geom[us], c->geom[1 - us], c->pos, lost, ours);
    }
}

static unsigned char *cube_at(const world3d_t *w, int whose, const mjtNum *p) {
    static unsigned char outside;
    mjtNum at[3];
    in_body(w->d, whose ? w->foe_body : w->melty_body, p, at);
    int x = (int)floor(at[0] / CUT_CELL_M) + CUT_WIDE / 2, y = (int)floor(at[1] / CUT_CELL_M) + CUT_WIDE / 2,
        z = (int)floor(at[2] / CUT_CELL_M) + CUT_HIGH / 2;
    if (x < 0 || y < 0 || z < 0 || x >= CUT_WIDE || y >= CUT_WIDE || z >= CUT_HIGH) return &outside;
    return &gone[whose][z][y][x];
}

/* Whether a point is inside a robot's nylon. */
static bool in_nylon(const world3d_t *w, int whose, const mjtNum *p) {
    const mjModel *m = w->m;
    for (int i = 0; i < w->nylons[whose]; i++) {
        int g = w->nylon[whose][i];
        const mjtNum *R = w->d->geom_xmat + 9 * g, *half = m->geom_size + 3 * g;
        mjtNum from[3], at[3];
        mju_sub3(from, p, w->d->geom_xpos + 3 * g);
        for (int k = 0; k < 3; k++) at[k] = R[k] * from[0] + R[3 + k] * from[1] + R[6 + k] * from[2];
        if (m->geom_type[g] == mjGEOM_CYLINDER
                ? fabs(at[2]) < half[1] && at[0] * at[0] + at[1] * at[1] < half[0] * half[0]
                : fabs(at[0]) < half[0] && fabs(at[1]) < half[1] && fabs(at[2]) < half[2])
            return true;
    }
    return false;
}

/* Steel teeth in nylon. It cannot stop them dead: it pushes back with its strength
 * times the area being pushed through it, and that work is what it loses. Every
 * leading face of a tooth is felt cell by cell, and what it has cut away is gone. */
static void slice(world3d_t *w) {
    const mjModel *m = w->m;
    mjData *d = w->d;
    mjtNum speeds[MAX_JOINTS];                             /* once the teeth so far have cut */
    mju_copy(speeds, d->qvel, m->nv);
    for (int whose = 0; whose < 2; whose++) {              /* whose teeth */
        int other = whose ? w->melty_body : w->foe_body;
        for (int i = 0; i < w->teeth[whose]; i++) {
            int g = w->tooth[whose][i], body = m->geom_bodyid[g];
            const mjtNum *mid = d->geom_xpos + 3 * g, *R = d->geom_xmat + 9 * g, *half = m->geom_size + 3 * g;
            mjtNum gap[3], v[6], u[6], total[3] = { 0 }, where[3] = { 0 };
            mju_sub3(gap, mid, d->xpos + 3 * other);
            if (mju_norm3(gap) > m->geom_rbound[g] + 0.12) continue;
            mj_objectVelocity(m, d, mjOBJ_XBODY, body, v, 0);
            mj_objectVelocity(m, d, mjOBJ_XBODY, other, u, 0);
            double weight = 0.0;
            for (int axis = 0; axis < 3; axis++) {
                int a = (axis + 1) % 3, b = (axis + 2) % 3;
                int na = (int)ceil(2.0 * half[a] / CUT_CELL_M), nb = (int)ceil(2.0 * half[b] / CUT_CELL_M);
                double cell = 4.0 * half[a] * half[b] / (na * nb);
                for (int c = 0; c < 2 * na * nb; c++) {
                    double side = c < na * nb ? 1.0 : -1.0;
                    mjtNum in[3], p[3], arm[3], turn[3], fast[3], f[3];
                    in[axis] = side * half[axis];
                    in[a] = half[a] * ((2 * (c % na) + 1.0) / na - 1.0);
                    in[b] = half[b] * ((2 * (c / na % nb) + 1.0) / nb - 1.0);
                    for (int k = 0; k < 3; k++)
                        p[k] = mid[k] + R[3 * k] * in[0] + R[3 * k + 1] * in[1] + R[3 * k + 2] * in[2];
                    if (!in_nylon(w, !whose, p)) continue;
                    mju_sub3(arm, p, d->xpos + 3 * body);
                    mju_cross(turn, v, arm);
                    mju_add3(fast, v + 3, turn);
                    mju_sub3(arm, p, d->xpos + 3 * other);
                    mju_cross(turn, u, arm);
                    for (int k = 0; k < 3; k++) fast[k] -= u[3 + k] + turn[k];
                    double speed = mju_norm3(fast);
                    double into = side * (R[axis] * fast[0] + R[3 + axis] * fast[1] + R[6 + axis] * fast[2]);
                    if (into <= 0.0) continue;             /* a trailing face */
                    unsigned char *cube = cube_at(w, !whose, p);
                    if (*cube == 255) continue;
                    double push = CUT_PA * cell * into / (speed + CUT_SLOW_M_S);
                    /* A fast tooth passes more than one cube in a step. */
                    double moved = speed * m->opt.timestep / CUT_CELL_M;
                    *cube = (unsigned char)fmin(255.0, *cube + 255.0 * fmin(moved, 1.0) + 0.5);
                    if (moved > 1.0) {
                        mju_scl3(arm, fast, -CUT_CELL_M / speed);
                        mju_add3(arm, p, arm);
                        cube = cube_at(w, !whose, arm);
                        *cube = (unsigned char)fmin(255.0, *cube + 255.0 * fmin(moved - 1.0, 1.0));
                    }
                    mju_scl3(f, fast, -push / (speed + 1e-9));
                    for (int k = 0; k < 3; k++) {
                        total[k] += f[k];
                        where[k] += push * p[k];
                    }
                    weight += push;
                }
            }
            if (weight <= 0.0) continue;
            for (int k = 0; k < 3; k++) where[k] /= weight;
            /* What this push does to every joint, and so how much it slows the cut. */
            mjtNum joints[MAX_JOINTS], change[MAX_JOINTS];
            mju_zero(joints, m->nv);
            mj_applyFT(m, d, total, NULL, where, body, joints);
            mju_scl3(total, total, -1.0);
            mj_applyFT(m, d, total, NULL, where, other, joints);
            mj_solveM(m, d, change, joints, 1);
            double dt = m->opt.timestep;
            double power = -mju_dot(joints, speeds, m->nv), slows = mju_dot(joints, change, m->nv);
            if (power <= 0.0 || slows <= 0.0) continue;
            /* It can stop a tooth within a step but never throw it back, or a blade deep
             * in the nylon would shake itself faster and faster. */
            double part = fmin(1.0, power / (slows * dt));
            mju_addToScl(d->qfrc_applied, joints, part, m->nv);
            mju_addToScl(speeds, change, part * dt, m->nv);
            double work = part * dt * (power - 0.5 * part * dt * slows);
            tally(w, where, work, whose ? 1.0 : 0.0);
            w->cut[!whose] += work;
        }
    }
}

/* Swing the boards on their mounts through one physics step, and add up the wear
 * of each half swing. */
static void shake_boards(world3d_t *w) {
    const double dt = w->m->opt.timestep;
    const int parts = (int)ceil(dt / SWING_STEP_S - 1e-6);
    const double h = dt / parts;
    w->since_foe += dt;
    for (int k = 0; k < BOARDS; k++) {
        board_t *b = &w->board[k];
        const mjtNum *u = w->d->qvel + b->v, *R = w->d->xmat + 9 * b->body;
        mjtNum swing[3], now[3], push[3];
        mju_cross(swing, u + 3, b->at);
        for (int i = 0; i < 3; i++)
            now[i] = u[i] + R[3 * i] * swing[0] + R[3 * i + 1] * swing[1] + R[3 * i + 2] * swing[2];
        if (!b->ready) {
            mju_copy(b->before, now, 3);
            for (int i = 0; i < 3; i++) b->off[i] = b->speed[i] = b->far[i] = 0.0;
            b->ready = true;
        }
        for (int i = 0; i < 3; i++)          /* the mounts' acceleration, along the board's axes */
            push[i] = (R[i] * (now[0] - b->before[0]) + R[3 + i] * (now[1] - b->before[1]) +
                       R[6 + i] * (now[2] - b->before[2])) / dt;
        mju_copy(b->before, now, 3);
        double used = 0.0;
        for (int i = 0; i < 3; i++) {
            double n = b->rate[i];
            for (int j = 0; j < parts; j++) {
                double was = b->off[i];
                b->speed[i] -= h * (push[i] + 2.0 * BOARD_DAMPING * n * b->speed[i] + n * n * was);
                b->off[i] += h * b->speed[i];
                if (was * b->off[i] <= 0.0) {          /* back through the middle */
                    double fast = n * b->far[i];
                    b->worst = fmax(b->worst, fast);
                    /* Anything gentler would take a million swings. */
                    if (fast > 0.12 * b->breaks[i]) used += 0.5 * pow(fast / b->breaks[i], FATIGUE);
                    b->far[i] = 0.0;
                }
                b->far[i] = fmax(b->far[i], fabs(b->off[i]));
            }
        }
        if (k == BOARD_FOE) w->tired_foe += used;
        else {
            w->tired_melty += used;
            if (w->since_foe > 0.01) w->tired_melty_arena += used;
        }
    }
}

/* Where the dojo keeps what a drill does not use: on the floor, outside the walls. */
#define AWAY_M 5.0

/* Steps can be longer while nothing hard is near enough to touch. */
static bool all_clear(const world3d_t *w) {
    const mjtNum *q = w->d->qpos + w->melty_q, *f = w->d->qpos + w->foe_q;
    double room = fmin(1.10, 1.217 - w->foe_reach);
    for (int i = 0; i < w->props; i++) {
        const mjtNum *p = w->d->qpos + w->prop_q[i];
        if (hypot(q[0] - p[0], q[1] - p[1]) < FAR_M) return false;
    }
    /* The dojo's block can be out of the way, past the walls. */
    bool gone = w->props && f[0] > 0.9 * AWAY_M;
    return hypot(q[0] - f[0], q[1] - f[1]) > FAR_M && fmax(fabs(q[0]), fabs(q[1])) < 1.10 &&
           (gone || fmax(fabs(f[0]), fabs(f[1])) < room) &&
           world3d_up(w) * world3d_up(w) > 0.98 && fabs(world3d_foe_up(w)) > 0.98 &&
           q[2] < w->wheel_r + 0.009;
}

/* Which of LAY_* a loose thing is: six pins, then the ball. */
static int prop_kind(int i) { return i < 6 ? LAY_PINS : LAY_BALL; }

static void put_prop(world3d_t *w, int i, double x, double y) {
    mjtNum *q = w->d->qpos + w->prop_q[i];
    mju_copy(q, w->m->qpos0 + w->prop_q[i], 7);
    q[0] = x;
    q[1] = y;
    mju_zero(w->d->qvel + w->prop_v[i], 6);
}

static void solid(world3d_t *w, int g, bool on) {
    w->m->geom_contype[g] = on;
    w->m->geom_conaffinity[g] = on ? 13 : 0;        /* as in arena.xml */
}

void world3d_lay_step(world3d_t *w) {
    const mjtNum *q = w->d->qpos + w->melty_q;
    for (int i = 0; i < w->props; i++) {
        const mjtNum *home = w->m->qpos0 + w->prop_q[i];
        if (!(w->waiting >> i & 1) || hypot(q[0] - home[0], q[1] - home[1]) < 0.13) continue;
        put_prop(w, i, home[0], home[1]);
        w->waiting &= ~(1 << i);
    }
    const mjtNum *block = w->m->qpos0 + w->foe_q;
    if (w->waiting >> MAX_PROPS & 1 && hypot(q[0] - block[0], q[1] - block[1]) > 0.17) {
        world3d_place_foe(w, block[0], block[1], 3.14159265, 0.0, 0.0);
        w->waiting &= ~(1 << MAX_PROPS);
    }
    for (int k = 0; k < 3; k++) {
        char name[] = { 'p', 'o', 's', 't', '_', (char)('0' + k), 0 };
        int bit = 1 << (MAX_PROPS + 1 + k), g = w->waiting & bit ? mj_name2id(w->m, mjOBJ_GEOM, name) : -1;
        if (g < 0 || hypot(q[0] - w->m->geom_pos[3 * g], q[1] - w->m->geom_pos[3 * g + 1]) < 0.13) continue;
        solid(w, g, true);
        w->waiting &= ~bit;
    }
}

void world3d_lay(world3d_t *w, int what) {
    w->laid = what;
    w->waiting = 0;
    for (int i = 0; i < w->props; i++) {
        if (what & prop_kind(i)) w->waiting |= 1 << i;
        else put_prop(w, i, AWAY_M, 0.2 * i);
    }
    if (what & LAY_BLOCK) w->waiting |= 1 << MAX_PROPS;
    else world3d_place_foe(w, AWAY_M, -0.5, 0.0, 0.0, 0.0);
    for (int k = 0; k < 3; k++) {
        char name[] = { 'p', 'o', 's', 't', '_', (char)('0' + k), 0 };
        int g = mj_name2id(w->m, mjOBJ_GEOM, name);
        if (g < 0) continue;
        if (!(what & LAY_POSTS)) solid(w, g, false);
        else if (!w->m->geom_contype[g]) w->waiting |= 1 << (MAX_PROPS + 1 + k);
    }
    world3d_lay_step(w);
}

float world3d_trim(const world3d_t *w) {
    return fabsf(w->led_error) > 0.12f ? clampf(1.5f * w->led_error, -1.0f, 1.0f) : 0.0f;
}

void world3d_line_up(world3d_t *w) {
    double up = w->d->xmat[9 * w->melty_body + 8];
    if (fabs(world3d_rpm(w)) > SLOW_RPM || fabs(up) < 0.9) return;
    float shown = w->est.heading - w->state.heading_trim;
    if (w->state.upside_down != (up < 0.0)) {       /* the heading counts the other way now */
        app_turned_over(&w->state);
        w->est.heading = -w->est.heading;
        w->led_error += up > 0.0 ? 2.0f * shown : -2.0f * shown;
    }
    w->state.heading_trim -= up > 0.0 ? w->led_error : -w->led_error;
    w->shown_prev = wrap_0_2pi(w->est.heading - w->state.heading_trim);
    w->led_error = 0.0f;
}

void world3d_tick(world3d_t *w, float stick_x, float stick_y, float trim) {
    mjModel *m = w->m;
    mjData *d = w->d;
    const double fine = m->opt.timestep;
    const int near = m->opt.integrator;
    /* A whole number of steps, or the robot's clock runs at the wrong speed and
     * its heading turns with it. */
    int substeps = (int)ceil(TICK_S / fine - 1e-6);
    if (all_clear(w)) {
        m->opt.integrator = mjINT_RK4;       /* loses no spin over long steps */
        substeps = substeps > FAR_STEPS ? substeps / FAR_STEPS : 1;
    }
    m->opt.timestep = TICK_S / substeps;
    app_command_t cmd = { .armed = w->power && w->motors, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                          .attack = true, .stick_x = stick_x, .stick_y = stick_y,
                          .trick = w->trick };
    if (w->radio) {
        cmd.armed = cmd.armed && w->radio->armed;
        cmd.mode = w->radio->mode;
        cmd.attack = w->radio->attack;
    }
    if (w->brake) cmd = (app_command_t){ .armed = cmd.armed, .mode = cmd.mode, .speed = SPEED_OFF };
    if (w->never_flips) w->state.heading_trim -= trim * TRIM_RATE * (float)TICK_S;
    else app_state_step(&w->state, &w->cfg, &w->est, trim, (float)TICK_S);
    double wheels = 0.5 * (fabs(d->qvel[w->wheel_v[0]]) + fabs(d->qvel[w->wheel_v[1]]));
    app_wheels_step(&w->state, &w->cfg, &w->est, (float)wheels * RAD_S_TO_RPM, (float)TICK_S);
    const mjtNum *gyro = d->sensordata + w->gyro_s;
    app_wobble_step(&w->state, &w->cfg, &w->est, (float)gyro[0], (float)gyro[1], (float)TICK_S);
    app_hold_step(&w->state, &w->cfg, &cmd, &w->est, (float)TICK_S);
    app_jam_step(&w->state, &w->cfg, &cmd, &w->est, (float)TICK_S);
    if (tricks_busy(&w->tricks)) w->state.jammed_s = 0.0f;
    trick_sense_t sense = {
        .gyro_z = clampf((float)gyro[2], -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS),
        .gyro_x = clampf((float)gyro[0], -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS),
        .gyro_y = clampf((float)gyro[1], -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS),
        .accel_z = w->accel_z,
        .rpm_a = (float)fabs(d->qvel[w->wheel_v[0]]) * RAD_S_TO_RPM,
        .rpm_b = (float)fabs(d->qvel[w->wheel_v[1]]) * RAD_S_TO_RPM,
    };
    if (!w->never_flips) tricks_side_step(&w->tricks, &w->cfg, &w->state, true, &sense, (float)TICK_S);
    trick_out_t out = tricks_tick(&w->tricks, &w->cfg, &cmd, &w->est, &w->state, &sense, (float)TICK_S);
    app_motors_t u = out.motors;
    hear(w, 0, out.esc_a);
    hear(w, 1, out.esc_b);

    if (w->has_weapon) {
        double short_by = (w->weapon_dead ? 0.0 : w->weapon_target * w->weapon_left) - d->qvel[w->weapon_v];
        d->ctrl[w->weapon_u] =
            !w->power ? 0.0
            : w->weapon_target < 0.0 ? mju_clip(1e-3 * short_by, -w->weapon_torque, w->weapon_brake)
                                     : mju_clip(1e-3 * short_by, -w->weapon_brake, w->weapon_torque);
    }
    if (w->arm_q >= 0) {
        double most = ARM_RAD_S * TICK_S;
        w->arm_asked += mju_clip(w->arm_target - w->arm_asked, -most, most);
        d->ctrl[w->arm_u] = w->arm_asked;
    }

    mjtNum acc[IMU_COUNT_GEOM][3] = {{0}};
    for (int s = 0; s < substeps; s++) {
        drive_motors(w, &u, (float)m->opt.timestep);
        tyres(w);
        slice(w);
        mj_step(m, d);
        count_damage(w);
        shake_boards(w);
        for (int i = 0; i < IMU_COUNT_GEOM; i++)
            for (int k = 0; k < 3; k++)
                acc[i][k] += d->sensordata[w->acc_s[i] + k] / substeps;
    }

    m->opt.timestep = fine;
    m->opt.integrator = near;

    w->accel_z = (float)acc[0][2];
    mat_t z;
    measure(acc, d->sensordata[w->gyro_s + 2], w->accel_gain, &z);
    float gx = (float)d->sensordata[w->gyro_s], gy = (float)d->sensordata[w->gyro_s + 1];
    gx = clampf(gx, -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS);
    gy = clampf(gy, -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS);
    if (w->cfg.follow_tilt) attitude_unrock(&z, gx, gy);
    w->est = heading_ekf_step(&w->ekf, &z, (float)TICK_S);
    if (w->cfg.follow_tilt)
        w->est.heading = attitude_step(&w->attitude, gx, gy, w->est.heading,
                                       w->state.upside_down, (float)TICK_S);

    /* The LED is on body y and flashes once a turn. */
    float shown = wrap_0_2pi(w->est.heading - w->state.heading_trim);
    const mjtNum *R = d->xmat + 9 * w->melty_body;
    float light = (float)atan2(R[4], R[1]) - 1.5707963f;
    if (fabsf(shown - w->shown_prev) > 3.14159265f) w->led_error = wrap_pi(light);
    /* Not turning, as in car mode: whoever drives sees it go the wrong way instead. */
    else if (fabs(world3d_rpm(w)) < SLOW_RPM && fabs(R[8]) > 0.9)
        w->led_error = wrap_pi(R[8] > 0.0 ? light - shown : light + shown);
    w->shown_prev = shown;
}
