#include "match.h"

#include "estimation/heading_ekf.h"
#include "math/angle.h"

#include <math.h>
#include <stddef.h>

#define PILOT_TICKS ((int)(PILOT_PERIOD_S / MATCH_DT + 0.5f))

void match_config_default(match_config_t *c) {
    *c = (match_config_t){0};
    plant_params_default(&c->plant);
    app_config_default(&c->control);
    /* The constant part of the drive delay, which a driver takes out on the
     * bench. See docs/driving.md. */
    c->control.drift_phase = 0.70f;
    /* Off in the firmware's defaults until it has been tried on the robot. */
    c->control.slip_margin = 0.18f;
    c->opponent = OPP_RAMMER;
    driver_default(&c->driver);
    c->speed_cal_error = 0.001f;
    c->opponent_tough_j = 150.0f;
    c->melty_tough_j = 150.0f;
    c->seed = 1;
}

void match_separate(match_t *m) {
    float x = m->cfg.plant.arena_half_m - 0.32f;
    opponent_t *o = &m->opp;
    o->x = x;
    o->y = o->vx = o->vy = o->omega = 0.0f;
    o->heading = 3.14159265f;
    plant_set_pose(m->plant, -x, 0.0f, 0.0f, 0.0f);
    plant_kick_omega(m->plant, -plant_true_omega(m->plant));
}

bool match_init(match_t *m, const match_config_t *c, const tactic_t *t) {
    *m = (match_t){0};
    m->cfg = *c;
    m->plant = plant_create_params(c->seed, &c->plant);
    if (!m->plant) return false;
    imu_synth_t *imu = plant_synth(m->plant);
    imu->enable_nonlinearity = false;   /* calibrated, apart from: */
    imu->accel_gain_error = 2.0f * c->speed_cal_error;

    opponent_init(&m->opp, c->opponent);
    match_separate(m);
    plant_set_opponent(m->plant, &m->opp);
    ekf_init(&m->ekf, 0.0f);
    pilot_init(&m->pilot, t, &c->driver, c->seed);
    return true;
}

void match_free(match_t *m) {
    plant_destroy(m->plant);
    m->plant = NULL;
}

float match_rpm(const match_t *m) {
    return plant_true_omega(m->plant) * RAD_S_TO_RPM;
}

static float heading_error(const match_t *m) {
    return wrap_pi(plant_true_heading(m->plant) - m->est.heading);
}

static void log_contacts(match_t *m, float rpm_before) {
    plant_contacts_t c = plant_take_contacts(m->plant);
    m->wall_j += c.wall_j;
    float dealt = c.tooth_j + c.body_j, taken = c.opp_weapon_j;
    m->since_contact += MATCH_DT;
    if (dealt > 0.05f || taken > 0.0f) {
        if (!m->in_hit && m->hit_count < MATCH_MAX_HITS) {
            m->in_hit = true;
            m->hits[m->hit_count] = (hit_t){ .t = m->t, .rpm_before = rpm_before };
            m->err_before = heading_error(m);
        }
        m->since_contact = 0.0f;
    }
    if (!m->in_hit) return;
    hit_t *h = &m->hits[m->hit_count];
    h->dealt_j += dealt;
    h->taken_j += taken;
    h->rpm_after = match_rpm(m);
    if (m->since_contact > HIT_GAP_S) {
        if (h->dealt_j >= BIG_HIT_J) m->dealt_big_j += h->dealt_j;
        m->taken_j += h->taken_j;
        if (m->result == MATCH_RUNNING) {
            if (m->taken_j >= m->cfg.melty_tough_j) m->result = MATCH_LOST;
            else if (m->dealt_big_j >= m->cfg.opponent_tough_j) m->result = MATCH_WON;
        }
        h->heading_jump = wrap_pi(heading_error(m) - m->err_before);
        m->hit_count++;
        m->in_hit = false;
    }
}

void match_step_command(match_t *m, const app_command_t *cmd, float trim_stick) {
    mat_t z;
    float rpm = match_rpm(m);
    plant_read_imu(m->plant, &z, MATCH_DT);
    m->est = heading_ekf_step(&m->ekf, &z, MATCH_DT);
    app_state_step(&m->state, &m->cfg.control, &m->est, trim_stick, MATCH_DT);

    float shown = wrap_0_2pi(m->est.heading - m->state.heading_trim);
    if (m->shown_prev - shown > 3.14159265f)
        m->led_error = wrap_pi(plant_true_heading(m->plant) - shown);
    m->shown_prev = shown;

    app_hold_step(&m->state, &m->cfg.control, cmd, &m->est, MATCH_DT);
    m->motors = app_control_tick(&m->cfg.control, cmd, &m->est, &m->state, MATCH_DT);
    plant_step(m->plant, m->motors.throttle_a, m->motors.throttle_b, MATCH_DT);
    log_contacts(m, rpm);

    bool stuck = (m->in_hit || m->since_contact < 0.5f) && fabsf(rpm) < PIN_RPM;
    m->pin_s = stuck ? m->pin_s + MATCH_DT : 0.0f;
    if (m->pin_s > PIN_LIMIT_S) {
        m->pins++;
        m->pin_s = 0.0f;
        match_separate(m);
    }

    if (rpm > 2500.0f) m->spun_up = true;
    if (m->spun_up && rpm < 1500.0f) m->slow_s += MATCH_DT;
    m->rpm_sum += (double)rpm;
    m->led_abs_sum += (double)fabsf(m->led_error);
    m->t += MATCH_DT;
    m->tick++;
}

void match_step(match_t *m, const pilot_out_t *in) {
    app_command_t cmd = {0};
    bool waiting = m->t < m->cfg.head_start_s;
    cmd.armed = true;
    cmd.mode = DRIVE_MODE_DRIFT;
    cmd.speed = SPEED_HIGH;     /* as rc_to_command() */
    cmd.attack = in->attack;
    if (in->brake) {
        cmd.speed = SPEED_OFF;
        cmd.attack = false;
        waiting = true;         /* nor steer */
    }
    cmd.stick_x = waiting ? 0.0f : in->stick_x;
    cmd.stick_y = waiting ? 0.0f : in->stick_y;
    match_step_command(m, &cmd, in->trim);
}

pilot_out_t match_autopilot(match_t *m) {
    if (m->tick % (uint32_t)PILOT_TICKS != 0) return m->pilot.out;
    sight_t now;
    plant_position(m->plant, &now.x, &now.y);
    plant_velocity(m->plant, &now.vx, &now.vy);
    now.rpm = match_rpm(m);
    now.opp_x = m->opp.x;   now.opp_y = m->opp.y;
    now.opp_vx = m->opp.vx; now.opp_vy = m->opp.vy;
    now.opp_heading = m->opp.heading;
    now.opp_type = m->opp.wedge ? FOE_WEDGE
                 : m->opp.weapon_type == WEAPON_VERTICAL ? FOE_VERTICAL
                 : m->opp.weapon_type == WEAPON_BAR ? FOE_BAR : FOE_PLAIN;
    now.opp_weapon_slow = m->opp.weapon < 0.4f;
    now.opp_stunned = m->opp.stun_left > 0.0f;
    now.led_error = m->led_error;
    pilot_out_t out = pilot_step(&m->pilot, &now, m->cfg.plant.arena_half_m);

    const sight_t *late = pilot_delayed(&m->pilot, m->cfg.driver.delay_s);
    opponent_steer(&m->opp, late->x, late->y, late->vx, late->vy, late->rpm / RAD_S_TO_RPM,
                   m->cfg.plant.arena_half_m, PILOT_PERIOD_S);
    if (m->t < m->cfg.head_start_s) opponent_command(&m->opp, 0.0f, 0.0f);
    return out;
}
