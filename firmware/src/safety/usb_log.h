#pragma once

/*
 * Flight firmware USB port: non-blocking log export + pre-match dashboard.
 *
 * The firmware owns TinyUSB directly (no pico stdio on USB); usb_log_service()
 * is the single TinyUSB caller and is invoked from the control loop once per
 * tick. Output is queued into a bounded ring and drained only as CDC TX space
 * allows: with no host draining, lines are dropped rather than blocking.
 * Enumeration, SET_CONTROL_LINE_STATE and the 1200-baud reset callback all
 * run inside tud_task() from that same single caller.
 *
 * Host protocol: ASCII lines, so `cat /dev/cu.usbmodem*` shows status, and
 * you can send commands with any terminal:
 *   STATUS   one-line status snapshot (also sent on connect)
 *   DUMP     pause capture, print the RAM log as text, resume
 *   LOGS     list the logs saved in flash, newest first
 *   BBEGIN n / BREAD start count / BEND
 *            binary download of saved log n (1 = newest), or of the RAM log
 *            with n = 0 or no n. docs/logging.md has the format.
 *   CAL      list the stored speed-calibration points
 *   CALCLEAR forget them (ignored while armed)
 *   GYRO     how fast the robot is turning about its own x, y and z, deg/s
 *   HELP     list commands
 */

#include <stdbool.h>
#include <stdint.h>

#include "estimation/spin_cal.h"

void usb_log_init(void);
void usb_log_service(void);      /* cheap; safe to call each control tick */
void usb_log_notice(uint32_t now_ms);
void usb_log_line(const char *s); /* queue a status line (boot messages etc.) */

/* Publish one snapshot used by STATUS and by the dump header. */
void usb_log_set(uint16_t rc_age, uint16_t est_age, uint16_t mv,
                 uint16_t esc1_rpm, uint16_t esc2_rpm,
                 uint16_t faults, uint16_t esc_dropped,
                 uint8_t armed, uint8_t mode, uint8_t esc_ok, uint8_t motor_fault,
                 float heading_deg, float omega);

/* Per-IMU WHO_AM_I bytes (0xFF = no answer), refreshed by the health probe. */
void usb_log_imu(const uint8_t who[3]);

/* Latest raw SI measurements + bias_cal state (queried via IMU command). */
void usb_log_meas(const float z[7], bool cal_locked, bool cal_stationary, uint32_t quiet_count);

/* The robot's own turning rates, rad/s, for the GYRO command. */
void usb_log_gyro(float x, float y, float z);

/* Speed-calibration state for the CAL command. Written by core 0. */
void usb_log_cal(const spin_cal_table_t *t, float trim, bool unsaved);

/* True once per CALCLEAR command. */
bool usb_log_take_cal_clear(void);

/* Per-ESC detail snapshot (idx 0/1), refreshed each record tick. */
struct dshot_esc;
void usb_log_esc(uint8_t idx, const struct dshot_esc *esc, uint32_t now_ms);
