#include "control_loop.h"

#include "control/pid.h"

#include <math.h>

/* PID state is module-level runtime state, not config. This keeps the
 * shared config struct clean (serializable, no mutable state) and
 * prevents callers from reaching into PID internals. */
static pid_t rpm_pid;

/* dt guard: if timestep is outside this band, fall back to CONTROL_DT. */
#define DT_MIN 0.0f
#define DT_MAX 0.1f

/* Drift authority given up per unit of throttle that grip control holds back. */
#define GRIP_AUTHORITY_SLOPE 2.0f

/* How far the body turns between commanding a throttle and feeling the
 * thrust: the first-order ESC/motor lag, plus half a control period because
 * each command is held until the next one. Signed with omega. */
static float drive_lead(const app_config_t *cfg, float omega, float dt) {
    return atanf(omega * cfg->esc_tau_s) + 0.5f * omega * dt;
}

/* Grip control: hold back the spin throttle, and the drift authority on top
 * of it, while the robot is much slower than the throttle asks for. */
static void grip_limit(const app_config_t *cfg, float margin, float omega,
                       float *base, float *authority) {
    if (margin <= 0.0f) return;
    float most = fabsf(omega) / cfg->omega_free + margin;
    if (*base <= most) return;
    float cap = cfg->max_authority - GRIP_AUTHORITY_SLOPE * (*base - most);
    if (cap < margin) cap = margin;
    if (*authority > cap) *authority = cap;
    *base = most;
}

void app_creep_clear(app_state_t *state) {
    state->creep = state->creep_s = state->creep_turned = state->creep_trimmed = 0.0f;
    state->creep_lessons = 0;
    state->creep_known = state->trimming = false;
}

/* Learn the creep from what the driver has just trimmed, rad, and cancel it. */
static void creep_step(app_state_t *state, float omega, float trimmed, float dt) {
    if (fabsf(omega) < CREEP_MIN_OMEGA) {
        state->creep_known = state->trimming = false;
        return;
    }
    state->heading_trim += state->creep * omega * dt;
    state->creep_s += dt;
    state->creep_turned += omega * dt;
    state->creep_trimmed += trimmed;
    bool done = false;
    if (trimmed != 0.0f) {
        state->trimming = true;
        state->trim_quiet_s = 0.0f;
        done = state->creep_known && state->creep_s > CREEP_HELD_S;
    } else if (state->trimming) {
        state->trim_quiet_s += dt;
        done = state->trim_quiet_s > CREEP_QUIET_S;
        if (done) state->trimming = false;
    }
    if (!done || (state->creep_known && state->creep_s < CREEP_LESSON_S)) return;
    float error = state->creep_trimmed / state->creep_turned;
    if (state->creep_known && fabsf(error) < CREEP_FAST) {
        float gain = 1.0f / (float)(1 + state->creep_lessons);
        if (gain < CREEP_GAIN_MIN) gain = CREEP_GAIN_MIN;
        else state->creep_lessons++;
        float creep = state->creep + gain * error;
        state->creep = creep > CREEP_MOST ? CREEP_MOST : creep < -CREEP_MOST ? -CREEP_MOST : creep;
    }
    state->creep_known = true;
    state->creep_s = state->creep_turned = state->creep_trimmed = 0.0f;
}

void app_turned_over(app_state_t *state) {
    state->upside_down = !state->upside_down;
    state->heading_trim = -state->heading_trim;
}

void app_state_step(app_state_t *state, const app_config_t *cfg,
                    const heading_estimate_t *est, float trim_stick, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;

    float forwards = cfg->spin_dir * (state->upside_down ? -est->omega : est->omega);
    if (forwards > -FLIP_OMEGA_RADS) {
        state->spin_against_s = 0.0f;
    } else {
        state->spin_against_s += dt;
        if (state->spin_against_s >= FLIP_CONFIRM_S) {
            app_turned_over(state);
            state->spin_against_s = 0.0f;
        }
    }

    float turn = trim_stick * TRIM_RATE * dt;
    float trimmed = state->upside_down ? turn : -turn;
    state->heading_trim += trimmed;
    if (cfg->learn_creep) creep_step(state, est->omega, trimmed, dt);
}

void app_wheels_step(app_state_t *state, const app_config_t *cfg,
                     const heading_estimate_t *est, float wheel_rpm, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;

    float spin = fabsf(est->omega), excess = 0.0f;
    if (wheel_rpm > 0.0f && spin > WHEELS_MIN_OMEGA) {
        excess = wheel_rpm / (cfg->wheel_per_body * spin * RAD_S_TO_RPM) - 1.0f;
    }
    state->wheel_excess += (excess - state->wheel_excess) * dt / (WHEELS_SMOOTH_S + dt);

    if (cfg->steer_slip_max > 0.0f && state->wheel_excess > cfg->steer_slip_max) {
        state->no_steer_s = WHEELS_HOLD_S;
    } else if (state->no_steer_s > 0.0f) {
        state->no_steer_s -= dt;
    }
}

void app_wobble_step(app_state_t *state, const app_config_t *cfg,
                     const heading_estimate_t *est, float gyro_x, float gyro_y, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;

    float swing = 0.0f;
    state->rock_x = state->rock_y = 0.0f;
    if (fabsf(est->omega) > WOBBLE_MIN_OMEGA) {
        float x = gyro_x / est->omega, y = gyro_y / est->omega;
        swing = hypotf(x - state->lean_x, y - state->lean_y);
        state->rock_x = gyro_x - state->lean_x * est->omega;
        state->rock_y = gyro_y - state->lean_y * est->omega;
        float k = dt / (WOBBLE_STEADY_S + dt);
        state->lean_x += (x - state->lean_x) * k;
        state->lean_y += (y - state->lean_y) * k;
    }
    state->wobble += (swing - state->wobble) * dt / (WOBBLE_SMOOTH_S + dt);

    if (cfg->wobble_max <= 0.0f || state->wobble < WOBBLE_CALM * cfg->wobble_max) {
        state->wobbling = false;
        state->wobbled_s = 0.0f;
    } else if (state->wobbling) {
        state->wobbled_s += dt;
        if (state->wobbled_s >= WOBBLE_MAX_S) state->wobbling = false;
    } else if (state->wobble > cfg->wobble_max && state->wobbled_s < WOBBLE_MAX_S) {
        state->wobbling = true;
    }
}

/* The speed the switches ask for, in rpm; 0 leaves it to the analog throttle. */
static float asked_rpm(const app_config_t *cfg, const app_command_t *cmd) {
    if (cmd->attack) return cfg->rpm_attack;
    switch (cmd->speed) {
        case SPEED_LOW:  return cfg->rpm_low;
        case SPEED_MED:  return cfg->rpm_med;
        case SPEED_HIGH: return cfg->rpm_high;
        case SPEED_OFF:
        default:         return 0.0f;
    }
}

/* The throttle for that when nothing regulates speed. */
static float open_throttle(const app_config_t *cfg, const app_command_t *cmd) {
    float rpm = asked_rpm(cfg, cmd);
    if (rpm <= 0.0f) return cmd->base;
    /* rpm_attack / target_rpm_max is full throttle, so the attack level gets
     * its own ceiling. */
    float most = cmd->attack ? cfg->attack_throttle_max : 1.0f;
    float base = rpm / cfg->target_rpm_max;
    return base < most ? base : most;
}

void app_hold_step(app_state_t *state, const app_config_t *cfg,
                   const app_command_t *cmd, const heading_estimate_t *est, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;
    if (cfg->hold_below <= 0.0f || !cmd->armed || cmd->mode != DRIVE_MODE_DRIFT) {
        state->holding = false;
        state->held_s = 0.0f;
        return;
    }
    float rpm = asked_rpm(cfg, cmd);
    float full = cfg->pid_enabled && rpm > 0.0f ? rpm / RAD_S_TO_RPM
                                                : open_throttle(cfg, cmd) * cfg->omega_free;
    float spin = fabsf(est->omega);
    if (spin >= cfg->hold_until * full) {
        state->holding = false;
        state->held_s = 0.0f;
    } else if (state->holding) {
        state->held_s += dt;
        if (state->held_s >= HOLD_MAX_S) state->holding = false;
    } else if (spin < cfg->hold_below * full && state->held_s < HOLD_MAX_S) {
        state->holding = true;
    }
}

void app_jam_step(app_state_t *state, const app_config_t *cfg,
                  const app_command_t *cmd, const heading_estimate_t *est, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;
    float spin = fabsf(est->omega);
    bool told = cmd->armed && cmd->mode != DRIVE_MODE_STOP && open_throttle(cfg, cmd) > 0.0f;
    if (!cfg->shake || !told || (state->jammed_s < JAM_WAIT_S && spin >= JAM_OMEGA)) {
        state->jammed_s = state->freed_s = 0.0f;
        return;
    }
    state->jammed_s += dt;
    state->freed_s = spin > FREE_OMEGA ? state->freed_s + dt : 0.0f;
    if (state->freed_s >= FREE_S) state->jammed_s = state->freed_s = 0.0f;
}

/* Rock from wheel to wheel, then push with both. The resting wheel brakes, which twists
 * the robot back: a throttle of zero would let it run on. */
static app_motors_t shake(float t) {
    app_motors_t out = { SHAKE_THROTTLE, SHAKE_THROTTLE };
    if (fmodf(t, 2.0f * SHAKE_ROCK_S) >= SHAKE_ROCK_S) return out;
    if (fmodf(t, 2.0f * SHAKE_SWAP_S) < SHAKE_SWAP_S) out.throttle_b = SHAKE_BRAKE;
    else out.throttle_a = SHAKE_BRAKE;
    return out;
}

/* Drive the wheels against each other to oppose the rocking about the axle, looking
 * ahead by the same lag as the steering. The two rates are a quarter turn apart,
 * so the second says where the first is going. */
static float rock_push(const app_config_t *cfg, const app_state_t *state, float lead) {
    float push = cfg->rock_damp * (state->rock_x * cosf(lead) - state->rock_y * sinf(lead));
    float most = cfg->rock_most;
    return push > most ? most : push < -most ? -most : push;
}

static float unit(float v) {
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

/* Steer no harder than the spin can hold the robot flat. */
static void flat_limit(const app_config_t *cfg, float omega, float *authority) {
    if (cfg->steer_flat_rpm <= 0.0f) return;
    float share = fabsf(omega) * RAD_S_TO_RPM / cfg->steer_flat_rpm;
    float cap = cfg->max_authority * share * share * share;
    if (*authority > cap) *authority = cap;
}

app_motors_t app_control_tick(const app_config_t *cfg, const app_command_t *cmd,
                              const heading_estimate_t *est,
                              const app_state_t *state, float dt) {
    app_motors_t out;

    if (dt <= DT_MIN || dt > DT_MAX) dt = CONTROL_DT;

    /* Mode gate: STOP = all motors off regardless of anything else. */
    if (!cmd->armed || cmd->mode == DRIVE_MODE_STOP) {
        pid_reset(&rpm_pid);
        out.throttle_a = 0.0f;
        out.throttle_b = 0.0f;
        return out;
    }

    if (state->jammed_s >= JAM_WAIT_S) {
        pid_reset(&rpm_pid);
        return shake(state->jammed_s - JAM_WAIT_S);
    }

    float target_rpm = asked_rpm(cfg, cmd);
    float base;
    if (target_rpm > 0.0f && cfg->pid_enabled) {
        float current_rpm = fabsf(est->omega) * RAD_S_TO_RPM;
        base = pid_compute(&rpm_pid, target_rpm, current_rpm, dt);
    } else {
        base = open_throttle(cfg, cmd);
    }

    /* On its back the robot's own idea of the arena is a mirror image. */
    float mirror = state->upside_down ? -1.0f : 1.0f;
    float authority, phi;
    drift_from_stick(cmd->stick_x, mirror * cmd->stick_y, cfg->max_authority,
                     &authority, &phi);
    if (state->no_steer_s > 0.0f || state->holding || state->wobbling) authority = 0.0f;
    float margin = cfg->slip_margin;
    if (state->wobbling && (margin <= 0.0f || margin > cfg->wobble_slip)) margin = cfg->wobble_slip;
    grip_limit(cfg, margin, est->omega, &base, &authority);
    flat_limit(cfg, est->omega, &authority);

    /* Spin-only mode: equal throttle, no drift. */
    if (cmd->mode == DRIVE_MODE_SPIN) {
        out.throttle_a = base;
        out.throttle_b = base;
        return out;
    }

    /* Drift mode. */
    float heading = est->heading - state->heading_trim;
    /* The slide is towards the spin, whichever way that is. */
    phi -= mirror * cfg->spin_dir * cfg->drift_phase + drive_lead(cfg, est->omega, dt);
    drift_throttles_t d = drift_compute(heading, base, authority, phi, cfg->mod_mode);
    /* Not when asked to coast. */
    float rock = base > 0.0f ? rock_push(cfg, state, drive_lead(cfg, est->omega, dt)) : 0.0f;
    out.throttle_a = unit(d.a + rock);
    out.throttle_b = unit(d.b - rock);
    /* All of that is for motors that turn the robot counter-clockwise. Reversed,
     * each wheel pushes and twists the other way, so they trade places. */
    if (cfg->spin_dir < 0.0f) {
        out = (app_motors_t){ .throttle_a = out.throttle_b, .throttle_b = out.throttle_a };
    }
    return out;
}

void app_config_default(app_config_t *cfg) {
    cfg->max_authority = 0.5f;
    cfg->drift_phase = 0.0f;
    cfg->esc_tau_s = 0.003f;
    cfg->pid_enabled = false;
    cfg->target_rpm_max = 4250.0f;
    cfg->slip_margin = 0.0f;
    cfg->omega_free = 510.0f;
    cfg->spin_dir = SPIN_CCW;
    cfg->steer_slip_max = 0.0f;
    cfg->steer_flat_rpm = 0.0f;
    cfg->wheel_per_body = 2.74f;
    cfg->wobble_max = 0.0f;
    cfg->wobble_slip = 0.10f;
    cfg->rock_damp = 0.0f;
    cfg->rock_most = 0.3f;
    cfg->shake = false;
    cfg->learn_creep = true;
    cfg->follow_tilt = true;
    cfg->tricks = false;
    cfg->hold_below = 0.0f;
    cfg->hold_until = 0.62f;
    cfg->mod_mode = DRIFT_DEFAULT_MODE;
    cfg->rpm_low = 1000.0f;
    cfg->rpm_med = 2000.0f;
    cfg->rpm_high = 2750.0f;
    cfg->rpm_attack = 4250.0f;
    cfg->attack_throttle_max = 0.75f;
    pid_init(&rpm_pid, 0.002f, 0.001f, 0.0f, 0.0f, 1.0f);
}
