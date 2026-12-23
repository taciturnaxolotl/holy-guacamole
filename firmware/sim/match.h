#pragma once

/*
 * One simulated fight: plant + opponent + the real estimator and controller,
 * run at the firmware's 2 kHz.
 *
 * Anything can drive it. Fill in a pilot_out_t (sticks and attack button) and
 * call match_step(); match_autopilot() does that with the simulated driver.
 * For code that wants to replace the firmware's control path as well,
 * match_step_command() takes an app_command_t.
 */

#include "app/control_loop.h"
#include "estimation/ekf.h"
#include "opponent.h"
#include "pilot.h"
#include "plant.h"

#define MATCH_DT 0.0005f

typedef struct {
    plant_params_t plant;
    app_config_t   control;
    opponent_kind_t opponent;
    driver_t       driver;        /* also the opponent's reaction time */
    float          head_start_s;  /* the opponent waits this long, and the
                                   * melty spins up in place meanwhile */
    float          speed_cal_error; /* fraction left after LED calibration */
    /* Referee. Damage is a stand-in for parts breaking: how much hit energy
     * each robot takes before it stops. Only hits of BIG_HIT_J or more count.
     * These are guesses; compare tactics with them, don't predict fights. */
    float          opponent_tough_j;
    float          melty_tough_j;
    uint64_t       seed;
} match_config_t;

void match_config_default(match_config_t *c);

/* Contacts closer together than this count as one hit. */
#define HIT_GAP_S 0.15f
#define BIG_HIT_J 10.0f

/* MRCA: a pin is broken up after 5 s. Stuck means in contact and slow. */
#define PIN_LIMIT_S 5.0f
#define PIN_RPM 1200.0f

typedef enum { MATCH_RUNNING = 0, MATCH_WON, MATCH_LOST } match_result_t;

typedef struct {
    float t, rpm_before, rpm_after;
    float dealt_j, taken_j;
    float heading_jump;   /* rad: how far the hit knocked the estimate off */
} hit_t;

#define MATCH_MAX_HITS 256

typedef struct {
    match_config_t cfg;
    plant_t *plant;
    opponent_t opp;
    ekf_t ekf;
    app_state_t state;
    heading_estimate_t est;
    app_motors_t motors;
    pilot_t pilot;
    float led_error;      /* true minus displayed heading at the last LED flash */
    float shown_prev;
    float t;
    uint32_t tick;

    hit_t hits[MATCH_MAX_HITS];
    int   hit_count;
    float since_contact, err_before, wall_j;
    bool  in_hit;
    double rpm_sum, led_abs_sum;
    float  slow_s;        /* time under 1500 rpm after the first spin-up */
    bool   spun_up;
    float  dealt_big_j, taken_j;    /* towards the toughness limits */
    float  pin_s;
    int    pins;
    match_result_t result;
} match_t;

/* Put both robots back on their starting spots, stopped, as a referee would
 * after a pin. The score and clock carry on. */
void match_separate(match_t *m);

/* Set up both robots 1.8 m apart, stopped. Returns false if out of memory. */
bool match_init(match_t *m, const match_config_t *c, const tactic_t *t);
void match_free(match_t *m);

void match_step_command(match_t *m, const app_command_t *cmd, float trim_stick);
void match_step(match_t *m, const pilot_out_t *in);

/* What the simulated driver would do now. Cheap: it thinks at 100 Hz. Call it
 * once per tick whether or not its answer is used, since it also steers the
 * opponent. */
pilot_out_t match_autopilot(match_t *m);

float match_rpm(const match_t *m);
