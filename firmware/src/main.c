#include <stdio.h>
#include <math.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/bootrom.h"
#include "pico/flash.h"
#include "hardware/sync.h"
#include "hardware/pio.h"
#include "tusb.h"

#include "hw_pins.h"
#include "estimation/attitude.h"
#include "estimation/ekf.h"
#include "estimation/bias_cal.h"
#include "estimation/heading_ekf.h"
#include "estimation/spin_cal.h"
#include "estimation/cal_store.h"
#include "estimation/heading_estimate.h"
#include "math/angle.h"
#include "estimation/imu_convert.h"
#include "imu/imu_spi.h"
#include "dshot/dshot.h"
#include "crsf/crsf.h"
#include "app/control_loop.h"
#include "app/rc_command.h"
#include "app/tricks.h"
#include "safety/watchdog.h"
#include "safety/battery.h"
#include "safety/rc_health.h"
#include "safety/arming.h"
#include "safety/motor_fault.h"
#include "safety/fault_log.h"
#include "safety/log_flash.h"
#include "safety/log_store.h"
#include "safety/usb_log.h"
#include "led/head_led.h"

#define RAD_TO_DEG 57.2958f
#define CONTROL_LOOP_SLEEP_US 500
#define BATTERY_TELEMETRY_MS 200
#define SENSOR_PERIOD_US 500    /* 2 kHz sensor cadence on core 0 */

/* 1200-baud touch: a host that sets the CDC line coding to 1200 baud wants
 * BOOTSEL without pressing the button (stty -f /dev/cu.usbmodemXXXX 1200).
 * Ignored while armed: a host must not reboot the robot mid-spin. */
static volatile bool armed_now;

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *p_line_coding) {
    (void)itf;
    if (p_line_coding->bit_rate == 1200 && !armed_now) {
        reset_usb_boot(0, 0);
    }
}

/* Core 1 holds the last estimate between core 0's 2 kHz publishes. If none
 * has arrived for this long the estimate is treated as a sensor fault.
 * 20 ms is 40 missed publishes, far outside scheduling jitter, so a healthy
 * robot never trips it. At 4000 rpm it is about 1.3 revolutions on a frozen
 * heading: translation is wrong for that long, but the motors are cut 100x
 * sooner than the 2 s watchdog would cut them if core 0 hung. */
#define EST_STALE_TIMEOUT_US 20000

/* ---- Shared estimate (core 0 → core 1) ---- */

typedef struct {
    heading_estimate_t est;
    imu_sample_t raw[IMU_COUNT];    /* the reading behind it, for the log */
    uint64_t timestamp_us;   /* 64-bit: age checks must survive the 71.6 min wrap */
    volatile bool ready;
} shared_estimate_t;

static shared_estimate_t shared_est;
static spin_lock_t *est_lock;
/* The way cad/parts/ring is drawn: its teeth bite clockwise, seen from above. If you
 * fit the ring the other way up, make this SPIN_CCW and reverse both motors. */
#define ROBOT_SPIN SPIN_CW
/* Coin spin and car mode on the SE switch, and a hop on the mode switch. Read
 * docs/tricks.md before turning it on: they need a closed box and some checks first. */
#define ROBOT_TRICKS false
/* Keep the heading through tilting, from the gyro's x and y. If either is the wrong way
 * round the heading is useless even on the flat, so do the gyro check in
 * docs/calibration.md ("Rock damping") before making this true. */
#define ROBOT_FOLLOW_TILT false
static app_config_t app_cfg;
static app_state_t app_state;
static volatile bool on_its_back;       /* core 1's app_state.upside_down, for core 0 */
static attitude_t s_attitude;
static tricks_t tricks;      /* core 1 only */
static ekf_t s_ekf;
static bias_cal_t s_bias_cal;
static volatile bool sensor_ok;
static volatile uint32_t sensor_fault_gen;  /* bumped on every fault->recovery */

/* ---- LED calibration (docs/calibration.md) ----
 * Core 1 reads the radio, core 0 owns the estimator tables. Each word has a
 * single writer and is naturally atomic; the counters mark one-shot events. */
static spin_cal_t s_spin_cal;                /* core 0 only */
static volatile bool     cal_active;         /* core 1: armed and calibrating */
static volatile float    cal_trim_stick;     /* core 1 */
static volatile uint32_t cal_save_requests;  /* core 1 */
static volatile uint32_t cal_saved_count;    /* core 0 */
static volatile uint32_t cal_rejected_count; /* core 0 */

/* Core 0, once per sensor tick. z is bias-corrected but not accel_cal'd. */
static void spin_cal_service(const mat_t *z, float omega, float dt, bool stationary) {
    static uint32_t seen_requests;
    static bool unsaved;
    static int write_attempts;

    spin_cal_trim(&s_spin_cal, cal_active, cal_trim_stick, dt);

    uint32_t requests = cal_save_requests;
    if (requests != seen_requests) {
        seen_requests = requests;
        if (cal_active) {
            /* Without locked offsets the point would absorb the zero-g bias. */
            if (bias_cal_is_locked(&s_bias_cal)) spin_cal_begin_save(&s_spin_cal);
            else cal_rejected_count++;
        }
    }
    switch (spin_cal_feed(&s_spin_cal, z, omega)) {
    case SPIN_CAL_SAVED:
        unsaved = true;
        write_attempts = 0;
        cal_saved_count++;
        break;
    case SPIN_CAL_REJECTED:
        cal_rejected_count++;
        break;
    case SPIN_CAL_IDLE:
        break;
    }

    if (!armed_now && usb_log_take_cal_clear()) {
        spin_cal_clear(&s_spin_cal);
        unsaved = true;
        write_attempts = 0;
    }

    /* Flash writes stop both cores, so wait until the robot is disarmed and
     * sitting still. */
    if (unsaved && stationary && !armed_now && write_attempts < 3) {
        write_attempts++;
        if (cal_store_write(&s_spin_cal.table)) unsaved = false;
    }
    usb_log_cal(&s_spin_cal.table, s_spin_cal.trim, unsaved);
}

/* ---- Saving the flight log ----
 * Flash writes stop both cores, so only while disarmed and stopped. Steps are
 * spaced out to let core 1 read the radio in between. */
#define LOG_STOPPED_RADS      3.0f
#define LOG_STOPPED_US        300000u
#define LOG_NO_SENSOR_WAIT_US 10000000u  /* can't tell if it stopped: just wait */
#define LOG_STEP_US           10000u
#define LOG_SAVED_SHOW_US     4500000u

static volatile uint32_t log_saved_us;   /* core 0: when the last save ended */
static volatile bool     log_saved;

static bool log_may_write(void) { return !armed_now; }

/* Runs with core 1 parked, so no lock. The robot is standing still, so the
 * estimate is as good as before the pause; without this the pause would look
 * like a sensor fault and swallow an arming gesture. */
static void log_write_done(void) {
    if (!sensor_ok || shared_est.timestamp_us == 0) return;
    shared_est.timestamp_us = time_us_64();
    shared_est.ready = true;
}

/* Core 0, once per sensor tick. */
static void log_save_service(uint64_t now, float omega) {
    static uint64_t moving_us, next_us;
    if (armed_now || (sensor_ok && fabsf(omega) > LOG_STOPPED_RADS)) moving_us = now;
    uint64_t wait = sensor_ok ? LOG_STOPPED_US : LOG_NO_SENSOR_WAIT_US;
    if (now - moving_us < wait || fault_log_held(LOG_HOLD_USB)) {
        log_store_service(false);
        return;
    }
    if (now < next_us) return;
    log_store_result_t r = log_store_service(true);
    next_us = time_us_64() + LOG_STEP_US;
    if (r == LOG_STORE_SAVED) {
        log_saved_us = time_us_32();
        log_saved = true;
        usb_log_line("Flight log saved");
    } else if (r == LOG_STORE_FAILED) {
        usb_log_line("Flight log could not be saved");
    }
}

static head_led_status_t led_status(const crsf_state_t *rc, bool link_ok,
                                    bool est_ok, bool armed) {
    if (!sensor_ok || !est_ok) return HEAD_LED_IMU_FAULT;
    /* rc->valid latches on the first good frame, so a dead link after
     * that is a failsafe rather than "never connected". */
    if (!link_ok) return rc->valid ? HEAD_LED_FAILSAFE : HEAD_LED_NO_LINK;
    if (log_saved && !armed) {
        if (time_us_32() - log_saved_us < LOG_SAVED_SHOW_US) return HEAD_LED_LOG_SAVED;
        log_saved = false;
    }
    /* A latched halt keeps the low-battery code up even after the resting
     * pack has climbed back over the warning level. */
    if (battery_low() || !battery_ok()) return HEAD_LED_LOW_BATTERY;
    return armed ? HEAD_LED_ARMED : HEAD_LED_DISARMED;
}

/* ---- Core 1: Control (DSHOT + CRSF) ---- */

/* Motor rpm for the log, or 0 if the ESC has not answered for a while. */
static uint16_t log_fresh_rpm(const dshot_esc_t *esc, uint32_t now_ms) {
    if (esc->last_tele_ms == 0 || now_ms - esc->last_tele_ms > 20u) return 0;
    return esc->telemetry.rpm > 65535u ? 65535u : (uint16_t)esc->telemetry.rpm;
}

static volatile bool esc_ok;      /* both DSHOT drivers initialized */
static volatile bool motor_fault; /* a command frame was dropped: see motor_fault.h */

static void core1_control_loop(void) {
    /* Let core 0 park this core while it writes calibration to flash. */
    flash_safe_execute_core_init();

    bool prog = dshot_load_program(pio0);
    dshot_esc_t esc1, esc2;
    bool e1 = dshot_init(&esc1, pio0, PIN_DSHOT1);
    bool e2 = dshot_init(&esc2, pio0, PIN_DSHOT2);
    esc_ok = prog && e1 && e2;
    if (!esc_ok) {
        char msg[80];
        snprintf(msg, sizeof msg, "DSHOT init failed (prog=%d esc1=%d esc2=%d), arming disabled",
                 (int)prog, (int)e1, (int)e2);
        usb_log_line(msg);
    }

    crsf_init();
    rc_health_init();
    head_led_init();
    crsf_state_t rc = {0};

    arming_t arming;
    arming_init(&arming);

    /* Core 0 publishes at 2 kHz and this loop runs on its own clock, so some
     * iterations see no new estimate. Hold the last one across iterations
     * and track its age instead of running those ticks on zeros. */
    heading_estimate_t est = {0};
    imu_sample_t raw[IMU_COUNT] = {0};
    uint64_t est_us = 0;
    bool est_seen = false;
    uint32_t seen_fault_gen = 0;

    usb_log_line("Core 1 ready. Waiting for RC link...");

    uint32_t c1_last_us = time_us_32();
    float cal_base = CAL_THROTTLE_START;
    bool cal_save_prev = false, cal_allowed = false;
    uint32_t cal_saved_seen = 0, cal_rejected_seen = 0;

    while (1) {
        crsf_poll(&rc);
        /* Sampled after the poll so a frame is never stamped later than now. */
        uint32_t now = to_ms_since_boot(get_absolute_time());
        rc_health_update(rc.valid, rc.last_frame_ms, now);
        bool link_ok = rc_health_ok();

        /* Read latest estimate from core 0. */
        bool est_new = false;
        uint32_t irq = spin_lock_blocking(est_lock);
        if (shared_est.ready) {
            est = shared_est.est;
            memcpy(raw, shared_est.raw, sizeof raw);
            est_us = shared_est.timestamp_us;
            shared_est.ready = false;
            est_new = true;
        }
        spin_unlock(est_lock, irq);
        if (est_new) {
            est_seen = true;
            /* Show the heading the driver steers by, so the trim stick moves
             * the dot. */
            heading_estimate_t shown = est;
            shown.heading = wrap_0_2pi(est.heading - app_state.heading_trim);
            head_led_on_estimate(&shown, time_us_32());
        }
        /* A sensor fault that recovered still invalidates the estimate:
         * drop it and require a fresh low-to-high arming gesture. */
        if (sensor_fault_gen != seen_fault_gen) {
            seen_fault_gen = sensor_fault_gen;
            est_seen = false;
            arming_init(&arming);
        }
        bool est_ok = est_seen && (time_us_64() - est_us) < EST_STALE_TIMEOUT_US;

        /* Advance the estimate to "now": core 0 publishes at 2 kHz on
         * its own clock, so without this the drift modulation acts on a
         * heading up to a full sensor period old (12 deg at 4000 rpm). */
        heading_estimate_t now_est = est;
        if (est_ok) {
            float age_s = (float)(time_us_64() - est_us) * 1e-6f;
            now_est.heading = wrap_0_2pi(est.heading + est.omega * age_s);
        }

        crsf_state_t rc_seen = rc_lock_cal(&rc, link_ok, armed_now, &cal_allowed);
        rc_command_t rc_cmd = rc_to_command(&rc_seen, link_ok);
        battery_update(now, rc_cmd.arm_low);

        bool healthy = sensor_ok && est_ok && link_ok && battery_ok()
                       && esc_ok && !motor_fault;

        app_command_t cmd = rc_cmd.cmd;
        bool new_armed = arming_update(&arming, healthy, rc_cmd.arm_low, rc_cmd.arm_high);
        if (new_armed != cmd.armed) {
            fault_log_event(now, new_armed ? EVT_ARM : EVT_DISARM, (uint16_t)cmd.mode);
        }
        cmd.armed = new_armed;
        armed_now = new_armed;
        fault_log_set_armed(new_armed, now);

        uint32_t c1_now_us = time_us_32();
        fault_log_note_gap(c1_now_us - c1_last_us);
        float c1_dt = (float)(c1_now_us - c1_last_us) * 1e-6f;
        c1_last_us = c1_now_us;

        /* Left stick X nudges the heading reference ("front"), matching the
         * sim. Heading isn't absolutely observable, so this is a live trim. */
        float trim_stick = rc_trim_stick(&rc, link_ok);
        bool calibrating = rc_cmd.cal && new_armed;
        if (calibrating) app_creep_clear(&app_state);
        app_state_step(&app_state, &app_cfg, &now_est,
                       calibrating ? 0.0f : rc_trim_curve(trim_stick), c1_dt);

        bool wheels_known = now - esc1.last_tele_ms < 20 && now - esc2.last_tele_ms < 20;
        app_wheels_step(&app_state, &app_cfg, &now_est,
                        wheels_known ? 0.5f * (float)(esc1.telemetry.rpm + esc2.telemetry.rpm)
                                     : 0.0f, c1_dt);

        /* Calibrating: the same stick trims measured speed instead, and the
         * attack button saves a point. */
        cal_trim_stick = trim_stick;
        cal_active = calibrating;
        bool cal_save = calibrating && rc_cmd.cal_save;
        if (cal_save && !cal_save_prev) cal_save_requests++;
        cal_save_prev = cal_save;
        cal_base = cal_throttle_step(cal_base, calibrating, rc_cmd.cal_throttle_stick,
                                     app_cfg.attack_throttle_max, c1_dt);
        if (rc_cmd.cal) cmd.base = cal_base;
        if (cal_saved_count != cal_saved_seen) {
            cal_saved_seen = cal_saved_count;
            head_led_ack(true, c1_now_us);
        }
        if (cal_rejected_count != cal_rejected_seen) {
            cal_rejected_seen = cal_rejected_count;
            head_led_ack(false, c1_now_us);
        }

        float gyro_x, gyro_y;
        imu_gyro_xy(raw, &gyro_x, &gyro_y);
        app_wobble_step(&app_state, &app_cfg, &now_est, gyro_x, gyro_y, c1_dt);
        app_hold_step(&app_state, &app_cfg, &cmd, &now_est, c1_dt);
        app_jam_step(&app_state, &app_cfg, &cmd, &now_est, c1_dt);
        if (tricks_busy(&tricks)) app_state.jammed_s = 0.0f;
        trick_sense_t sense = {
            .gyro_z = imu_gyro_z(raw),
            .gyro_x = gyro_x, .gyro_y = gyro_y,
            .accel_z = imu_accel_z(raw),
            .rpm_a = now - esc1.last_tele_ms < 20 ? (float)esc1.telemetry.rpm : -1.0f,
            .rpm_b = now - esc2.last_tele_ms < 20 ? (float)esc2.telemetry.rpm : -1.0f,
        };
        tricks_side_step(&tricks, &app_cfg, &app_state, armed_now, &sense, c1_dt);
        on_its_back = app_state.upside_down;
        trick_out_t drive = tricks_tick(&tricks, &app_cfg, &cmd, &now_est, &app_state, &sense, c1_dt);
        app_motors_t m = drive.motors;

        /* A dropped frame means the ESC may still be executing an old
         * command; latch a fault so arming requires a fresh gesture. Always
         * send to both, so one dropped frame never skips the other motor. */
        bool sent1 = drive.esc_a ? dshot_send(&esc1, drive.esc_a) : dshot_set_throttle(&esc1, m.throttle_a);
        bool sent2 = drive.esc_b ? dshot_send(&esc2, drive.esc_b) : dshot_set_throttle(&esc2, m.throttle_b);
        motor_fault = motor_fault_update(motor_fault, sent1 && sent2,
                                         rc_cmd.arm_low);

        if (dshot_read_telemetry(&esc1)) esc1.last_tele_ms = now;
        if (dshot_read_telemetry(&esc2)) esc2.last_tele_ms = now;

        uint8_t faults = (!sensor_ok ? FAULT_IMU : 0) |
                         ((sensor_ok && !est_ok) ? FAULT_EST_STALE : 0) |
                         (!link_ok ? FAULT_RC_LINK : 0) |
                         (battery_low() ? FAULT_BAT_LOW : 0) |
                         (!battery_ok() ? FAULT_BAT_HALT : 0) |
                         (!esc_ok ? FAULT_ESC_INIT : 0) |
                         (motor_fault ? FAULT_MOTOR_DROP : 0);
        uint64_t now_us64 = time_us_64();
        uint64_t rc_age_us = rc.valid ? (uint64_t)(now - rc.last_frame_ms) * 1000u : UINT64_MAX;
        uint64_t est_age_us = est_seen ? now_us64 - est_us : UINT64_MAX;
        uint16_t batt_mv = (uint16_t)(battery_pack_voltage() * 1000.0f);

        /* Flight log: bounded stores only, no formatting here. */
        if (fault_log_due(c1_now_us, now, rc_cmd.test_log)) {
            fault_record_t rec = log_pack(&(log_inputs_t){
                .now_us = now_us64, .est = &now_est, .raw = raw, .cmd = &cmd, .motors = &m,
                .heading_trim = app_state.heading_trim,
                .rpm_a = log_fresh_rpm(&esc1, now), .rpm_b = log_fresh_rpm(&esc2, now),
                .batt_mv = batt_mv, .calibrating = calibrating, .faults = faults,
                .rc_age_us = rc_age_us, .est_age_us = est_age_us });
            fault_log_sample(&rec);
        }

        /* The only battery warning the driver gets while the LED is busy
         * showing the heading. */
        static uint32_t last_batt = 0;
        if (now - last_batt >= BATTERY_TELEMETRY_MS) {
            last_batt = now;
            crsf_send_battery(battery_pack_voltage());
        }

        /* Dashboard snapshot, 50 Hz. */
        static uint32_t last_dash = 0;
        if (now - last_dash >= 20) {
            last_dash = now;
            usb_log_set(rc.valid ? (uint16_t)(now - rc.last_frame_ms) : 0xFFFFu,
                        est_seen ? (uint16_t)(est_age_us / 1000u) : 0xFFFFu, batt_mv,
                        (uint16_t)esc1.telemetry.rpm, (uint16_t)esc2.telemetry.rpm,
                        faults, esc1.dropped + esc2.dropped,
                        cmd.armed ? 1u : 0u, (uint8_t)cmd.mode, esc_ok ? 1u : 0u,
                        motor_fault ? 1u : 0u,
                        now_est.heading * RAD_TO_DEG, now_est.omega);
            usb_log_esc(0, &esc1, now);
            usb_log_esc(1, &esc2, now);
        }
        usb_log_notice(now);
        usb_log_service();

        head_led_set_status(led_status(&rc, link_ok, est_ok, cmd.armed));
        head_led_tick(time_us_32());

        watchdog_feed_core1();
        sleep_us(CONTROL_LOOP_SLEEP_US);
    }
}

/* ---- Core 0: Sensor acquisition (main) ---- */

int main(void) {
    usb_log_init();
    usb_log_line("Holy Guacamole firmware starting...");

    app_config_default(&app_cfg);
    app_cfg.spin_dir = ROBOT_SPIN;
    app_cfg.tricks = ROBOT_TRICKS;
    app_cfg.follow_tilt = ROBOT_FOLLOW_TILT;

    int lock_num = spin_lock_claim_unused(true);
    est_lock = spin_lock_instance(lock_num);

    battery_init();

    /* On failure keep running with arming locked out, so core 1 can
     * blink the IMU-fault code instead of the board going dark. */
    sensor_ok = imu_init();
    ekf_init(&s_ekf, 0.0f);
    attitude_init(&s_attitude, false);
    bias_cal_init(&s_bias_cal);
    spin_cal_init(&s_spin_cal);
    spin_cal_table_t stored_cal;
    if (cal_store_read(&stored_cal) && spin_cal_load(&s_spin_cal, &stored_cal) &&
        s_spin_cal.table.count > 0) {
        usb_log_line("Speed calibration loaded from flash");
    } else {
        usb_log_line("No speed calibration stored: heading will drift");
    }
    if (!sensor_ok) usb_log_line("IMU init failed, arming disabled");

    fault_log_init();
    log_flash_init(log_may_write, log_write_done);
    log_store_init();
    fault_log_event((uint32_t)(time_us_64() / 1000u), EVT_BOOT, 0);

    watchdog_start(2000);
    multicore_launch_core1(core1_control_loop);

    uint64_t last_us = time_us_64();
    uint64_t next_health_us = last_us;
    float last_omega = 0.0f;

    while (1) {
        /* Everything here is 64-bit time. A 32-bit microsecond count handed
         * to busy_wait_until() is zero-extended into a deadline that is
         * always in the past once the clock passes 2^32 us (71.6 min), and
         * the loop then free-runs. */
        absolute_time_t tick_start = get_absolute_time();
        uint64_t t = to_us_since_boot(tick_start);
        float dt = (float)(t - last_us) * 1e-6f;
        last_us = t;

        /* Catch a sensor that reset itself or dropped off the bus, and
         * re-configure it if the mismatch can be recovered. */
        if (t >= next_health_us) {
            next_health_us = t + 250000;
            uint8_t who[IMU_COUNT];
            imu_probe_who(who);
            usb_log_imu(who);
            if (!imu_health_check()) {
                fault_log_event((uint32_t)(t / 1000u), EVT_FAULT_SET, FAULT_IMU);
                sensor_ok = false;
                /* Invalidate the published estimate so core 1 sees the fault
                 * even if reinit succeeds immediately. */
                uint32_t irq = spin_lock_blocking(est_lock);
                shared_est.ready = false;
                spin_unlock(est_lock, irq);
                sensor_ok = imu_reinit();
                fault_log_event((uint32_t)(t / 1000u), EVT_SENSOR_REINIT, sensor_ok ? 1u : 0u);
                if (sensor_ok) {
                    sensor_fault_gen++;
                    fault_log_event((uint32_t)(t / 1000u), EVT_FAULT_CLEAR, FAULT_IMU);
                }
            }
        }

        if (sensor_ok) {
            imu_sample_t samples[IMU_COUNT];
            imu_read_all(samples);
            mat_t z;
            imu_samples_to_meas(samples, &z);

            bool zupt = bias_cal_update(&s_bias_cal, &z, armed_now);
            {
                float raw_z[MEAS_DIM];
                for (int i = 0; i < MEAS_DIM; i++) raw_z[i] = mat_get(&z, i, 0);
                usb_log_meas(raw_z, bias_cal_is_locked(&s_bias_cal),
                             bias_cal_is_stationary(&s_bias_cal),
                             s_bias_cal.quiet_count);
            }
            bias_cal_apply(&s_bias_cal, &z);

            float gyro_x, gyro_y;
            imu_gyro_xy(samples, &gyro_x, &gyro_y);
            usb_log_gyro(gyro_x, gyro_y, imu_gyro_z(samples));
            if (zupt) gyro_x = gyro_y = 0.0f;
            if (app_cfg.follow_tilt) attitude_unrock(&z, gyro_x, gyro_y);

            heading_estimate_t est;
            if (zupt) {
                ekf_zupt(&s_ekf);
                est.heading = ekf_heading_wrapped(&s_ekf);
                est.omega = 0.0f;
                est.alpha = 0.0f;
            } else {
                est = heading_ekf_step(&s_ekf, &z, dt);
            }
            if (app_cfg.follow_tilt)
                est.heading = attitude_step(&s_attitude, gyro_x, gyro_y, est.heading, on_its_back, dt);
            spin_cal_service(&z, est.omega, dt, zupt);
            last_omega = est.omega;

            uint32_t irq = spin_lock_blocking(est_lock);
            shared_est.est = est;
            memcpy(shared_est.raw, samples, sizeof shared_est.raw);
            shared_est.timestamp_us = t;
            shared_est.ready = true;
            spin_unlock(est_lock, irq);
        }

        log_save_service(t, last_omega);

        battery_sample();
        watchdog_feed();
        busy_wait_until(delayed_by_us(tick_start, SENSOR_PERIOD_US));
    }
}
