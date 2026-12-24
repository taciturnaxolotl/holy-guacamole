#include "test_assert.h"
#include "app/rc_command.h"
#include "app/rc_map.h"

static crsf_state_t neutral(void) {
    crsf_state_t rc;
    for (int i = 0; i < CRSF_NUM_CHANNELS; i++) rc.channels[i] = CRSF_CH_MID;
    rc.valid = true;
    rc.last_frame_ms = 0;
    return rc;
}

static void test_arm_switch_needs_link(void) {
    crsf_state_t rc = neutral();
    rc.channels[RC_CH_ARM] = CRSF_CH_MAX;

    rc_command_t down = rc_to_command(&rc, false);
    ASSERT_TRUE(!down.arm_low && !down.arm_high);
    ASSERT_TRUE(!down.cmd.armed);

    rc_command_t live = rc_to_command(&rc, true);
    ASSERT_TRUE(!live.arm_low && live.arm_high);
    ASSERT_TRUE(!live.cmd.armed);  /* arming interlock sets this */

    rc.channels[RC_CH_ARM] = CRSF_CH_MIN;
    rc_command_t low = rc_to_command(&rc, true);
    ASSERT_TRUE(low.arm_low && !low.arm_high);

    rc.channels[RC_CH_ARM] = CRSF_CH_MID;
    rc_command_t mid = rc_to_command(&rc, true);
    ASSERT_TRUE(!mid.arm_low && !mid.arm_high);
}

static void test_mode_and_speed_button(void) {
    crsf_state_t rc = neutral();
    rc.channels[RC_CH_MODE] = CRSF_CH_MIN;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.mode == DRIVE_MODE_STOP);

    rc.channels[RC_CH_MODE] = CRSF_CH_MID;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.mode == DRIVE_MODE_SPIN);

    rc.channels[RC_CH_MODE] = CRSF_CH_MAX;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.mode == DRIVE_MODE_DRIFT);

    /* Fast unless the button is held. */
    rc.channels[RC_CH_BUTTON] = CRSF_CH_MAX;
    ASSERT_TRUE(!rc_to_command(&rc, true).cmd.attack);
    rc.channels[RC_CH_BUTTON] = CRSF_CH_MIN;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.attack);
}

static void test_sticks_and_speed(void) {
    crsf_state_t rc = neutral();
    rc.channels[RC_CH_STICK_X] = CRSF_CH_MAX;
    rc.channels[RC_CH_STICK_Y] = CRSF_CH_MIN;

    rc_command_t c = rc_to_command(&rc, true);
    ASSERT_TRUE(c.cmd.speed == SPEED_HIGH);
    ASSERT_NEAR(c.cmd.stick_x, 1.0f, 1e-4f);
    ASSERT_NEAR(c.cmd.stick_y,
                (float)((int16_t)CRSF_CH_MIN - CRSF_CH_MID) /
                (float)(CRSF_CH_MAX - CRSF_CH_MID), 1e-4f);
}

static void test_log_rate_switch(void) {
    crsf_state_t rc = neutral();
    rc.channels[RC_CH_CAL] = CRSF_CH_MIN;
    ASSERT_TRUE(!rc_to_command(&rc, true).test_log);
    rc.channels[RC_CH_CAL] = CRSF_CH_MID;
    ASSERT_TRUE(rc_to_command(&rc, true).test_log);
    ASSERT_TRUE(!rc_to_command(&rc, true).cal);
    ASSERT_TRUE(!rc_to_command(&rc, false).test_log);
    rc.channels[RC_CH_CAL] = CRSF_CH_MAX;
    ASSERT_TRUE(!rc_to_command(&rc, true).test_log);
}

static void test_calibration_mode(void) {
    crsf_state_t rc = neutral();
    rc.channels[RC_CH_CAL] = CRSF_CH_MAX;
    rc.channels[RC_CH_BUTTON] = CRSF_CH_MAX;

    /* Never while driving or stopped, and never without a link. */
    rc.channels[RC_CH_MODE] = CRSF_CH_MAX;
    ASSERT_TRUE(!rc_to_command(&rc, true).cal);
    ASSERT_TRUE(!rc_to_command(&rc, true).cmd.attack);
    rc.channels[RC_CH_MODE] = CRSF_CH_MIN;
    ASSERT_TRUE(!rc_to_command(&rc, true).cal);
    rc.channels[RC_CH_MODE] = CRSF_CH_MID;
    ASSERT_TRUE(!rc_to_command(&rc, false).cal);

    /* In SPIN the button saves instead of slowing down. */
    rc_command_t c = rc_to_command(&rc, true);
    ASSERT_TRUE(c.cal && c.cal_save);
    ASSERT_TRUE(!c.cmd.attack);
    ASSERT_TRUE(c.cmd.speed == SPEED_OFF);
    ASSERT_NEAR(c.cal_throttle_stick, 0.0f, 1e-6f);

    ASSERT_NEAR(cal_throttle_step(0.6f, false, 1.0f, 0.75f, 0.1f), CAL_THROTTLE_START, 1e-6f);
    ASSERT_NEAR(cal_throttle_step(0.74f, true, 1.0f, 0.75f, 1.0f), 0.75f, 1e-6f);
    ASSERT_NEAR(cal_throttle_step(0.16f, true, -1.0f, 0.75f, 1.0f), CAL_THROTTLE_MIN, 1e-6f);
}

static void test_trick_switch_and_mode(void) {
    crsf_state_t rc = neutral();
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.trick == TRICK_NONE);
    rc.channels[RC_CH_TRICK] = CRSF_CH_MAX;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.trick == TRICK_COIN);   /* mode SPIN */
    ASSERT_TRUE(rc_to_command(&rc, false).cmd.trick == TRICK_NONE);
    rc.channels[RC_CH_CAL] = CRSF_CH_MAX;                            /* calibrating */
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.trick == TRICK_NONE);
    rc.channels[RC_CH_MODE] = CRSF_CH_MAX;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.trick == TRICK_CAR);
    rc.channels[RC_CH_MODE] = CRSF_CH_MIN;
    ASSERT_TRUE(rc_to_command(&rc, true).cmd.trick == TRICK_NONE);
}

static void test_trim_deadband_and_link(void) {
    crsf_state_t rc = neutral();
    ASSERT_NEAR(rc_trim_stick(&rc, true), 0.0f, 1e-6f);

    rc.channels[RC_CH_TRIM] = CRSF_CH_MID + 100;  /* inside deadband */
    ASSERT_NEAR(rc_trim_stick(&rc, true), 0.0f, 1e-6f);

    rc.channels[RC_CH_TRIM] = CRSF_CH_MAX;
    ASSERT_NEAR(rc_trim_stick(&rc, true), 1.0f, 1e-4f);
    ASSERT_NEAR(rc_trim_stick(&rc, false), 0.0f, 1e-6f);

    rc.channels[RC_CH_TRIM] = CRSF_CH_MIN;
    ASSERT_TRUE(rc_trim_stick(&rc, true) < -0.99f);
}

static void test_trim_starts_gently(void) {
    ASSERT_NEAR(rc_trim_curve(0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(rc_trim_curve(RC_TRIM_DEADBAND + 0.001f), 0.0f, 0.001f);
    ASSERT_NEAR(rc_trim_curve(1.0f), 1.0f, 1e-6f);
    ASSERT_NEAR(rc_trim_curve(-1.2f), -1.0f, 1e-6f);
    float last = 0.0f;
    for (float v = RC_TRIM_DEADBAND; v <= 1.0f; v += 0.01f) {
        float out = rc_trim_curve(v);
        ASSERT_TRUE(out >= last && out <= v);
        ASSERT_NEAR(rc_trim_curve(-v), -out, 1e-6f);
        last = out;
    }
}

int main(void) {
    RUN_TEST(test_arm_switch_needs_link);
    RUN_TEST(test_mode_and_speed_button);
    RUN_TEST(test_sticks_and_speed);
    RUN_TEST(test_log_rate_switch);
    RUN_TEST(test_calibration_mode);
    RUN_TEST(test_trick_switch_and_mode);
    RUN_TEST(test_trim_deadband_and_link);
    RUN_TEST(test_trim_starts_gently);
    return test_report();
}
