#include "log_sim.h"

#include "app/control_loop.h"
#include "estimation/ekf.h"
#include "estimation/heading_ekf.h"
#include "estimation/imu_convert.h"
#include "estimation/meas_model.h"
#include "safety/fault_log.h"

#include <math.h>
#include <stdlib.h>

#define TICK_S 0.0005f
#define TICK_US 500u
#define REST_S 2.5f
#define COAST_S 25.0f
#define BATT_FILTER 0.01f       /* as safety/battery.c */

/* Stick and attack button against time since arming. */
typedef struct { float until_s, x, y; bool attack; } step_t;
static const step_t recipe[] = {
    { 2.5f,  0,  0, false },    /* spin up */
    { 3.1f,  1,  0, false }, { 3.7f, 0,  1, false },
    { 4.3f, -1,  0, false }, { 4.9f, 0, -1, false },
    { 6.4f,  0,  0, true  },    /* faster */
    { 7.0f,  1,  0, true  }, { 7.6f, -1, 0, true  },
    { 8.0f,  0,  0, false },
};
#define STEPS (sizeof recipe / sizeof recipe[0])

/* Invert imu_samples_to_meas(): find what one count on each axis does. */
static void meas_to_samples(const mat_t *z, imu_sample_t out[IMU_COUNT]) {
    for (int i = 0; i < IMU_COUNT; i++) out[i] = (imu_sample_t){0};
    for (int i = 0; i < IMU_COUNT; i++) {
        int16_t *axes[] = { &out[i].accel_x, &out[i].accel_y, &out[i].gyro_z };
        for (int k = 0; k < (i == IMU_A ? 3 : 2); k++) {
            imu_sample_t probe[IMU_COUNT] = {0};
            int16_t *p[] = { &probe[i].accel_x, &probe[i].accel_y, &probe[i].gyro_z };
            *p[k] = 1;
            mat_t unit;
            imu_samples_to_meas(probe, &unit);
            for (int r = 0; r < MEAS_DIM; r++) {
                float c = mat_get(&unit, r, 0);
                if (c == 0.0f) continue;
                float n = roundf(mat_get(z, r, 0) / c);
                *axes[k] = (int16_t)(n > 32767.0f ? 32767.0f : n < -32768.0f ? -32768.0f : n);
            }
        }
    }
}

bool log_sim_session(const plant_params_t *params, uint64_t seed, bool test_rate,
                     float spin_gain_error, log_file_t *out) {
    plant_params_t prm = *params;
    prm.arena_half_m = 50.0f;           /* the recipe stays clear of walls */
    plant_t *p = plant_create_params(seed, &prm);
    if (!p) return false;
    plant_synth(p)->enable_nonlinearity = false;
    plant_synth(p)->accel_gain_error = 2.0f * spin_gain_error;

    app_config_t cfg;
    app_config_default(&cfg);
    cfg.spin_dir = prm.spin_dir;
    app_state_t state = {0};
    ekf_t ekf;
    ekf_init(&ekf, 0.0f);
    fault_log_init();

    float volts = plant_battery_volts(p);
    float arm_s = REST_S, disarm_s = REST_S + recipe[STEPS - 1].until_s;
    size_t step = 0;
    bool was_armed = false;
    for (uint32_t i = 0; (float)i * TICK_S < disarm_s + COAST_S; i++) {
        uint32_t now_us = i * TICK_US, now_ms = now_us / 1000u;
        float t = (float)i * TICK_S;
        mat_t z;
        imu_sample_t raw[IMU_COUNT];
        plant_read_imu(p, &z, TICK_S);
        meas_to_samples(&z, raw);
        imu_samples_to_meas(raw, &z);
        heading_estimate_t est = heading_ekf_step(&ekf, &z, TICK_S);

        app_command_t cmd = { .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH };
        cmd.armed = t >= arm_s && t < disarm_s;
        if (cmd.armed) {
            while (step + 1 < STEPS && t - arm_s >= recipe[step].until_s) step++;
            cmd.stick_x = recipe[step].x;
            cmd.stick_y = recipe[step].y;
            cmd.attack = recipe[step].attack;
        }
        if (cmd.armed != was_armed)
            fault_log_event(now_ms, cmd.armed ? EVT_ARM : EVT_DISARM, (uint16_t)cmd.mode);
        was_armed = cmd.armed;

        app_motors_t m = app_control_tick(&cfg, &cmd, &est, &state, TICK_S);
        volts += BATT_FILTER * (plant_battery_volts(p) - volts);
        fault_log_set_armed(cmd.armed, now_ms);
        if (fault_log_due(now_us, now_ms, test_rate)) {
            float a, b;
            plant_wheel_rpm(p, &a, &b);
            fault_record_t rec = log_pack(&(log_inputs_t){
                .now_us = now_us, .est = &est, .raw = raw, .cmd = &cmd, .motors = &m,
                .rpm_a = (uint16_t)log_quant(a, 1.0f, 0, 65535),
                .rpm_b = (uint16_t)log_quant(b, 1.0f, 0, 65535),
                .batt_mv = (uint16_t)(volts * 1000.0f) });
            fault_log_sample(&rec);
        }
        plant_step(p, m.throttle_a, m.throttle_b, TICK_S);
        if (t > disarm_s + 0.5f && fabsf(plant_true_omega(p)) < 1.0f) break;
    }
    plant_destroy(p);

    uint32_t first, end;
    fault_log_session_take(&first, &end);
    *out = (log_file_t){ .n_samples = end - first, .n_events = fault_log_events_stored() };
    out->samples = calloc(out->n_samples + 1u, sizeof *out->samples);
    out->events = calloc(out->n_events + 1u, sizeof *out->events);
    if (!out->samples || !out->events) { log_file_free(out); return false; }
    for (uint32_t i = 0; i < out->n_samples; i++) fault_log_get_sample(first + i, &out->samples[i]);
    for (uint32_t i = 0; i < out->n_events; i++) fault_log_get_event(i, &out->events[i]);
    return true;
}
