/* The coin and car tricks: what is sent to the ESCs, and when. How the robot moves is
 * tried in sim3d. */

#include "test_assert.h"

#include "app/tricks.h"

#include <math.h>
#include <string.h>

#define DT 0.0005f

/* Two ESCs that take a command as AM32 does, on a robot that spins or drives. */
typedef struct {
    tricks_t t;
    app_config_t cfg;
    app_command_t cmd;
    app_state_t state;
    heading_estimate_t est;
    trick_out_t out;
    float wheel[2];        /* rad/s, however it turns */
    int   way[2], told[2];
    bool  deaf;            /* the ESCs ignore commands */
    bool  mute;            /* and send no telemetry */
    float edge;            /* rad/s about the axle: up on its rim, spinning like a coin */
    bool  held;            /* something is in the way: the wheels cannot turn */
    int   told_turning;    /* commands sent to a turning motor */
} rig_t;

static rig_t rig(bool on) {
    rig_t r;
    memset(&r, 0, sizeof r);
    app_config_default(&r.cfg);
    r.cfg.tricks = on;
    r.cfg.spin_dir = SPIN_CW;
    r.cmd = (app_command_t){ .armed = true, .mode = DRIVE_MODE_DRIFT, .speed = SPEED_HIGH };
    r.way[0] = r.way[1] = 1;
    return r;
}

static void step(rig_t *r) {
    trick_sense_t s = { .gyro_z = r->est.omega, .gyro_x = r->edge,
                        .rpm_a = r->mute ? -1.0f : r->wheel[0] * RAD_S_TO_RPM,
                        .rpm_b = r->mute ? -1.0f : r->wheel[1] * RAD_S_TO_RPM };
    r->out = tricks_tick(&r->t, &r->cfg, &r->cmd, &r->est, &r->state, &s, DT);
    uint8_t say[2] = { r->out.esc_a, r->out.esc_b };
    float push[2] = { r->out.motors.throttle_a, r->out.motors.throttle_b };
    for (int i = 0; i < 2; i++) {
        if (say[i] && r->wheel[i] > 14.7f) r->told_turning++;
        if (!say[i] || r->wheel[i] > 14.7f) r->told[i] = 0;
        else if (++r->told[i] >= 6 && !r->deaf) r->way[i] = say[i] == ESC_CMD_REVERSED ? -1 : 1;
        r->wheel[i] += (push[i] * 1400.0f - r->wheel[i]) * DT / 0.05f;
        if (r->held) r->wheel[i] = 0.0f;
    }
    float turn = 0.5f * (r->way[0] * r->wheel[0] + r->way[1] * r->wheel[1]) / 2.74f;
    r->est.omega = r->cfg.spin_dir * turn;
    r->est.heading += r->est.omega * DT;
}

static void run(rig_t *r, float s) {
    for (int i = 0; i < (int)(s / DT); i++) step(r);
}

/* Runs until that phase, for at most s. */
static bool reach(rig_t *r, trick_phase_t phase, float s) {
    for (int i = 0; i < (int)(s / DT); i++) {
        step(r);
        if (r->t.phase == phase) return true;
    }
    return false;
}

/* Landing on its back while it is not spinning: gravity says so, whatever the chip's offset. */
static void test_knows_which_way_up_in_the_car(void) {
    rig_t r = rig(true);
    trick_sense_t s = { .accel_z = 3.0f };
    for (int i = 0; i < (int)(1.0f / DT); i++) tricks_side_step(&r.t, &r.cfg, &r.state, false, &s, DT);
    ASSERT_NEAR(r.t.rest_z, 3.0f, 0.01f);
    r.t.phase = CAR_DRIVE;
    s.accel_z = 3.0f - 9.81f;       /* on its edge */
    for (int i = 0; i < (int)(0.5f / DT); i++) tricks_side_step(&r.t, &r.cfg, &r.state, true, &s, DT);
    ASSERT_TRUE(!r.state.upside_down);
    s.accel_z = 3.0f - 19.62f;
    for (int i = 0; i < (int)(0.2f / DT); i++) tricks_side_step(&r.t, &r.cfg, &r.state, true, &s, DT);
    ASSERT_TRUE(r.state.upside_down);
    s.accel_z = 3.0f;
    r.t.phase = TRICKS_IDLE;        /* spinning is app_state_step()'s to judge */
    for (int i = 0; i < (int)(0.2f / DT); i++) tricks_side_step(&r.t, &r.cfg, &r.state, true, &s, DT);
    ASSERT_TRUE(r.state.upside_down);
    r.t.phase = CAR_STOP;
    for (int i = 0; i < (int)(0.2f / DT); i++) tricks_side_step(&r.t, &r.cfg, &r.state, true, &s, DT);
    ASSERT_TRUE(!r.state.upside_down);
}

static void test_off_by_default(void) {
    rig_t r = rig(true);
    app_config_default(&r.cfg);
    ASSERT_TRUE(!r.cfg.tricks);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    for (int i = 0; i < 2000; i++) {
        app_motors_t usual = app_control_tick(&r.cfg, &r.cmd, &r.est, &r.state, DT);
        step(&r);
        ASSERT_TRUE(r.out.motors.throttle_a == usual.throttle_a &&
                    r.out.motors.throttle_b == usual.throttle_b);
        ASSERT_TRUE(!r.out.esc_a && !r.out.esc_b);
    }
    r.cmd.armed = false;
    run(&r, 2.0f);
    ASSERT_TRUE(!r.out.esc_a && !r.out.esc_b);
}

static void test_switch_left_on_does_nothing_until_moved(void) {
    rig_t r = rig(true);
    r.cmd.trick = TRICK_CAR;
    run(&r, 1.0f);
    ASSERT_TRUE(r.t.phase == TRICKS_IDLE);
    r.cmd.trick = TRICK_NONE;
    step(&r);
    r.cmd.trick = TRICK_CAR;
    step(&r);
    ASSERT_TRUE(r.t.phase == CAR_SLOW);
}

static void test_car_there_and_back(void) {
    rig_t r = rig(true);
    r.cmd.stick_y = 1.0f;
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 3.0f));
    ASSERT_TRUE(r.way[0] * r.way[1] == -1);
    ASSERT_TRUE(r.t.reversed == (r.way[0] < 0 ? 1 : 2));
    run(&r, 0.5f);
    r.cmd.trick = TRICK_NONE;
    ASSERT_TRUE(reach(&r, CAR_CHECK, 3.0f));
    ASSERT_TRUE(r.way[0] == 1 && r.way[1] == 1);
    ASSERT_TRUE(reach(&r, TRICKS_IDLE, 1.0f));
    run(&r, 1.0f);
    ASSERT_TRUE(fabsf(r.est.omega) > 200.0f);
    ASSERT_TRUE(r.told_turning == 0);
}

/* Whichever way it stopped, it turns to the stick by a quarter turn at most. */
static void test_car_picks_the_nearer_end(void) {
    for (int k = 0; k < 16; k++) {
        rig_t r = rig(true);
        r.cfg.spin_dir = k & 1 ? SPIN_CW : SPIN_CCW;
        r.state.upside_down = k & 2;
        r.cmd.stick_y = k & 4 ? -1.0f : 1.0f;
        r.est.heading = k & 8 ? 0.4f : 2.7f;
        step(&r);
        r.cmd.trick = TRICK_CAR;
        r.wheel[0] = r.wheel[1] = r.est.omega = 0.0f;
        ASSERT_TRUE(reach(&r, CAR_DRIVE, 3.0f));
        /* Motor A sits at -x and B at +x. As usual both turn the robot spin_dir seen
         * from above, so on its back the other way in its own frame. */
        float turn = r.state.upside_down ? -r.cfg.spin_dir : r.cfg.spin_dir;
        float forwards = r.t.reversed == 1 ? turn : -turn;     /* along y */
        /* The light, on +y, is on the far side at heading 0, whichever way up it is. */
        ASSERT_TRUE(forwards * cosf(r.est.heading) * r.cmd.stick_y > 0.0f);
    }
}

/* Stick the other way: it stops, turns both motors round and backs up, without turning. */
static void test_car_backs_up(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    run(&r, 4.0f);
    ASSERT_TRUE(r.t.phase == CAR_STOP && r.t.reversed == 0);   /* no stick yet */
    /* Straight ahead of whichever end that is. */
    float ahead = r.est.heading - r.state.heading_trim + 0.5f * (float)M_PI;
    r.cmd.stick_x = cosf(ahead);
    r.cmd.stick_y = sinf(ahead);
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 0.2f));
    int first = r.t.reversed;
    float was = r.est.heading;
    run(&r, 0.5f);
    r.cmd.stick_x = -r.cmd.stick_x;
    r.cmd.stick_y = -r.cmd.stick_y;
    ASSERT_TRUE(reach(&r, CAR_BRAKE, 0.01f));
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 1.0f));
    ASSERT_TRUE(r.t.reversed == 3 - first);
    ASSERT_TRUE(r.way[first - 1] == 1 && r.way[2 - first] == -1);
    run(&r, 0.5f);
    ASSERT_TRUE(r.t.phase == CAR_DRIVE && r.t.speed > 1.0f);
    ASSERT_NEAR(r.est.heading, was, 0.2f);
    ASSERT_TRUE(r.told_turning == 0);
}

/* Against something it shoves with everything, but rests the motors now and then. */
static void test_car_shoves_when_blocked(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    r.cmd.stick_y = 1.0f;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 4.0f));
    run(&r, 1.0f);
    ASSERT_TRUE(r.out.motors.throttle_a < 0.7f);      /* rolling freely */
    r.held = true;
    int shoves = 0, rests = 0;
    for (int i = 0; i < (int)(5.0f / DT); i++) {
        step(&r);
        if (i < (int)(0.2f / DT)) continue;
        if (r.out.motors.throttle_a > 0.7f && r.out.motors.throttle_b > 0.7f) shoves++;
        else rests++;
    }
    ASSERT_TRUE(shoves > 3 * rests && rests > (int)(0.8f / DT));
    ASSERT_TRUE(r.t.phase == CAR_DRIVE);
    r.held = false;
    run(&r, 1.0f);
    ASSERT_TRUE(r.out.motors.throttle_a < 0.7f);
}

/* Up on its rim it has to lie down before it can drive. The wheels push against its spin,
 * and it never spins up in between. */
static void test_car_from_its_rim(void) {
    for (int k = 0; k < 4; k++) {
        rig_t r = rig(true);
        r.cfg.spin_dir = k & 1 ? SPIN_CCW : SPIN_CW;
        run(&r, 0.5f);
        r.t.phase = COIN_STAND;
        r.t.on_rim_s = 6.0f;
        r.est.omega = 0.0f;
        r.wheel[0] = r.wheel[1] = 0.0f;
        r.held = true;
        r.edge = k & 2 ? 90.0f : -90.0f;
        r.cmd.trick = TRICK_CAR;
        ASSERT_TRUE(reach(&r, CAR_FALL, 0.1f));
        run(&r, 0.1f);
        bool a = r.out.motors.throttle_a > 0.9f, b = r.out.motors.throttle_b > 0.9f;
        /* Clockwise and turning backwards about the axle, motor A slows it. */
        ASSERT_TRUE(a != b && a == ((r.edge < 0.0f) == (r.cfg.spin_dir < 0.0f)));
        ASSERT_TRUE(!reach(&r, CAR_SLOW, 8.0f));
        ASSERT_TRUE(tricks_busy(&r.t));
        ASSERT_TRUE(r.out.motors.throttle_a < 0.01f && r.out.motors.throttle_b < 0.01f);
        r.edge = 0.0f;
        ASSERT_TRUE(reach(&r, CAR_SLOW, 0.2f));
        r.cmd.trick = TRICK_NONE;
        step(&r);
        ASSERT_TRUE(r.t.phase == TRICKS_IDLE);
    }
}

/* Lying flat it goes straight on to braking, without spinning up first. */
static void test_car_from_the_coin_lying_flat(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_COIN;
    ASSERT_TRUE(reach(&r, COIN_ROCK, 5.0f));
    r.cmd.trick = TRICK_CAR;
    ASSERT_TRUE(reach(&r, CAR_SLOW, 0.3f));
    ASSERT_TRUE(fabsf(r.est.omega) * RAD_S_TO_RPM < 1500.0f);
}

/* Disarmed halfway: the motor goes back before the robot can spin up again. */
static void test_disarm_mid_drive_restores(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    r.cmd.stick_y = 1.0f;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 3.0f));
    run(&r, 0.3f);
    r.cmd.armed = false;
    step(&r);
    ASSERT_TRUE(r.out.motors.throttle_a == 0.0f && r.out.motors.throttle_b == 0.0f);
    r.cmd.armed = true;            /* at once, with the switch off */
    r.cmd.trick = TRICK_NONE;
    while (r.way[0] < 0 || r.way[1] < 0) {
        step(&r);
        ASSERT_TRUE(r.out.motors.throttle_a == 0.0f && r.out.motors.throttle_b == 0.0f);
        if (r.t.phase == TRICKS_FAULT) break;
    }
    ASSERT_TRUE(r.t.phase != TRICKS_FAULT);
    run(&r, 2.0f);
    ASSERT_TRUE(fabsf(r.est.omega) > 200.0f);

    /* Or left disarmed for a while, as after a restart that forgot. */
    r.cmd.armed = false;
    r.way[0] = -1;
    run(&r, 2.0f);
    ASSERT_TRUE(r.way[0] == 1);
    ASSERT_TRUE(r.told_turning == 0);
}

static void test_esc_that_will_not_reverse(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.deaf = true;
    r.cmd.trick = TRICK_CAR;
    r.cmd.stick_y = 1.0f;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 3.0f));
    ASSERT_TRUE(reach(&r, CAR_PARK, 1.0f));     /* it spun instead, so it gives up */
    ASSERT_TRUE(fabsf(r.est.omega) < 100.0f);
    ASSERT_TRUE(reach(&r, TRICKS_DONE, 4.0f));
}

static void test_motor_that_will_not_go_back(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    r.cmd.stick_y = 1.0f;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 3.0f));
    r.deaf = true;
    r.cmd.trick = TRICK_NONE;
    ASSERT_TRUE(reach(&r, TRICKS_FAULT, 10.0f));
    run(&r, 1.0f);
    ASSERT_TRUE(r.out.motors.throttle_a == 0.0f && r.out.motors.throttle_b == 0.0f);
}

/* With no telemetry it cannot tell that the motors have stopped, so it never sends. */
static void test_no_telemetry_no_car(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.mute = true;
    r.cmd.trick = TRICK_CAR;
    ASSERT_TRUE(reach(&r, TRICKS_DONE, 15.0f));
    ASSERT_TRUE(r.t.reversed == 0 && r.way[0] == 1 && r.way[1] == 1);
}

/* Let go of car mode while pinned: it keeps trying, and drives on once free. */
static void test_leaving_the_car_while_pinned(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_CAR;
    r.cmd.stick_y = 1.0f;
    ASSERT_TRUE(reach(&r, CAR_DRIVE, 4.0f));
    r.held = true;
    r.cmd.trick = TRICK_NONE;
    ASSERT_TRUE(!reach(&r, TRICKS_FAULT, 10.0f));
    r.held = false;
    ASSERT_TRUE(reach(&r, TRICKS_IDLE, 3.0f));
    ASSERT_TRUE(r.way[0] == 1 && r.way[1] == 1);
}

/* Knocked down, it gets up again for as long as the switch is on. */
static void test_coin_gets_up_again(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_COIN;
    ASSERT_TRUE(reach(&r, COIN_STAND, 5.0f));
    ASSERT_TRUE(reach(&r, COIN_SLOW, 2.0f));     /* this rig lies flat, and spins up */
    ASSERT_TRUE(reach(&r, COIN_ROCK, 3.0f));
    r.cmd.trick = TRICK_NONE;
    step(&r);
    ASSERT_TRUE(r.t.phase == TRICKS_IDLE);
}

static void test_coin_rocks_from_its_speed_then_stops_rocking(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.cmd.trick = TRICK_COIN;
    ASSERT_TRUE(reach(&r, COIN_ROCK, 3.0f));
    ASSERT_NEAR(fabsf(r.est.omega) * RAD_S_TO_RPM, 700.0f, 90.0f);
    /* Something to amplify: the robot rocking about its axle. */
    r.state.rock_x = 3.0f;
    step(&r);
    ASSERT_TRUE(fabsf(r.out.motors.throttle_a - r.out.motors.throttle_b) > 0.1f);
    ASSERT_TRUE(reach(&r, COIN_STAND, 2.0f));   /* this rig never falls over: time is up */
    r.cmd.trick = TRICK_NONE;
    step(&r);
    ASSERT_TRUE(r.t.phase == TRICKS_IDLE);
}

/* A quick flick of the mode switch from DRIFT to SPIN and back hops; a slow one doesn't. */
static void test_flick_hops(void) {
    rig_t r = rig(true);
    run(&r, 2.0f);
    r.cmd.mode = DRIVE_MODE_DRIFT;
    r.est.omega = 300.0f;
    step(&r);
    r.cmd.mode = DRIVE_MODE_SPIN;
    for (int i = 0; i < 1200; i++) { r.est.omega = 300.0f; step(&r); }     /* 0.6 s */
    r.cmd.mode = DRIVE_MODE_DRIFT;
    step(&r);
    ASSERT_TRUE(r.t.phase == TRICKS_IDLE);
    r.cmd.mode = DRIVE_MODE_SPIN;
    for (int i = 0; i < 300; i++) { r.est.omega = 300.0f; step(&r); }
    r.cmd.mode = DRIVE_MODE_DRIFT;
    r.est.omega = 300.0f;
    step(&r);
    ASSERT_TRUE(r.t.phase == HOP_KICK);
    ASSERT_TRUE(reach(&r, HOP_LAND, 0.5f));
    ASSERT_TRUE(reach(&r, TRICKS_IDLE, 0.6f));
}

/* Too slow to come down flat, or stopped by the switch: it stays on the floor. */
static void test_no_hop_when_slow_or_off(void) {
    rig_t r = rig(true);
    run(&r, 0.5f);
    r.est.omega = 150.0f;
    r.cmd.trick = TRICK_HOP;
    step(&r);
    ASSERT_TRUE(r.t.phase == TRICKS_DONE);
    r.cmd.trick = TRICK_NONE;
    step(&r);
    r.est.omega = 300.0f;
    r.cmd.trick = TRICK_HOP;
    step(&r);
    ASSERT_TRUE(r.t.phase == HOP_KICK);
    r.cmd.armed = false;
    step(&r);
    step(&r);
    ASSERT_TRUE(r.out.motors.throttle_a == 0.0f && r.out.motors.throttle_b == 0.0f);
}

int main(void) {
    RUN_TEST(test_off_by_default);
    RUN_TEST(test_switch_left_on_does_nothing_until_moved);
    RUN_TEST(test_car_there_and_back);
    RUN_TEST(test_car_picks_the_nearer_end);
    RUN_TEST(test_car_backs_up);
    RUN_TEST(test_car_shoves_when_blocked);
    RUN_TEST(test_knows_which_way_up_in_the_car);
    RUN_TEST(test_car_from_its_rim);
    RUN_TEST(test_car_from_the_coin_lying_flat);
    RUN_TEST(test_disarm_mid_drive_restores);
    RUN_TEST(test_esc_that_will_not_reverse);
    RUN_TEST(test_motor_that_will_not_go_back);
    RUN_TEST(test_no_telemetry_no_car);
    RUN_TEST(test_leaving_the_car_while_pinned);
    RUN_TEST(test_flick_hops);
    RUN_TEST(test_no_hop_when_slow_or_off);
    RUN_TEST(test_coin_gets_up_again);
    RUN_TEST(test_coin_rocks_from_its_speed_then_stops_rocking);
    return test_report();
}
