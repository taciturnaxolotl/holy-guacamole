#include "log_fit.h"

#include "app/control_loop.h"
#include "estimation/imu_convert.h"
#include "estimation/imu_geom.h"
#include "estimation/meas_model.h"
#include "math/angle.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PARAMS (FIT_SHARED + FIT_MAX_LOGS)  /* plus resting volts per log */
#define ROUNDS 40

#define STEP_S 0.00025f         /* replay step */
#define COMMAND_LAG_S 0.00025f  /* a command holds for one 0.5 ms control tick */
#define FAST_GAP_S 0.003f       /* closer samples than this resolve one turn */
#define HISTORY 64              /* steps of accelerometer history: 16 ms */
#define HIGHPASS_S 0.008f       /* 20 Hz: drops offsets and the steady spin load */
#define BATT_FILTER_S 0.05f     /* safety/battery.c */
#define HIT_BLIND_S 0.4f
#define SWITCH_BLIND_S 0.1f
#define HIT_MS2 100.0f

/* Expected misses, from sensor noise plus what the plant leaves out. */
#define SD_RPM 80.0f
#define SD_SPIN 1.5f            /* rad/s */
#define SD_VOLTS 0.03f
#define SD_ACCEL 1.5f           /* m/s^2 */
#define HUBER 2.0f
/* The plant's errors last much longer than one 1 kHz sample, so samples closer
 * together than this share one vote. */
#define VOTE_S 0.02f

const char *const fit_names[FIT_SHARED] = {
    "tyre_mu", "tyre_stiffness", "wheel_inertia", "motor_kv", "motor_r", "motor_i0",
    "batt_r", "esc_tau_s", "rolling_resist", "windage", "spin gain", "IMU delay (s)"
};

static const size_t field[FIT_PLANT_PARAMS] = {
    offsetof(plant_params_t, tyre_mu), offsetof(plant_params_t, tyre_stiffness),
    offsetof(plant_params_t, wheel_inertia), offsetof(plant_params_t, motor_kv),
    offsetof(plant_params_t, motor_r), offsetof(plant_params_t, motor_i0),
    offsetof(plant_params_t, batt_r), offsetof(plant_params_t, esc_tau_s),
    offsetof(plant_params_t, rolling_resist), offsetof(plant_params_t, windage)
};
/* How unsure each starting value is, as a fraction. */
static const float start_sd[FIT_SHARED] = {
    0.4f, 0.5f, 0.3f, 0.05f, 0.5f, 0.5f, 0.5f, 0.7f, 0.5f, 0.7f, 0.01f, 0.5f
};
#define IMU_DELAY_START 0.0006f

static float *param_of(plant_params_t *p, int i) {
    return (float *)((char *)p + field[i]);
}

/* ---- the log, prepared once ---- */

typedef struct {
    float t, ta, tb;
    float rpm_a, rpm_b, spin, volts;
    float acc[2];       /* IMU A radial and tangential, high-passed */
    float imu_age;
    bool  use, use_acc;
    bool  resync;       /* the plant lost track: start again from the measured spin */
} obs_t;

typedef struct {
    obs_t *o;
    int n;
    float volts0;
    bool  rested;       /* starts standing still, so volts0 is a resting voltage */
    float spin_dir;     /* which way it spun: +1 or -1 */
    int   hits;
    float used_s, skipped_s;
} prepared_t;

typedef struct { float y[2], x[2]; bool on; } highpass_t;

static void highpass(highpass_t *h, const float in[2], float dt, float out[2]) {
    float a = HIGHPASS_S / (HIGHPASS_S + dt);
    for (int k = 0; k < 2; k++) {
        h->y[k] = h->on ? a * (h->y[k] + in[k] - h->x[k]) : 0.0f;
        h->x[k] = in[k];
        out[k] = h->y[k];
    }
    h->on = true;
}

static bool driving_blind(const fault_record_t *r) {
    int mode = (r->flags & LOG_MODE_MASK) >> LOG_MODE_SHIFT;
    return (r->flags & LOG_ARMED) && mode == DRIVE_MODE_DRIFT &&
           (abs(r->stick_x) > 3 || abs(r->stick_y) > 3);
}

static bool prepare(const log_file_t *log, prepared_t *out) {
    *out = (prepared_t){ .n = (int)log->n_samples };
    out->o = calloc(log->n_samples + 1u, sizeof *out->o);
    if (!out->o) return false;
    highpass_t hp = {0};
    float settle = 0.0f;        /* s after a fast stretch begins */
    float blind = 0.0f, rest_volts = 0.0f;
    int rest_n = 0;
    float since_hit = 1e9f, turned = 0.0f;
    bool moved = false, lost = true, was_on = false;
    for (int i = 0; i < out->n; i++) {
        const fault_record_t *r = &log->samples[i];
        obs_t *o = &out->o[i];
        o->t = (float)(r->t_10us - log->samples[0].t_10us) * 1e-5f;
        o->ta = (float)r->throttle_a / 255.0f;
        o->tb = (float)r->throttle_b / 255.0f;
        o->rpm_a = (float)r->rpm_a;
        o->rpm_b = (float)r->rpm_b;
        o->spin = (float)r->omega / LOG_OMEGA_PER_RADS;
        o->volts = (float)r->batt_mv * 0.001f;
        o->imu_age = (float)r->est_age_100us * 1e-4f;
        float dt = i ? o->t - out->o[i - 1].t : 0.0f;
        bool fast = i > 0 && dt < FAST_GAP_S;

        imu_sample_t raw[IMU_COUNT];
        mat_t z;
        log_get_imu(r, raw);
        imu_samples_to_meas(raw, &z);
        float acc[2] = { mat_get(&z, MEAS_A_RADIAL, 0), mat_get(&z, MEAS_A_TANGENTIAL, 0) };
        if (!fast) { hp.on = false; settle = 0.0f; }
        else settle += dt;
        highpass(&hp, acc, dt, o->acc);

        turned += o->spin * dt;
        bool turning = fabsf(o->spin) > 5.0f || (r->flags & LOG_ARMED);
        if (!moved && !turning) { rest_volts += o->volts; rest_n++; }
        moved = moved || turning;

        float load = o->spin * o->spin * imu_geom[0].radius_m;
        bool hit = fabsf(acc[1]) > HIT_MS2 || fabsf(acc[0] - load) > HIT_MS2 + 0.25f * load;
        blind -= dt;
        since_hit += dt;
        if (hit) {
            if (since_hit > HIT_BLIND_S) out->hits++;
            since_hit = 0.0f;
            blind = HIT_BLIND_S;
        }
        /* How the ESC lets go of a motor is not something the plant gets right,
         * and at 50 Hz the moment of switching on is not known either. */
        bool on = o->ta > 0.0f || o->tb > 0.0f;
        if (was_on != on && (was_on || !fast) && blind < SWITCH_BLIND_S) blind = SWITCH_BLIND_S;
        was_on = on;
        bool bad = blind > 0.0f || (r->faults & (FAULT_IMU | FAULT_EST_STALE)) ||
                   (!fast && i > 0 && (driving_blind(r) || driving_blind(r - 1)));
        o->use = turning && !bad;
        o->use_acc = o->use && settle > 4.0f * HIGHPASS_S;
        /* The start needs no resync if the robot was standing still. */
        o->resync = lost && !bad && moved && !(rest_n > 0 && out->used_s == 0.0f && out->skipped_s == 0.0f);
        if (moved) lost = bad;
        if (turning) *(bad ? &out->skipped_s : &out->used_s) += dt;
    }
    out->rested = rest_n > 0;
    out->spin_dir = turned < 0.0f ? -1.0f : 1.0f;
    out->volts0 = rest_n > 0 ? rest_volts / (float)rest_n : out->n ? out->o[0].volts : 0.0f;
    return true;
}

/* ---- replay ---- */

typedef struct { float rpm_a, rpm_b, spin, volts, acc[2]; } pred_t;

static float throttle_at(const obs_t *o, int i, float t, bool b) {
    /* Between samples i and i+1, or just before i. */
    if (t < o[i].t && i > 0) i--;
    float y0 = b ? o[i].tb : o[i].ta, y1 = b ? o[i + 1].tb : o[i + 1].ta;
    /* Switching on or off is a step, not a ramp. */
    if (y0 <= 0.0f || y1 <= 0.0f) return y0;
    float span = o[i + 1].t - o[i].t;
    float f = span > 0.0f ? (t - o[i].t) / span : 0.0f;
    return y0 + (y1 - y0) * (f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f);
}

static bool replay(const prepared_t *log, const plant_params_t *start, const float *value,
                   float volts0, pred_t *out) {
    plant_params_t prm = *start;
    for (int i = 0; i < FIT_PLANT_PARAMS; i++) *param_of(&prm, i) = value[i];
    prm.batt_v_empty = volts0 - (start->batt_v - start->batt_v_empty);
    prm.batt_v = volts0;
    prm.arena_half_m = 1000.0f;
    prm.spin_dir = log->spin_dir;
    plant_t *p = plant_create_params(1, &prm);
    if (!p) return false;
    imu_synth_t *imu = plant_synth(p);
    imu->enable_noise = imu->enable_saturation = imu->enable_bias = false;
    imu->enable_nonlinearity = imu->enable_vibration = imu->enable_quant = false;

    float past[HISTORY][3] = {{0}};     /* time, radial, tangential */
    int head = 0;
    highpass_t hp = {0};
    float volts = volts0;
    const obs_t *o = log->o;
    for (int i = 0; i < log->n; i++) {
        if (o[i].resync) {
            plant_kick_omega(p, o[i].spin / value[FIT_SPIN_GAIN] - plant_true_omega(p));
            volts = o[i].volts;
        }
        pred_t *q = &out[i];
        plant_wheel_rpm(p, &q->rpm_a, &q->rpm_b);
        q->spin = plant_true_omega(p) * value[FIT_SPIN_GAIN];
        q->volts = volts;

        /* The accelerometer reading is a little older than the sample. */
        float when = o[i].t - o[i].imu_age - value[FIT_IMU_DELAY];
        float acc[2] = { 0.0f, 0.0f };
        for (int k = 1; k < HISTORY; k++) {
            const float *a = past[(head - k - 1 + 2 * HISTORY) % HISTORY];
            const float *b = past[(head - k + 2 * HISTORY) % HISTORY];
            if (a[0] > when && k < HISTORY - 1) continue;
            float f = b[0] > a[0] ? (when - a[0]) / (b[0] - a[0]) : 0.0f;
            f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
            acc[0] = a[1] + f * (b[1] - a[1]);
            acc[1] = a[2] + f * (b[2] - a[2]);
            break;
        }
        float before = i ? o[i].t - o[i - 1].t : 0.0f;
        if (before >= FAST_GAP_S) hp.on = false;
        highpass(&hp, acc, before, q->acc);

        if (i + 1 == log->n) break;
        float dt = o[i + 1].t - o[i].t;
        int n = (int)(dt / STEP_S + 0.5f);
        if (n < 1) n = 1;
        float h = dt / (float)n;
        for (int k = 0; k < n; k++) {
            float t = o[i].t + ((float)k + 0.5f) * h;
            float lagged = t - COMMAND_LAG_S;
            plant_step(p, throttle_at(o, i, lagged, false), throttle_at(o, i, lagged, true), h);
            mat_t z;
            plant_read_imu(p, &z, h);
            past[head][0] = t;
            past[head][1] = mat_get(&z, MEAS_A_RADIAL, 0);
            past[head][2] = mat_get(&z, MEAS_A_TANGENTIAL, 0);
            head = (head + 1) % HISTORY;
            volts += (plant_battery_volts(p) - volts) * h / (BATT_FILTER_S + h);
        }
    }
    plant_destroy(p);
    return true;
}

/* ---- least squares ---- */

#define CHANNELS 6

/* Miss of each channel in expected misses, NAN where there is nothing to say. */
static void misses(const obs_t *o, const pred_t *q, float out[CHANNELS]) {
    for (int k = 0; k < CHANNELS; k++) out[k] = NAN;
    if (!o->use) return;
    /* An ESC reports a stopped motor as about 130 rpm. */
    if (o->rpm_a > 600.0f) out[0] = (q->rpm_a - o->rpm_a) / SD_RPM;
    if (o->rpm_b > 600.0f) out[1] = (q->rpm_b - o->rpm_b) / SD_RPM;
    out[2] = (q->spin - o->spin) / SD_SPIN;
    out[3] = (q->volts - o->volts) / SD_VOLTS;
    if (!o->use_acc) return;
    out[4] = (q->acc[0] - o->acc[0]) / SD_ACCEL;
    out[5] = (q->acc[1] - o->acc[1]) / SD_ACCEL;
}

static float vote(const obs_t *o, int i, int channel) {
    float dt = i ? o[i].t - o[i - 1].t : 0.0f;
    float w = dt < VOTE_S ? dt / VOTE_S : 1.0f;
    /* The accelerometer's noise is new every sample. */
    return channel >= 4 ? 2.0f * w : w;
}

static float huber_cost(float r) {
    float a = fabsf(r);
    return a <= HUBER ? r * r : 2.0f * HUBER * a - HUBER * HUBER;
}

typedef struct {
    const prepared_t *logs;
    int n_logs, n_params;
    const plant_params_t *start;
    float mid[MAX_PARAMS], sd[MAX_PARAMS];      /* log of the starting value, doubt */
    pred_t **base, **moved;                     /* one array per log */
} problem_t;

static bool predict(const problem_t *pb, const float *x, pred_t **out, int only_log) {
    float value[MAX_PARAMS];
    for (int j = 0; j < pb->n_params; j++) value[j] = expf(x[j]);
    for (int l = 0; l < pb->n_logs; l++) {
        if (only_log >= 0 && l != only_log) continue;
        if (!replay(&pb->logs[l], pb->start, value, value[FIT_SHARED + l], out[l])) return false;
    }
    return true;
}

static double cost(const problem_t *pb, const float *x, pred_t **pred) {
    double sum = 0.0;
    for (int j = 0; j < pb->n_params; j++) {
        float d = (x[j] - pb->mid[j]) / pb->sd[j];
        sum += (double)(d * d);
    }
    for (int l = 0; l < pb->n_logs; l++) {
        const obs_t *o = pb->logs[l].o;
        for (int i = 0; i < pb->logs[l].n; i++) {
            float r[CHANNELS];
            misses(&o[i], &pred[l][i], r);
            for (int k = 0; k < CHANNELS; k++)
                if (!isnan(r[k])) sum += (double)(vote(o, i, k) * huber_cost(r[k]));
        }
    }
    return sum;
}

/* Normal equations: A = J'WJ, g = J'Wr. */
static bool linearise(const problem_t *pb, const float *x,
                      double A[MAX_PARAMS][MAX_PARAMS], double g[MAX_PARAMS]) {
    int n = pb->n_params;
    memset(A, 0, sizeof(double) * MAX_PARAMS * MAX_PARAMS);
    memset(g, 0, sizeof(double) * MAX_PARAMS);
    for (int j = 0; j < n; j++) {
        double w = 1.0 / (double)(pb->sd[j] * pb->sd[j]);
        A[j][j] += w;
        g[j] += w * (double)(x[j] - pb->mid[j]);
    }
    for (int l = 0; l < pb->n_logs; l++) {
        const prepared_t *log = &pb->logs[l];
        int cols = 0, col[FIT_SHARED + 1];
        for (int j = 0; j < FIT_SHARED; j++) col[cols++] = j;
        col[cols++] = FIT_SHARED + l;
        float (*J)[FIT_SHARED + 1] = malloc(sizeof(float) * CHANNELS * (size_t)(log->n + 1) *
                                            (FIT_SHARED + 1));
        if (!J) return false;
        for (int c = 0; c < cols; c++) {
            float y[MAX_PARAMS], h = 0.1f * pb->sd[col[c]];
            memcpy(y, x, sizeof y);
            if (h > 0.02f) h = 0.02f;
            y[col[c]] += h;
            if (!predict(pb, y, pb->moved, l)) { free(J); return false; }
            for (int i = 0; i < log->n; i++) {
                float r0[CHANNELS], r1[CHANNELS];
                misses(&log->o[i], &pb->base[l][i], r0);
                misses(&log->o[i], &pb->moved[l][i], r1);
                for (int k = 0; k < CHANNELS; k++) J[i * CHANNELS + k][c] = (r1[k] - r0[k]) / h;
            }
        }
        for (int i = 0; i < log->n; i++) {
            float r[CHANNELS];
            misses(&log->o[i], &pb->base[l][i], r);
            for (int k = 0; k < CHANNELS; k++) {
                if (isnan(r[k])) continue;
                float a = fabsf(r[k]);
                double w = (double)(vote(log->o, i, k) * (a <= HUBER ? 1.0f : HUBER / a));
                const float *row = J[i * CHANNELS + k];
                for (int c = 0; c < cols; c++) {
                    g[col[c]] += w * (double)(row[c] * r[k]);
                    for (int d = 0; d < cols; d++)
                        A[col[c]][col[d]] += w * (double)(row[c] * row[d]);
                }
            }
        }
        free(J);
    }
    return true;
}

/* Solve M X = B in place by Gauss-Jordan; M is symmetric positive definite.
 * B holds `cols` right-hand sides. */
static void solve(int n, double M[MAX_PARAMS][MAX_PARAMS], double B[MAX_PARAMS][MAX_PARAMS],
                  int cols) {
    for (int i = 0; i < n; i++) {
        double inv = 1.0 / M[i][i];
        for (int j = 0; j < n; j++) M[i][j] *= inv;
        for (int j = 0; j < cols; j++) B[i][j] *= inv;
        for (int r = 0; r < n; r++) {
            if (r == i) continue;
            double f = M[r][i];
            for (int j = 0; j < n; j++) M[r][j] -= f * M[i][j];
            for (int j = 0; j < cols; j++) B[r][j] -= f * B[i][j];
        }
    }
}

static bool minimise(problem_t *pb, float *x) {
    static double A[MAX_PARAMS][MAX_PARAMS], M[MAX_PARAMS][MAX_PARAMS], B[MAX_PARAMS][MAX_PARAMS];
    double g[MAX_PARAMS], damping = 1e-2;
    int n = pb->n_params;
    if (!predict(pb, x, pb->base, -1)) return false;
    double now = cost(pb, x, pb->base);
    for (int round = 0; round < ROUNDS; round++) {
        if (!linearise(pb, x, A, g)) return false;
        bool better = false;
        double gain = 0.0;
        for (int attempt = 0; attempt < 8 && !better; attempt++) {
            memcpy(M, A, sizeof M);
            for (int j = 0; j < n; j++) {
                M[j][j] *= 1.0 + damping;
                B[j][0] = -g[j];
            }
            solve(n, M, B, 1);
            float y[MAX_PARAMS] = {0};
            for (int j = 0; j < n; j++) {
                float d = (float)B[j][0];       /* at most a factor of e */
                y[j] = x[j] + (d > 1.0f ? 1.0f : d < -1.0f ? -1.0f : d);
            }
            if (!predict(pb, y, pb->moved, -1)) return false;
            double c = cost(pb, y, pb->moved);
            if (c < now) {
                better = true;
                gain = now - c;
                now = c;
                memcpy(x, y, sizeof y);
                pred_t **swap = pb->base;
                pb->base = pb->moved;
                pb->moved = swap;
                damping *= 0.2;
            } else {
                damping = damping * 5.0 + 1e-6;
            }
        }
        if (!better || gain < 1e-3 * now) break;
    }
    return true;
}

/* ---- results ---- */

static void typical_miss(const problem_t *pb, pred_t **pred, fit_result_t *out, bool before) {
    double sum[CHANNELS] = {0}, n[CHANNELS] = {0};
    for (int l = 0; l < pb->n_logs; l++) {
        for (int i = 0; i < pb->logs[l].n; i++) {
            float r[CHANNELS];
            misses(&pb->logs[l].o[i], &pred[l][i], r);
            for (int k = 0; k < CHANNELS; k++)
                if (!isnan(r[k])) { sum[k] += (double)(r[k] * r[k]); n[k] += 1.0; }
        }
    }
#define RMS(a, b, sd) (sd * (float)sqrt((sum[a] + sum[b]) / fmax(n[a] + n[b], 1.0)))
    float rpm = RMS(0, 1, SD_RPM), spin = RMS(2, 2, SD_SPIN);
    float volts = RMS(3, 3, SD_VOLTS), accel = RMS(4, 5, SD_ACCEL);
#undef RMS
    if (before) {
        out->rms_before.rpm = rpm;     out->rms_before.spin = spin;
        out->rms_before.volts = volts; out->rms_before.accel = accel;
    } else {
        out->rms.rpm = rpm;     out->rms.spin = spin;
        out->rms.volts = volts; out->rms.accel = accel;
    }
}

/* Drive the plant with a perfect heading and see where it goes. */
float log_fit_slide(const plant_params_t *prm, bool attack) {
    plant_params_t open = *prm;
    open.arena_half_m = 1000.0f;
    plant_t *p = plant_create_params(1, &open);
    if (!p) return NAN;
    app_config_t cfg;
    app_config_default(&cfg);
    app_state_t state = {0};
    app_command_t cmd = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                          .attack = attack };
    float x0 = 0.0f, y0 = 0.0f, x1, y1;
    const int spin_up = 6000, turn = 7000, end = 8600;  /* ticks of 0.5 ms */
    for (int i = 0; i < end; i++) {
        if (i == spin_up) cmd.stick_x = 1.0f;
        if (i == turn) plant_position(p, &x0, &y0);
        heading_estimate_t est = { .heading = plant_true_heading(p),
                                   .omega = plant_true_omega(p) };
        app_motors_t m = app_control_tick(&cfg, &cmd, &est, &state, CONTROL_DT);
        plant_step(p, m.throttle_a, m.throttle_b, CONTROL_DT);
    }
    plant_position(p, &x1, &y1);
    plant_destroy(p);
    return atan2f(y1 - y0, x1 - x0);
}

static void free_predictions(pred_t **p, int n) {
    for (int l = 0; l < n; l++) free(p[l]);
}

bool log_fit(const log_file_t *logs, int n_logs, const plant_params_t *start, fit_result_t *out) {
    *out = (fit_result_t){ .plant = *start };
    if (n_logs < 1 || n_logs > FIT_MAX_LOGS) return false;

    prepared_t prep[FIT_MAX_LOGS] = {{0}};
    pred_t *a[FIT_MAX_LOGS] = {0}, *b[FIT_MAX_LOGS] = {0};
    problem_t pb = { .logs = prep, .n_logs = n_logs, .n_params = FIT_SHARED + n_logs,
                     .start = start, .base = a, .moved = b };
    bool ok = true;
    for (int l = 0; l < n_logs; l++) {
        ok = ok && prepare(&logs[l], &prep[l]);
        a[l] = calloc(logs[l].n_samples + 1u, sizeof(pred_t));
        b[l] = calloc(logs[l].n_samples + 1u, sizeof(pred_t));
        ok = ok && a[l] && b[l];
        out->used_s += prep[l].used_s;
        out->skipped_s += prep[l].skipped_s;
        out->hits += prep[l].hits;
        pb.mid[FIT_SHARED + l] = logf(prep[l].volts0 > 1.0f ? prep[l].volts0 : 1.0f);
        pb.sd[FIT_SHARED + l] = prep[l].rested ? 0.003f : 0.03f;
    }
    for (int j = 0; j < FIT_SHARED; j++) {
        out->v[j].start = j < FIT_PLANT_PARAMS ? *param_of(&out->plant, j)
                        : j == FIT_SPIN_GAIN ? 1.0f : IMU_DELAY_START;
        out->v[j].start_sd = start_sd[j];
        pb.mid[j] = logf(out->v[j].start);
        pb.sd[j] = start_sd[j];
    }

    float x[MAX_PARAMS] = {0};
    memcpy(x, pb.mid, sizeof x);
    ok = ok && out->used_s > 0.5f && predict(&pb, x, pb.base, -1);
    if (ok) typical_miss(&pb, pb.base, out, true);
    ok = ok && minimise(&pb, x);
    static double A[MAX_PARAMS][MAX_PARAMS], inverse[MAX_PARAMS][MAX_PARAMS];
    double g[MAX_PARAMS];
    ok = ok && linearise(&pb, x, A, g);
    if (ok) {
        typical_miss(&pb, pb.base, out, false);
        memset(inverse, 0, sizeof inverse);
        for (int j = 0; j < pb.n_params; j++) inverse[j][j] = 1.0;
        solve(pb.n_params, A, inverse, pb.n_params);
        for (int j = 0; j < FIT_SHARED; j++) {
            out->v[j].value = expf(x[j]);
            out->v[j].sd = (float)sqrt(inverse[j][j]);
            if (j < FIT_PLANT_PARAMS) *param_of(&out->plant, j) = out->v[j].value;
        }
        out->slide_cruise = log_fit_slide(&out->plant, false);
        out->slide_attack = log_fit_slide(&out->plant, true);
    }
    free_predictions(a, n_logs);
    free_predictions(b, n_logs);
    for (int l = 0; l < n_logs; l++) free(prep[l].o);
    return ok;
}

bool log_fit_csv(const char *path, const log_file_t *log, const fit_result_t *fit) {
    prepared_t prep;
    if (!prepare(log, &prep)) return false;
    pred_t *q = calloc(log->n_samples + 1u, sizeof *q);
    float value[FIT_SHARED];
    for (int j = 0; j < FIT_SHARED; j++) value[j] = fit->v[j].value;
    bool ok = q && replay(&prep, &fit->plant, value, prep.volts0, q);
    FILE *f = ok ? fopen(path, "w") : NULL;
    if (f) {
        fprintf(f, "t_s,used,throttle_a,throttle_b,rpm_a,rpm_b,spin_rads,volts,"
                   "fit_rpm_a,fit_rpm_b,fit_spin_rads,fit_volts,"
                   "acc_radial,acc_tangential,fit_acc_radial,fit_acc_tangential\n");
        for (int i = 0; i < prep.n; i++) {
            const obs_t *o = &prep.o[i];
            fprintf(f, "%.5f,%d,%.3f,%.3f,%.0f,%.0f,%.2f,%.3f,%.0f,%.0f,%.2f,%.3f,%.2f,%.2f,%.2f,%.2f\n",
                    (double)o->t, o->use, (double)o->ta, (double)o->tb, (double)o->rpm_a,
                    (double)o->rpm_b, (double)o->spin, (double)o->volts, (double)q[i].rpm_a,
                    (double)q[i].rpm_b, (double)q[i].spin, (double)q[i].volts,
                    (double)o->acc[0], (double)o->acc[1], (double)q[i].acc[0], (double)q[i].acc[1]);
        }
        ok = fclose(f) == 0;
    } else {
        ok = false;
    }
    free(q);
    free(prep.o);
    return ok;
}
