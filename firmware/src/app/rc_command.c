#include "rc_command.h"

#include "app/rc_map.h"

#include <math.h>

static float stick_norm(uint16_t v) {
    return (float)((int16_t)v - CRSF_CH_MID) / (float)(CRSF_CH_MAX - CRSF_CH_MID);
}

/* 3-position mode switch: low=STOP, mid=SPIN, high=DRIFT. */
static drive_mode_t rc_mode(uint16_t v) {
    if (v < RC_SW_LOW)  return DRIVE_MODE_STOP;
    if (v > RC_SW_HIGH) return DRIVE_MODE_DRIFT;
    return DRIVE_MODE_SPIN;
}

rc_command_t rc_to_command(const crsf_state_t *rc, bool link_ok) {
    rc_command_t out = {0};
    uint16_t arm_ch = rc->channels[RC_CH_ARM];

    out.arm_low = link_ok && arm_ch < RC_SW_LOW;
    out.arm_high = link_ok && rc_switch_high(arm_ch);

    out.cmd.mode = rc_mode(rc->channels[RC_CH_MODE]);
    /* 75% throttle is the normal speed (docs/driving.md). Holding the button
     * drops to the slower one. */
    bool button = rc_switch_high(rc->channels[RC_CH_BUTTON]);
    out.cmd.attack = !button;
    out.cmd.speed = SPEED_HIGH;   /* no throttle stick: preset spin power */
    /* Translation is the right stick (X=left/right, Y=fwd/back). */
    out.cmd.stick_x = stick_norm(rc->channels[RC_CH_STICK_X]);
    out.cmd.stick_y = stick_norm(rc->channels[RC_CH_STICK_Y]);

    uint16_t cal_ch = rc->channels[RC_CH_CAL];
    out.test_log = link_ok && cal_ch >= RC_SW_LOW && cal_ch <= RC_SW_HIGH;
    out.cal = link_ok && out.cmd.mode == DRIVE_MODE_SPIN &&
              rc_switch_high(cal_ch);
    if (out.cal) {
        out.cal_save = button;
        out.cal_throttle_stick =
            fabsf(out.cmd.stick_y) > RC_TRIM_DEADBAND ? out.cmd.stick_y : 0.0f;
        out.cmd.attack = false;
        out.cmd.speed = SPEED_OFF;   /* use cmd.base, set by the caller */
    }
    if (link_ok && !out.cal && rc_switch_high(rc->channels[RC_CH_TRICK])) {
        out.cmd.trick = out.cmd.mode == DRIVE_MODE_SPIN    ? TRICK_COIN
                        : out.cmd.mode == DRIVE_MODE_DRIFT ? TRICK_CAR
                                                           : TRICK_NONE;
    }
    return out;
}

crsf_state_t rc_lock_cal(const crsf_state_t *rc, bool link_ok, bool was_armed, bool *allowed) {
    bool asked = rc_to_command(rc, link_ok).cal;
    *allowed = asked && (*allowed || !was_armed);
    crsf_state_t out = *rc;
    if (asked && !*allowed) out.channels[RC_CH_CAL] = CRSF_CH_MIN;
    return out;
}

float cal_throttle_step(float base, bool running, float stick, float max, float dt) {
    if (!running) return CAL_THROTTLE_START;
    base += stick * CAL_THROTTLE_RATE * dt;
    if (base > max) base = max;
    if (base < CAL_THROTTLE_MIN) base = CAL_THROTTLE_MIN;
    return base;
}

float rc_trim_stick(const crsf_state_t *rc, bool link_ok) {
    if (!link_ok) return 0.0f;
    float v = stick_norm(rc->channels[RC_CH_TRIM]);
    return fabsf(v) > RC_TRIM_DEADBAND ? v : 0.0f;
}

float rc_trim_curve(float stick) {
    float past = (fabsf(stick) - RC_TRIM_DEADBAND) / (1.0f - RC_TRIM_DEADBAND);
    if (past <= 0.0f) return 0.0f;
    if (past > 1.0f) past = 1.0f;
    return copysignf(0.3f * past + 0.7f * past * past * past, stick);
}
