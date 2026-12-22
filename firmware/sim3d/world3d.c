#include "world3d.h"

#include "estimation/heading_ekf.h"
#include "estimation/imu_geom.h"
#include "math/angle.h"

#include <math.h>
#include <stdio.h>

/* Drivetrain, as in sim/plant.c. */
#define MOTOR_K (60.0f / (6.2831853f * 1100.0f))   /* V per rad/s, and N m per A */
#define MOTOR_R 0.20f
#define PHASE_LIMIT_A 20.0f
#define BATTERY_LIMIT_A 5.0f
#define LIMIT_AVERAGE_S 0.025f
#define LIMIT_GAIN 2.0f                            /* duty per second, per amp over */
#define ESC_TAU_S 0.001f
#define BATTERY_V 12.9f
#define BATTERY_R 0.08f
#define TYRE_STIFFNESS 25.0                         /* per unit slip */
#define SLIP_SPEED_FLOOR 0.5                        /* m/s */
#define WHEEL_R 0.021
#define WHEEL_OFFSET 0.05745

#define DRIFT_PHASE 0.70f                           /* as in sim/match.c */

#define FOE_WHEEL_R 0.020
#define WEAPON_FULL 1257.0                         /* rad/s: 12,000 rpm */
#define WEAPON_TORQUE 0.08                         /* N m, about 0.5 s to spin up */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static int joint(const mjModel *m, const char *name) {
    return mj_name2id(m, mjOBJ_JOINT, name);
}

/* The walls are the geoms named wall_*. */
static void set_walls(mjModel *m, int solid) {
    static const char *const wall[] = { "wall_e", "wall_w", "wall_n", "wall_s" };
    for (int i = 0; i < 4; i++) {
        int g = mj_name2id(m, mjOBJ_GEOM, wall[i]);
        m->geom_contype[g] = m->geom_conaffinity[g] = solid;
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
    w->tyre_geom[0] = mj_name2id(m, mjOBJ_GEOM, "tyre_a");
    w->tyre_geom[1] = mj_name2id(m, mjOBJ_GEOM, "tyre_b");
    w->floor_geom = mj_name2id(m, mjOBJ_GEOM, "floor");
    w->d = mj_makeData(m);
    int j = joint(m, "melty"), f = joint(m, "foe"), k = joint(m, "weapon");
    w->melty_q = m->jnt_qposadr[j];
    w->melty_v = m->jnt_dofadr[j];
    w->foe_q = m->jnt_qposadr[f];
    w->foe_v = m->jnt_dofadr[f];
    w->weapon_q = m->jnt_qposadr[k];
    w->weapon_v = m->jnt_dofadr[k];
    w->wheel_v[0] = m->jnt_dofadr[joint(m, "wheel_a")];
    w->wheel_v[1] = m->jnt_dofadr[joint(m, "wheel_b")];

    w->foe_wheel_v[0] = m->jnt_dofadr[joint(m, "foe_wl")];
    w->foe_wheel_v[1] = m->jnt_dofadr[joint(m, "foe_wr")];
    m->opt.enableflags |= mjENBL_ENERGY;

    app_config_default(&w->cfg);
    w->cfg.drift_phase = DRIFT_PHASE;
    w->cfg.slip_margin = 0.18f;
    world3d_reset(w);
    return true;
}

void world3d_reset(world3d_t *w) {
    mj_resetData(w->m, w->d);
    set_walls(w->m, 1);
    w->state = (app_state_t){0};
    w->est = (heading_estimate_t){0};
    for (int i = 0; i < 2; i++) {
        w->duty[i] = w->amps[i] = 0.0f;
        w->ceil[i] = 1.0f;
    }
    w->volts = BATTERY_V;
    w->led_error = w->shown_prev = 0.0f;
    w->power = true;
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
    double spin = rpm / 9.549297, c = cos(0.5 * heading), s = sin(0.5 * heading);
    q[0] = x;  q[1] = y;  q[2] = 0.0211;
    /* Turned over about its wheel axle first. */
    q[3] = inverted ? 0 : c;  q[4] = inverted ? c : 0;
    q[5] = inverted ? s : 0;  q[6] = inverted ? 0 : s;
    mju_zero(v, 6);
    /* The angular part is in the body's own frame. */
    v[5] = inverted ? -spin : spin;
    w->d->qvel[w->wheel_v[0]] = w->d->qvel[w->wheel_v[1]] = spin * WHEEL_OFFSET / WHEEL_R;
    ekf_init(&w->ekf, (float)v[5]);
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
    mj_forward(w->m, w->d);
}

void world3d_place_foe(world3d_t *w, double x, double y, double heading, double share,
                       double speed) {
    mjtNum *q = w->d->qpos + w->foe_q, *v = w->d->qvel + w->foe_v;
    q[0] = x;  q[1] = y;  q[2] = 0.0201;
    q[3] = cos(0.5 * heading);  q[4] = q[5] = 0;  q[6] = sin(0.5 * heading);
    mju_zero(v, 6);
    v[0] = speed * cos(heading);
    v[1] = speed * sin(heading);
    w->d->qvel[w->foe_wheel_v[0]] = w->d->qvel[w->foe_wheel_v[1]] = speed / FOE_WHEEL_R;
    w->weapon_target = share * WEAPON_FULL;
    w->d->qvel[w->weapon_v] = w->weapon_target;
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
    int body = w->m->jnt_bodyid[joint(w->m, "melty")];
    return w->d->xmat[9 * body + 8];
}

double world3d_rpm(const world3d_t *w) {
    int body = w->m->jnt_bodyid[joint(w->m, "melty")];
    const mjtNum *R = w->d->xmat + 9 * body, *v = w->d->qvel + w->melty_v + 3;
    return (R[6] * v[0] + R[7] * v[1] + R[8] * v[2]) * 9.549297;
}

/* What the IMUs report over the tick, in the filter's terms: radial positive
 * towards the spin centre, tangential counter-clockwise. */
static void measure(const mjtNum acc[IMU_COUNT_GEOM][3], double gyro, mat_t *z) {
    static const int radial[] = { MEAS_A_RADIAL, MEAS_B_RADIAL, MEAS_C_RADIAL };
    static const int tangential[] = { MEAS_A_TANGENTIAL, MEAS_B_TANGENTIAL,
                                      MEAS_C_TANGENTIAL };
    mat_zero(z, MEAS_DIM, 1);
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        float c = cosf(imu_geom[i].angle_rad), s = sinf(imu_geom[i].angle_rad);
        float ax = (float)acc[i][0], ay = (float)acc[i][1];
        float rail = i == 0 ? LSM6_FULL_SCALE_MS2 : H3LIS_FULL_SCALE_MS2;
        mat_set(z, radial[i], 0, clampf(-(ax * c + ay * s), -rail, rail));
        mat_set(z, tangential[i], 0, clampf(ay * c - ax * s, -rail, rail));
    }
    mat_set(z, MEAS_A_GYRO, 0,
            clampf((float)gyro, -GYRO_FULL_SCALE_RADS, GYRO_FULL_SCALE_RADS));
}

static void drive_motors(world3d_t *w, const app_motors_t *u, float dt) {
    static const char *const name[] = { "motor_a", "motor_b" };
    float want[2] = { u->throttle_a, u->throttle_b }, total = 0.0f;
    for (int i = 0; i < 2; i++) {
        float duty = want[i] < w->ceil[i] ? want[i] : w->ceil[i];
        w->duty[i] += (duty - w->duty[i]) * dt / (ESC_TAU_S + dt);
        float amps = 0.0f;
        if (w->duty[i] >= 0.001f) {
            amps = (w->duty[i] * w->volts - MOTOR_K * (float)w->d->qvel[w->wheel_v[i]]) / MOTOR_R;
            amps = clampf(amps, -PHASE_LIMIT_A, PHASE_LIMIT_A);
        }
        w->d->ctrl[mj_name2id(w->m, mjOBJ_ACTUATOR, name[i])] = MOTOR_K * amps;
        float from_battery = amps * w->duty[i];
        total += from_battery;
        w->amps[i] += (from_battery - w->amps[i]) * dt / LIMIT_AVERAGE_S;
        w->ceil[i] = clampf(w->ceil[i] + LIMIT_GAIN * (BATTERY_LIMIT_A - w->amps[i]) * dt,
                            0.05f, 1.0f);
    }
    w->volts = BATTERY_V - total * BATTERY_R;
}

/* Grip where the tyres touch the floor. A rolling tyre creeps: its force grows
 * with slip and levels off at mu times the load. Plain sliding friction, which
 * is all a contact solver has, would drag the robot to a near halt, because its
 * wheels are pulled sideways twice a turn. Same law as sim/plant.c. */
static void tyre_grip(world3d_t *w) {
    const mjModel *m = w->m;
    mjData *d = w->d;
    mju_zero(d->qfrc_applied, m->nv);
    for (int i = 0; i < d->ncon; i++) {
        const mjContact *c = d->contact + i;
        int tyre = tyre_on_floor(w, c);
        if (tyre < 0) continue;
        mjtNum press[6], v[6], arm[3], turn[3], slip[3], force[3];
        mj_contactForce(m, d, i, press);
        if (press[0] <= 0.0) continue;
        int body = m->geom_bodyid[w->tyre_geom[tyre]];
        mj_objectVelocity(m, d, mjOBJ_XBODY, body, v, 0);
        mju_sub3(arm, c->pos, d->xpos + 3 * body);
        mju_cross(turn, v, arm);                /* the rim's speed about the hub */
        mju_add3(slip, v + 3, turn);
        slip[2] = 0.0;
        double s = mju_norm3(slip);
        double roll = fmax(fmax(hypot(turn[0], turn[1]), hypot(v[3], v[4])), SLIP_SPEED_FLOOR);
        double q = TYRE_STIFFNESS / roll;
        mju_scl3(force, slip, -w->tyre_mu * press[0] * q / sqrt(1.0 + q * q * s * s));
        mj_applyFT(m, d, force, NULL, c->pos, body, d->qfrc_applied);
    }
}

void world3d_tick(world3d_t *w, float stick_x, float stick_y, bool auto_trim,
                  double foe_speed) {
    mjModel *m = w->m;
    mjData *d = w->d;
    int substeps = (int)(TICK_S / m->opt.timestep + 0.5);
    app_command_t cmd = { .armed = w->power, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                          .attack = true, .stick_x = stick_x, .stick_y = stick_y };
    float trim = 0.0f;
    if (auto_trim && fabsf(w->led_error) > 0.12f)
        trim = clampf(1.5f * w->led_error, -1.0f, 1.0f);
    if (w->never_flips) w->state.heading_trim -= trim * TRIM_RATE * (float)TICK_S;
    else app_state_step(&w->state, &w->est, trim, (float)TICK_S);
    app_motors_t u = app_control_tick(&w->cfg, &cmd, &w->est, &w->state, (float)TICK_S);

    d->ctrl[mj_name2id(m, mjOBJ_ACTUATOR, "foe_l")] = foe_speed / FOE_WHEEL_R;
    d->ctrl[mj_name2id(m, mjOBJ_ACTUATOR, "foe_r")] = foe_speed / FOE_WHEEL_R;
    double short_by = w->weapon_target - d->qvel[w->weapon_v];
    d->ctrl[mj_name2id(m, mjOBJ_ACTUATOR, "weapon")] =
        w->power ? mju_clip(1e-3 * short_by, 0.0, WEAPON_TORQUE) : 0.0;

    static const char *const name[] = { "acc_a", "acc_b", "acc_c" };
    int adr[IMU_COUNT_GEOM], gyro_adr = m->sensor_adr[mj_name2id(m, mjOBJ_SENSOR, "gyro")];
    for (int i = 0; i < IMU_COUNT_GEOM; i++)
        adr[i] = m->sensor_adr[mj_name2id(m, mjOBJ_SENSOR, name[i])];
    mjtNum acc[IMU_COUNT_GEOM][3] = {{0}};
    for (int s = 0; s < substeps; s++) {
        drive_motors(w, &u, (float)m->opt.timestep);
        tyre_grip(w);
        mj_step(m, d);
        for (int i = 0; i < IMU_COUNT_GEOM; i++)
            for (int k = 0; k < 3; k++)
                acc[i][k] += d->sensordata[adr[i] + k] / substeps;
    }

    mat_t z;
    measure(acc, d->sensordata[gyro_adr + 2], &z);
    w->est = heading_ekf_step(&w->ekf, &z, (float)TICK_S);

    /* The LED is on body y and flashes once a turn. */
    float shown = wrap_0_2pi(w->est.heading - w->state.heading_trim);
    if (fabsf(shown - w->shown_prev) > 3.14159265f) {
        int body = m->jnt_bodyid[joint(m, "melty")];
        const mjtNum *R = d->xmat + 9 * body;
        w->led_error = wrap_pi((float)atan2(R[4], R[1]) - 1.5707963f);
    }
    w->shown_prev = shown;
}
