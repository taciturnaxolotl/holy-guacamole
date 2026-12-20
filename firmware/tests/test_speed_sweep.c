#include "test_assert.h"

#include "estimation/ekf.h"
#include "estimation/heading_ekf.h"
#include "estimation/imu_geom.h"
#include "app/control_loop.h"
#include "plant.h"

#include <math.h>

/*
 * Speed sweep: closed-loop heading/omega tracking error vs spin rate,
 * with the gyro railed above ~670 rpm as on real hardware. Prints a table
 * so estimator/cadence changes can be compared at the target speeds.
 */

#define DT 0.001f
#define RPM(w) ((w) * 60.0f / (2.0f * (float)M_PI))

static float wrap_err(float a) {
    while (a > (float)M_PI)  a -= 2.0f * (float)M_PI;
    while (a < -(float)M_PI) a += 2.0f * (float)M_PI;
    return a;
}

typedef struct {
    float omega_rms_pct;   /* RMS omega error, % of true omega */
    float heading_max_deg; /* max heading drift from initial offset, deg */
    float phase_lag_deg;   /* mean (true - est) heading lag at sample time, deg */
    float act_lag_deg;     /* mean lag vs mid-tick true heading (actuation), deg */
    float drift_dir_err_deg; /* mean |velocity direction - commanded| in DRIFT, deg */
} sweep_result_t;

/* Optional control-side extrapolation: advance the estimate to "now"
 * using its omega, modelling a faster sensor cadence / fresher heading. */
#ifndef EXTRAP_US
#define EXTRAP_US 0
#endif

static sweep_result_t run_at(float target_w, float secs, bool nonlinearity) {
    plant_t *p = plant_create(0x5EEED);
    plant_synth(p)->enable_nonlinearity = nonlinearity;
    ekf_t e; ekf_init(&e, 0.0f);
    app_config_t cfg; app_config_default(&cfg);
    app_state_t state = {0};

    /* Spin up open-loop to roughly the target, then hold with the PID. */
    app_command_t cmd = {0};
    cmd.armed = true; cmd.mode = DRIVE_MODE_SPIN; cmd.base = 0.44f;
    for (int i = 0; i < 2000; i++) {
        mat_t z; plant_read_imu(p, &z, DT);
        heading_estimate_t est = heading_ekf_step(&e, &z, DT);
        app_motors_t m = app_control_tick(&cfg, &cmd, &est, &state, DT);
        plant_step(p, m.throttle_a, m.throttle_b, DT);
    }
    /* Trim base throttle toward the target speed by scaling. */
    float w_now = plant_true_omega(p);
    cmd.base *= target_w / (w_now > 1.0f ? w_now : 1.0f);
    if (cmd.base > 1.0f) cmd.base = 1.0f;

    /* Settle, then measure. */
    heading_estimate_t est = {0};
    for (int i = 0; i < 1000; i++) {
        mat_t z; plant_read_imu(p, &z, DT);
        est = heading_ekf_step(&e, &z, DT);
        app_motors_t m = app_control_tick(&cfg, &cmd, &est, &state, DT);
        plant_step(p, m.throttle_a, m.throttle_b, DT);
    }

    float err0 = wrap_err(est.heading - plant_true_heading(p));
    float sum_sq = 0.0f; float max_drift = 0.0f; float lag_sum = 0.0f; float act_lag_sum = 0.0f; int n = 0;
    int steps = (int)(secs / DT);
    for (int i = 0; i < steps; i++) {
        mat_t z; plant_read_imu(p, &z, DT);
        est = heading_ekf_step(&e, &z, DT);
        heading_estimate_t used = est;
        if (EXTRAP_US > 0) {
            used.heading += est.omega * ((float)EXTRAP_US * 1e-6f);
            while (used.heading >= 2.0f * (float)M_PI) used.heading -= 2.0f * (float)M_PI;
            while (used.heading < 0.0f) used.heading += 2.0f * (float)M_PI;
        }
        float h_before = plant_true_heading(p);
        float w_before = plant_true_omega(p);
        app_motors_t m = app_control_tick(&cfg, &cmd, &used, &state, DT);
        plant_step(p, m.throttle_a, m.throttle_b, DT);
        float rel = (est.omega - w_before) / (fabsf(w_before) > 1.0f ? fabsf(w_before) : 1.0f);
        sum_sq += rel * rel; n++;
        float d = wrap_err(wrap_err(est.heading - h_before) - err0);
        if (fabsf(d) > max_drift) max_drift = fabsf(d);
        lag_sum += wrap_err(h_before - est.heading);
        act_lag_sum += wrap_err((h_before + w_before * DT * 0.5f) - used.heading);
    }
    /* Drift-direction check without walls: pin the body at the arena centre
     * every tick but keep its velocity, so only thrust direction is scored. */
    float cruise_rpm = RPM(plant_true_omega(p));
    (void)cruise_rpm;
    app_command_t dcmd = {0};
    dcmd.armed = true; dcmd.mode = DRIVE_MODE_DRIFT; dcmd.base = cmd.base;
    dcmd.speed = SPEED_HIGH; dcmd.stick_x = 1.0f; dcmd.stick_y = 0.0f;
    float dir_sum = 0.0f; int dn = 0;
    plant_set_pose(p, 0.0f, 0.0f, 0.0f, 0.0f);
    float px = 0.0f, py = 0.0f;
    for (int i = 0; i < 2000; i++) {
        mat_t z; plant_read_imu(p, &z, DT);
        est = heading_ekf_step(&e, &z, DT);
        heading_estimate_t used = est;
        if (EXTRAP_US > 0) {
            used.heading += est.omega * ((float)EXTRAP_US * 1e-6f);
            while (used.heading >= 2.0f * (float)M_PI) used.heading -= 2.0f * (float)M_PI;
            while (used.heading < 0.0f) used.heading += 2.0f * (float)M_PI;
        }
        app_motors_t m = app_control_tick(&cfg, &dcmd, &used, &state, DT);
        plant_step(p, m.throttle_a, m.throttle_b, DT);
        float x, y; plant_position(p, &x, &y);
        float vx = (x - px) / DT, vy = (y - py) / DT;
        px = x; py = y;
        plant_set_pose(p, 0.0f, 0.0f, vx, vy);
        px = 0.0f; py = 0.0f;
        if (i > 200 && vx*vx + vy*vy > 0.005f) {
            dir_sum += fabsf(wrap_err(atan2f(vy, vx))); dn++;
        }
    }

    sweep_result_t r;
    r.drift_dir_err_deg = dn ? (dir_sum / (float)dn) * 180.0f / (float)M_PI : 0.0f;
    r.omega_rms_pct = 100.0f * sqrtf(sum_sq / (float)n);
    r.heading_max_deg = max_drift * 180.0f / (float)M_PI;
    r.phase_lag_deg = (lag_sum / (float)n) * 180.0f / (float)M_PI;
    r.act_lag_deg = (act_lag_sum / (float)n) * 180.0f / (float)M_PI;
    printf("  %6.0f rpm: omega RMS %5.2f%%  hdg drift %6.2f deg  lag %+6.2f deg  act-lag %+6.2f deg  drift-dir %6.2f deg\n",
           (double)cruise_rpm,
           (double)r.omega_rms_pct, (double)r.heading_max_deg,
           (double)r.phase_lag_deg, (double)r.act_lag_deg, (double)r.drift_dir_err_deg);
    plant_destroy(p);
    return r;
}

static void sweep(void) {
    const float targets[] = { 100.0f, 200.0f, 300.0f, 418.9f };  /* ~955..4000 rpm */
    printf("\n=== calibrated sensor ===\n");
    for (unsigned i = 0; i < sizeof(targets)/sizeof(targets[0]); i++)
        run_at(targets[i], 3.0f, false);
    printf("=== raw sensor (nonlinearity on, no cal) ===\n");
    for (unsigned i = 0; i < sizeof(targets)/sizeof(targets[0]); i++)
        run_at(targets[i], 3.0f, true);
}

int main(void) {
    RUN_TEST(sweep);
    return test_report();
}
