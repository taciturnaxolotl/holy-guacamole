#include "app/tricks.h"

#include <math.h>

#include "math/angle.h"

/* Slow braking: the least throttle an ESC acts on. At zero it lets go of the motor
 * and the robot coasts for seconds. */
#define BRAKE 0.002f

/* The coin. Rocking is damping (rock_damp) turned round, so that it grows. */
#define COIN_FROM_RPM  700.0f
#define COIN_ROCK_GAIN 0.1f
#define COIN_ROCK_MOST 0.6f
#define COIN_KICK_S    0.1f     /* steering starts the rocking: any longer and it drives off */
#define COIN_ROCK_MIN_S 0.05f
#define COIN_ROCK_MAX_S 1.8f
#define COIN_DRIFT     0.35f    /* rad: it slides this far round from where it steers */
#define COIN_OVER      0.0f     /* of COIN_FROM_RPM, still turning about its own axis */
#define COIN_STAND_MAX_S 60.0f
#define COIN_LIE_S     6.0f     /* lying down again takes no longer than this */
#define COIN_FELL_RPM  550.0f   /* on its rim it hardly turns about its own axis: this is */
#define COIN_FELL_S    0.15f    /* lying down again, once it has lasted this long */
#define COIN_FLAT_RPM  1500.0f  /* turning about its own axis this fast, it lies flat */

/* The hop. Too little spin and it tips over instead of coming down flat. */
#define HOP_FROM_RPM   2600.0f
#define HOP_FLICK_S    0.4f     /* the mode switch goes to SPIN and back within this */
#define HOP_KICK_S     0.03f
#define HOP_ROCK_S     0.27f
#define HOP_LAND_S     0.35f
#define HOP_ROCK_GAIN  0.03f
#define HOP_LAND_GAIN  0.005f

/* Coming down off the rim to drive. */
#define FALL_EDGE_RADS 15.0f    /* turning about an axis in its own plane: not lying flat, */
#define FALL_EDGE_PART 0.2f     /* unless that is only a little of a fast spin */
#define FALL_FLAT_S    0.15f
#define FALL_SLOW_S    0.4f     /* the wheels are up to speed by then, and push no more */
#define FALL_PUSH_S    4.0f     /* then leave it to friction, and the motors to cool */

/* The car. Throttles are fractions of full. */
#define CAR_SPEED      2.5f     /* m/s at full stick */
#define CAR_ACCEL      6.0f     /* m/s^2 */
#define CAR_PUSH       0.055f   /* the extra throttle for that */
#define WHEEL_OUT_M    0.0575f  /* from the middle to each wheel */
#define CAR_TURN_RATE  6.0f     /* rad/s, the fastest it turns to face the stick */
#define CAR_TURN_GAIN  8.0f     /* rad/s for each rad it is off */
#define CAR_RATE_GAIN  0.04f    /* throttle for each rad/s it is off */
#define CAR_TURN_MOST  0.3f
#define CAR_SLOW_RADS  4.0f     /* let go of the motors below this spin */
#define CAR_RUNAWAY    20.0f    /* rad/s: this is spinning, not driving */
#define CAR_RUNAWAY_S  0.1f
/* Blocked: a wheel turns much slower than the speed asked for. Then shove. */
#define CAR_BLOCKED    0.6f     /* of the wheel speed asked for */
#define CAR_BLOCKED_MPS 0.4f    /* asked for, at least */
#define CAR_BLOCKED_S  0.1f
#define CAR_SHOVE      0.75f
#define CAR_SHOVE_S    0.4f     /* for this long after it last was */
#define CAR_SHOVE_MAX_S 2.0f    /* then rest the motors, which hardly turn, */
#define CAR_REST_S     0.5f     /* for this long */
#define WHEEL_R_M      0.0205f
#define CAR_BEHIND     1.75f    /* rad: a stick this far off the front means backwards */
#define CAR_BRAKE_MAX_S 1.5f
/* The slowest an ESC can report is still 0.4 m/s, and with the motors off it would roll on
 * at that. So keep braking for this long after they read as stopped. */
#define CAR_BRAKE_HOLD_S 0.15f
#define CAR_CHECK_S    0.6f
#define CAR_CHECK_RADS 25.0f
#define CAR_CHECK_HELD_RPM 700.0f  /* a wheel this slow by then is being held, not reversed */

/* Gravity: lying on its back accel_z reads 2 g less than the right way up. */
#define GRAVITY_MS2    9.81f
#define SIDE_STILL_RADS 0.25f
#define SIDE_CALM_RADS 25.0f    /* turning faster than this, gravity is hard to tell */
#define SIDE_SMOOTH_S  0.02f
#define SIDE_CONFIRM_S 0.04f

/* A stopped motor reads about 130 rpm, the slowest its telemetry can say. */
#define STOPPED_RPM  140.0f
#define STOPPED_RADS 3.0f
#define STOPPED_S    0.06f
#define STOPPING_MAX_S 6.0f
#define ESC_FRAMES   12
#define RESTORE_TRIES 3
#define ESC_REMIND_S 0.5f

static void enter(tricks_t *t, trick_phase_t phase) {
    t->phase = phase;
    t->phase_s = t->still_s = t->wrong_s = 0.0f;
    t->blocked_s = t->shove_s = t->shoved_s = t->rest_s = 0.0f;
    t->frames = 0;
}

static float clamp(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* True once both wheels and the robot have stood still for a moment. */
static bool stopped(tricks_t *t, const heading_estimate_t *est, const trick_sense_t *s, float dt) {
    bool still = s->rpm_a >= 0.0f && s->rpm_b >= 0.0f && s->rpm_a < STOPPED_RPM &&
                 s->rpm_b < STOPPED_RPM && fabsf(est->omega) < STOPPED_RADS;
    t->still_s = still ? t->still_s + dt : 0.0f;
    return t->still_s >= STOPPED_S;
}

/* +1 when the motors, both turning as usual, turn the robot counter-clockwise in its
 * own frame. */
static float usual_turn(const app_config_t *cfg, const app_state_t *state) {
    return state->upside_down ? -cfg->spin_dir : cfg->spin_dir;
}

/* Where the stick points, in the frame of the heading. False if it is let go.
 * On its back the heading counts the other way round from the same light, which the
 * driver keeps on the far side: that mirrors left and right. app_control_tick() mirrors
 * far and near instead, because there the wheels push the other way as well. */
static bool stick_aim(const app_command_t *cmd, const app_state_t *state, float *aim) {
    float x = state->upside_down ? -cmd->stick_x : cmd->stick_x;
    if (hypotf(x, cmd->stick_y) < 0.15f) return false;
    *aim = atan2f(cmd->stick_y, x);
    return true;
}

/* Rock itself over. rock_damp needs drift mode; it is made to steer at full, so that
 * the rocking has something to start from: where the stick points, if it is held. */
static app_motors_t coin_rock(const tricks_t *t, const app_config_t *cfg, const app_command_t *cmd,
                              const heading_estimate_t *est,
                              const app_state_t *state, float dt) {
    app_config_t c = *cfg;
    app_state_t s = *state;
    app_command_t go = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                         .attack = true, .stick_x = 1.0f };
    float r = hypotf(cmd->stick_x, cmd->stick_y);
    if (r > 0.15f) {
        float way = atan2f(cmd->stick_y, cmd->stick_x) + cfg->spin_dir * COIN_DRIFT;
        if (state->upside_down) way += (float)M_PI;     /* it goes the other way on its back */
        go.stick_x = cosf(way);
        go.stick_y = sinf(way);
    }
    if (t->phase_s > COIN_KICK_S) go.stick_x = go.stick_y = 0.0f;
    c.rock_damp = -COIN_ROCK_GAIN;
    c.rock_most = COIN_ROCK_MOST;
    c.slip_margin = c.steer_flat_rpm = 0.0f;
    s.no_steer_s = 0.0f;
    s.wobbling = s.holding = false;
    return app_control_tick(&c, &go, est, &s, dt);
}

/* Up on the rim it needs only to be driven round, gently, and kept from rocking. */
static app_motors_t coin_stand(const app_config_t *cfg, const heading_estimate_t *est,
                               const app_state_t *state, float dt) {
    app_config_t c = *cfg;
    app_command_t go = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH,
                         .attack = true };
    c.rock_damp = 0.005f;
    c.slip_margin = 0.18f;
    return app_control_tick(&c, &go, est, state, dt);
}

static app_motors_t hop(const tricks_t *t, const app_config_t *cfg, const heading_estimate_t *est,
                        const app_state_t *state, float dt) {
    app_config_t c = *cfg;
    app_state_t s = *state;
    app_command_t go = { .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH, .attack = true };
    if (t->phase == HOP_KICK) {
        go.stick_x = t->hop_x;
        go.stick_y = t->hop_y;
        c.steer_flat_rpm = 0.0f;
    }
    c.rock_damp = t->phase == HOP_ROCK ? -HOP_ROCK_GAIN : HOP_LAND_GAIN;
    s.no_steer_s = 0.0f;
    s.wobbling = s.holding = false;
    return app_control_tick(&c, &go, est, &s, dt);
}

/* The mode switch flicked from DRIFT to SPIN and back. */
static bool flicked(tricks_t *t, drive_mode_t mode, float dt) {
    bool back = false;
    if (mode == DRIVE_MODE_SPIN && t->was == DRIVE_MODE_DRIFT) t->flick_s = 0.0f;
    else if (mode == DRIVE_MODE_SPIN && t->flick_s >= 0.0f) {
        t->flick_s += dt;
        if (t->flick_s > HOP_FLICK_S) t->flick_s = -1.0f;
    } else {
        back = mode == DRIVE_MODE_DRIFT && t->was == DRIVE_MODE_SPIN && t->flick_s >= 0.0f;
        t->flick_s = -1.0f;
    }
    t->was = mode;
    return back;
}

static bool lies_flat(const trick_sense_t *s) {
    float edge = hypotf(s->gyro_x, s->gyro_y);
    return edge < FALL_EDGE_RADS || edge < FALL_EDGE_PART * fabsf(s->gyro_z);
}

/* Off the rim. Up there the wheels are clear of the floor and turn about the same upright
 * axle as the robot. Speeding one up and braking the other twists the robot the other way:
 * first against its spin, then to rock it off its edge. The second half is what worked best
 * of several in the simulator. */
static app_motors_t car_fall(const tricks_t *t, const app_config_t *cfg, const trick_sense_t *s) {
    if (t->phase_s > FALL_PUSH_S || lies_flat(s)) return (app_motors_t){ BRAKE, BRAKE };
    bool about_axle = fabsf(s->gyro_x) > fabsf(s->gyro_y);
    bool a = t->phase_s < FALL_SLOW_S && about_axle ? s->gyro_x < 0.0f
                                                    : s->gyro_y * s->gyro_z < 0.0f;
    /* Spinning the other way, each motor turns the other way too. */
    if (cfg->spin_dir > 0.0f) a = !a;
    return (app_motors_t){ a ? 1.0f : BRAKE, a ? BRAKE : 1.0f };
}

/* Which way the robot's +y points, in the frame of the heading. */
static float y_way(const heading_estimate_t *est, const app_state_t *state) {
    return est->heading - state->heading_trim + 0.5f * (float)M_PI;
}

/* The way its front points: +y or -y. */
static float front(const tricks_t *t, const heading_estimate_t *est, const app_state_t *state) {
    return y_way(est, state) + (t->ahead < 0.0f ? (float)M_PI : 0.0f);
}

/* Reversing motor A or B gives two opposite ways to be going forwards. Take the one
 * nearer to the stick, so that it never has to turn more than a quarter. */
static int which_to_reverse(tricks_t *t, const app_config_t *cfg, const app_command_t *cmd,
                            const heading_estimate_t *est, const app_state_t *state) {
    t->aim = y_way(est, state);
    stick_aim(cmd, state, &t->aim);
    t->ahead = cosf(t->aim - y_way(est, state)) >= 0.0f ? 1.0f : -1.0f;
    return t->ahead == usual_turn(cfg, state) ? 1 : 2;
}

/* Shoving at something: a robot, or the wall it is being held against. */
static bool shoving(tricks_t *t, const trick_sense_t *s, float dt) {
    float asked = t->speed / WHEEL_R_M * RAD_S_TO_RPM;
    float slower = s->rpm_a < s->rpm_b ? s->rpm_a : s->rpm_b;
    bool blocked = t->phase == CAR_DRIVE && t->speed > CAR_BLOCKED_MPS && slower >= 0.0f &&
                   slower < CAR_BLOCKED * asked;
    t->blocked_s = blocked ? t->blocked_s + dt : 0.0f;
    if (t->rest_s > 0.0f) {
        t->rest_s -= dt;
        return false;
    }
    if (t->blocked_s >= CAR_BLOCKED_S) t->shove_s = CAR_SHOVE_S;
    if (t->phase != CAR_DRIVE || t->shove_s <= 0.0f) {
        t->shove_s = t->shoved_s = 0.0f;
        return false;
    }
    t->shove_s -= dt;
    t->shoved_s += dt;
    if (t->shoved_s < CAR_SHOVE_MAX_S) return true;
    t->shove_s = t->shoved_s = 0.0f;
    t->rest_s = CAR_REST_S;
    return false;
}

static app_motors_t car_drive(tricks_t *t, const app_config_t *cfg, const app_command_t *cmd,
                              const heading_estimate_t *est, const app_state_t *state,
                              const trick_sense_t *sense, float dt) {
    /* Turned over since, the same motors take it the other way. */
    t->ahead = t->reversed == 1 ? usual_turn(cfg, state) : -usual_turn(cfg, state);
    float want = 0.0f, r = hypotf(cmd->stick_x, cmd->stick_y);
    if (t->phase == CAR_DRIVE && stick_aim(cmd, state, &t->aim)) want = CAR_SPEED * (r > 1.0f ? 1.0f : r);
    float off = wrap_pi(t->aim - front(t, est, state));
    /* Face the right way before going fast. */
    float facing = cosf(off);
    want *= facing > 0.0f ? facing * facing : 0.0f;

    float was = t->speed, most = CAR_ACCEL * dt;
    t->speed += clamp(want - t->speed, -most, most);
    /* Let go once it stands and faces the right way: a motor cannot hold still. */
    if (t->phase == CAR_DRIVE && t->speed < 0.02f && fabsf(off) < 0.15f) return (app_motors_t){ 0 };

    if (shoving(t, sense, dt)) return (app_motors_t){ CAR_SHOVE, CAR_SHOVE };

    /* The throttle that holds this speed, and what it takes to change it. */
    float rolling = t->speed / (cfg->omega_free * WHEEL_OUT_M);
    float push = CAR_PUSH * clamp((t->speed - was) / (CAR_ACCEL * dt), -1.0f, 1.0f);
    float rate = clamp(CAR_TURN_GAIN * off, -CAR_TURN_RATE, CAR_TURN_RATE);
    float turn = clamp(CAR_RATE_GAIN * (rate - sense->gyro_z), -CAR_TURN_MOST, CAR_TURN_MOST);
    /* The motor that still turns as usual pushes the robot round as usual. */
    float a = (t->reversed == 1 ? -1.0f : 1.0f) * usual_turn(cfg, state) * turn;
    return (app_motors_t){ .throttle_a = clamp(rolling + push + a, BRAKE, 1.0f),
                           .throttle_b = clamp(rolling + push - a, BRAKE, 1.0f) };
}

/* Tell each motor which way to turn from now on: `reversed` as in tricks_t. True once
 * it has been said often enough. */
static bool tell(tricks_t *t, trick_out_t *out, int reversed) {
    out->motors = (app_motors_t){ 0 };
    out->esc_a = reversed == 1 ? ESC_CMD_REVERSED : ESC_CMD_NORMAL;
    out->esc_b = reversed == 2 ? ESC_CMD_REVERSED : ESC_CMD_NORMAL;
    return ++t->frames >= ESC_FRAMES;
}

/* Whatever happened, a robot at rest gets its motors back the usual way round. An
 * MCU that restarted cannot know which way the ESCs were left. */
static trick_out_t at_rest(tricks_t *t, const heading_estimate_t *est,
                           const trick_sense_t *sense, float dt) {
    trick_out_t out = { 0 };
    if (t->phase != TRICKS_IDLE) enter(t, TRICKS_IDLE);
    t->seen_off = false;
    t->idle_s += dt;
    if (!stopped(t, est, sense, dt)) {
        t->frames = 0;
    } else if (t->idle_s >= ESC_REMIND_S && tell(t, &out, 0)) {
        t->reversed = 0;
        t->frames = 0;
        t->idle_s = 0.0f;
    }
    return out;
}

void tricks_side_step(tricks_t *t, const app_config_t *cfg, app_state_t *state, bool armed,
                      const trick_sense_t *sense, float dt) {
    if (!cfg->tricks) return;
    if (dt <= 0.0f || dt > 0.1f) dt = CONTROL_DT;
    float turning = hypotf(hypotf(sense->gyro_x, sense->gyro_y), sense->gyro_z);
    if (t->learned_s < SIDE_LEARN_S) {
        if (armed || turning > SIDE_STILL_RADS) t->learned_s = t->rest_z = 0.0f;
        else {
            t->learned_s += dt;
            t->rest_z += (sense->accel_z - t->rest_z) * dt / t->learned_s;
        }
        return;
    }
    t->lift += (sense->accel_z - t->rest_z - t->lift) * dt / (SIDE_SMOOTH_S + dt);
    bool car = t->phase >= CAR_FALL && t->phase <= CAR_PARK;
    /* Halfway between the two it is on its edge. */
    bool on_its_back = t->lift < -1.5f * GRAVITY_MS2, upright = t->lift > -0.5f * GRAVITY_MS2;
    bool other = car && turning < SIDE_CALM_RADS && (state->upside_down ? upright : on_its_back);
    t->other_way_s = other ? t->other_way_s + dt : 0.0f;
    if (t->other_way_s < SIDE_CONFIRM_S) return;
    state->upside_down = !state->upside_down;
    t->other_way_s = 0.0f;
}

bool tricks_busy(const tricks_t *t) {
    return (t->phase != TRICKS_IDLE && t->phase != TRICKS_DONE) || t->on_rim_s > 0.0f;
}

trick_out_t tricks_tick(tricks_t *t, const app_config_t *cfg, const app_command_t *cmd,
                        const heading_estimate_t *est, const app_state_t *state,
                        const trick_sense_t *sense, float dt) {
    trick_out_t out = { 0 };
    if (!cfg->tricks) {
        out.motors = app_control_tick(cfg, cmd, est, state, dt);
        return out;
    }
    if (dt <= 0.0f || dt > 0.1f) dt = CONTROL_DT;
    if (!cmd->armed || cmd->mode == DRIVE_MODE_STOP) return at_rest(t, est, sense, dt);

    t->phase_s += dt;
    if (cmd->trick == TRICK_NONE) t->seen_off = true;
    trick_t want = t->seen_off ? cmd->trick : TRICK_NONE;
    bool flick = flicked(t, cmd->mode, dt) && cmd->trick == TRICK_NONE;
    float rpm = fabsf(est->omega) * RAD_S_TO_RPM, aim;
    if (t->phase == COIN_ROCK || t->phase == CAR_FALL) t->on_rim_s = COIN_LIE_S;
    else if (rpm > COIN_FLAT_RPM) t->on_rim_s = 0.0f;
    else if (t->phase != COIN_STAND) t->on_rim_s -= dt;

    switch (t->phase) {
    case TRICKS_IDLE:
        /* Armed again before the last disarm could turn a motor back. */
        if (t->reversed) enter(t, CAR_PARK);
        else if (want == TRICK_HOP || flick) {
            t->trick = TRICK_HOP;
            float r = hypotf(cmd->stick_x, cmd->stick_y);
            t->hop_x = r > 0.15f ? cmd->stick_x / r : 0.0f;
            t->hop_y = r > 0.15f ? cmd->stick_y / r : 1.0f;
            enter(t, rpm >= HOP_FROM_RPM ? HOP_KICK : TRICKS_DONE);
        }
        else if (want != TRICK_NONE) {
            t->trick = want;
            /* It cannot drive on its edge: get it down first. */
            enter(t, want == TRICK_COIN ? COIN_SLOW : t->on_rim_s > 0.0f ? CAR_FALL : CAR_SLOW);
        }
        break;
    case COIN_SLOW:
        if (want != TRICK_COIN) enter(t, TRICKS_IDLE);
        else if (rpm > 0.9f * COIN_FROM_RPM && rpm < 1.05f * COIN_FROM_RPM) enter(t, COIN_ROCK);
        else if (t->phase_s > STOPPING_MAX_S) enter(t, TRICKS_DONE);
        break;
    case COIN_ROCK:
        if (want != TRICK_COIN) enter(t, TRICKS_IDLE);
        else if ((t->phase_s > COIN_ROCK_MIN_S &&
                  sense->gyro_z * usual_turn(cfg, state) * RAD_S_TO_RPM < COIN_OVER * COIN_FROM_RPM) ||
                 t->phase_s > COIN_ROCK_MAX_S) enter(t, COIN_STAND);
        break;
    case COIN_STAND:
        if (want != TRICK_COIN) enter(t, TRICKS_IDLE);
        else if (t->phase_s > COIN_STAND_MAX_S) enter(t, TRICKS_DONE);
        else {
            /* A knock or a wall brings it down. Get up again for as long as it is asked to. */
            t->still_s = rpm > COIN_FELL_RPM ? t->still_s + dt : 0.0f;
            if (t->still_s >= COIN_FELL_S) enter(t, COIN_SLOW);
        }
        break;
    case CAR_FALL:
        t->still_s = lies_flat(sense) ? t->still_s + dt : 0.0f;
        if (want != TRICK_CAR) enter(t, TRICKS_IDLE);
        else if (t->still_s >= FALL_FLAT_S) enter(t, CAR_SLOW);
        break;
    case CAR_SLOW:
        if (want != TRICK_CAR) enter(t, TRICKS_IDLE);
        else if (fabsf(est->omega) < CAR_SLOW_RADS) enter(t, CAR_STOP);
        else if (t->phase_s > STOPPING_MAX_S) enter(t, TRICKS_DONE);
        break;
    case CAR_STOP:
        /* Which end goes first is up to the stick, so wait for it. */
        if (want != TRICK_CAR) enter(t, t->reversed ? CAR_PARK : TRICKS_IDLE);
        else if (stopped(t, est, sense, dt)) {
            t->phase_s = 0.0f;
            if (!stick_aim(cmd, state, &aim)) break;
            enter(t, CAR_REVERSE);
            t->tries = 0;
            t->reversed = which_to_reverse(t, cfg, cmd, est, state);
            t->speed = 0.0f;
        } else if (t->phase_s > STOPPING_MAX_S) enter(t, t->reversed ? CAR_PARK : TRICKS_DONE);
        break;
    case CAR_DRIVE:
        /* To go backwards it has to stop first and turn both motors round. */
        if (want != TRICK_CAR || (stick_aim(cmd, state, &aim) &&
                                  fabsf(wrap_pi(aim - front(t, est, state))) > CAR_BEHIND)) {
            enter(t, CAR_BRAKE);
            t->aim = front(t, est, state);
        }
        break;
    case CAR_BRAKE:
        stopped(t, est, sense, dt);
        if (t->still_s >= CAR_BRAKE_HOLD_S || t->phase_s > CAR_BRAKE_MAX_S) {
            t->speed = 0.0f;
            enter(t, want == TRICK_CAR ? CAR_STOP : CAR_PARK);
        }
        break;
    case CAR_PARK:
        if (stopped(t, est, sense, dt)) enter(t, CAR_RESTORE);
        else if (t->phase_s > STOPPING_MAX_S) enter(t, TRICKS_FAULT);
        break;
    case CAR_CHECK:
        if (fabsf(est->omega) > CAR_CHECK_RADS) {
            t->reversed = 0;
            enter(t, want == TRICK_NONE ? TRICKS_IDLE : TRICKS_DONE);
        }
        else if (t->phase_s > CAR_CHECK_S) {
            /* Pinned, it cannot spin whichever way its motors turn: that proves nothing. */
            bool held = sense->rpm_a >= 0.0f && sense->rpm_b >= 0.0f &&
                        sense->rpm_a < CAR_CHECK_HELD_RPM && sense->rpm_b < CAR_CHECK_HELD_RPM;
            if (!held) t->tries++;
            enter(t, t->tries < RESTORE_TRIES ? CAR_PARK : TRICKS_FAULT);
        }
        break;
    case HOP_KICK:
        if (t->phase_s > HOP_KICK_S) enter(t, HOP_ROCK);
        break;
    case HOP_ROCK:
        if (t->phase_s > HOP_ROCK_S) enter(t, HOP_LAND);
        break;
    case HOP_LAND:
        if (t->phase_s > HOP_LAND_S) enter(t, TRICKS_DONE);
        break;
    case TRICKS_DONE:
        if (want == TRICK_NONE) enter(t, TRICKS_IDLE);
        break;
    case CAR_REVERSE: case CAR_RESTORE: case TRICKS_FAULT:
        break;
    }

    switch (t->phase) {
    case CAR_REVERSE:
        if (tell(t, &out, t->reversed)) enter(t, CAR_DRIVE);
        return out;
    case CAR_RESTORE:
        if (tell(t, &out, 0)) {
            enter(t, CAR_CHECK);
        }
        return out;
    case CAR_DRIVE: case CAR_BRAKE:
        out.motors = car_drive(t, cfg, cmd, est, state, sense, dt);
        /* Both motors push it round: the ESC never took the command. */
        t->wrong_s = fabsf(sense->gyro_z) > CAR_RUNAWAY ? t->wrong_s + dt : 0.0f;
        if (t->wrong_s > CAR_RUNAWAY_S) {
            enter(t, CAR_PARK);
            out.motors = (app_motors_t){ 0 };
        }
        return out;
    case CAR_FALL:
        out.motors = car_fall(t, cfg, sense);
        return out;
    case CAR_SLOW:
        out.motors = (app_motors_t){ BRAKE, BRAKE };
        return out;
    case CAR_STOP: case CAR_PARK: case TRICKS_FAULT:
        return out;
    case COIN_SLOW:
        if (rpm > COIN_FROM_RPM) {
            out.motors = (app_motors_t){ BRAKE, BRAKE };
            return out;
        }
        break;
    case COIN_ROCK:
        out.motors = coin_rock(t, cfg, cmd, est, state, dt);
        return out;
    case COIN_STAND:
        out.motors = coin_stand(cfg, est, state, dt);
        return out;
    case HOP_KICK: case HOP_ROCK: case HOP_LAND:
        out.motors = hop(t, cfg, est, state, dt);
        return out;
    case CAR_CHECK: {
        /* Gently: if a motor is still reversed this drives off instead. */
        app_command_t spin = { .armed = true, .mode = DRIVE_MODE_SPIN, .base = 0.15f };
        out.motors = app_control_tick(cfg, &spin, est, state, dt);
        return out;
    }
    case TRICKS_IDLE: case TRICKS_DONE:
        break;
    }
    out.motors = app_control_tick(cfg, cmd, est, state, dt);
    return out;
}
