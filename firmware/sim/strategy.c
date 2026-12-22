/*
 * Compare driving tactics over many simulated two-minute fights.
 *
 *   strategy [fights per case] [key=value ...]
 *
 * Keys change one assumption for the whole run: mu, stiffness, wheel_j, r,
 * amps, arena, delay, cal, phase, margin (grip control, 0 = off), free (its
 * omega_free), authority, cruise (rpm level), base_attack, bounce, head_start,
 * opp_tough, melty_tough.
 * opponent=0..6 runs only that one, so several copies can run side by side.
 * tactic=N runs only that tactic, and stick, reset, go and quit change every
 * tactic's approach stick, getaway stick and rpm thresholds.
 * Prints one tab-separated row per opponent and tactic.
 */

#include "match.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIGHT_S 120.0f

static const char *const opponent_names[OPP_KIND_COUNT] = {
    "rammer", "vert", "patient", "still", "wedge", "bar", "drum"
};

static bool set_option(match_config_t *c, const char *arg) {
    const char *eq = strchr(arg, '=');
    if (!eq) return false;
    float v = strtof(eq + 1, NULL);
    const struct { const char *key; float *to; } keys[] = {
        { "mu", &c->plant.tyre_mu },
        { "stiffness", &c->plant.tyre_stiffness },
        { "wheel_j", &c->plant.wheel_inertia },
        { "r", &c->plant.motor_r },
        { "amps", &c->plant.current_limit_a },
        { "arena", &c->plant.arena_half_m },
        { "delay", &c->driver.delay_s },
        { "cal", &c->speed_cal_error },
        { "phase", &c->control.drift_phase },
        { "margin", &c->control.slip_margin },
        { "free", &c->control.omega_free },
        { "cruise", &c->control.rpm_high },
        { "head_start", &c->head_start_s },
        { "authority", &c->control.max_authority },
        { "base_attack", &c->control.attack_throttle_max },
        { "bounce", &c->plant.wall_restitution },
        { "opp_tough", &c->opponent_tough_j },
        { "melty_tough", &c->melty_tough_j },
    };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        if (strlen(keys[i].key) == (size_t)(eq - arg) &&
            strncmp(keys[i].key, arg, (size_t)(eq - arg)) == 0) {
            *keys[i].to = v;
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv) {
    match_config_t cfg;
    match_config_default(&cfg);
    int fights = 20, only = -1, only_tactic = -1;
    float stick = -1.0f, reset = -1.0f, go = -1.0f, quit = -1.0f;
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "opponent=", 9) == 0) {
            only = atoi(argv[i] + 9);
        } else if (strncmp(argv[i], "tactic=", 7) == 0) {
            only_tactic = atoi(argv[i] + 7);
        } else if (strncmp(argv[i], "stick=", 6) == 0) {
            stick = strtof(argv[i] + 6, NULL);
        } else if (strncmp(argv[i], "reset=", 6) == 0) {
            reset = strtof(argv[i] + 6, NULL);
        } else if (strncmp(argv[i], "go=", 3) == 0) {
            go = strtof(argv[i] + 3, NULL);
        } else if (strncmp(argv[i], "quit=", 5) == 0) {
            quit = strtof(argv[i] + 5, NULL);
        } else if (strchr(argv[i], '=')) {
            if (!set_option(&cfg, argv[i])) {
                fprintf(stderr, "unknown option %s\n", argv[i]);
                return 2;
            }
        } else {
            fights = atoi(argv[i]);
        }
    }
    if (fights < 1) fights = 1;

    printf("opponent\ttactic\twin%%\tloss%%\tko_s\tbig_hits\tover20J_per_min\tJ_per_hit\trpm_at_hit\t"
           "taken_J\tpins\tmean_rpm\tslow_s\tled_deg\tmAh\n");
    static match_t m;
    for (int o = 0; o < OPP_KIND_COUNT; o++) {
        if (only >= 0 && o != only) continue;
        for (int t = 0; t < tactic_count; t++) {
            if (only_tactic >= 0 && t != only_tactic) continue;
            tactic_t tac = tactics[t];
            if (stick >= 0.0f) tac.approach_stick = stick;
            if (reset >= 0.0f) tac.reset_stick = reset;
            if (go >= 0.0f) tac.go_rpm = go;
            if (quit >= 0.0f) tac.quit_rpm = quit;
            double win = 0, loss = 0, ko = 0, big = 0, joules = 0, rpm_hit = 0;
            double hard = 0, secs = 0, taken = 0, pins = 0, mean = 0, slow = 0, led = 0, mah = 0;
            for (int f = 0; f < fights; f++) {
                match_config_t c = cfg;
                c.opponent = (opponent_kind_t)o;
                c.seed = 1000u + (uint64_t)f;
                if (f & 1) c.speed_cal_error = -c.speed_cal_error;
                if (!match_init(&m, &c, &tac)) return 1;
                while (m.t < FIGHT_S && m.result == MATCH_RUNNING) {
                    pilot_out_t in = match_autopilot(&m);
                    match_step(&m, &in);
                }
                win += m.result == MATCH_WON;
                loss += m.result == MATCH_LOST;
                if (m.result == MATCH_WON) ko += m.t;
                for (int i = 0; i < m.hit_count; i++) {
                    const hit_t *h = &m.hits[i];
                    if (h->dealt_j < BIG_HIT_J) continue;
                    big += 1;
                    hard += h->dealt_j >= 20.0f;
                    joules += h->dealt_j;
                    rpm_hit += h->rpm_before;
                }
                secs += m.t;
                taken += m.taken_j;
                pins += m.pins;
                mean += m.rpm_sum / m.tick;
                led += m.led_abs_sum / m.tick * 57.2958;
                slow += m.slow_s;
                mah += plant_battery_mah(m.plant);
                match_free(&m);
            }
            double n = fights, h = big > 0 ? big : 1;
            printf("%s\t%s\t%.0f\t%.0f\t%.0f\t%.1f\t%.1f\t%.1f\t%.0f\t%.0f\t%.1f\t%.0f\t%.1f\t%.0f\t%.0f\n",
                   opponent_names[o], tactics[t].name, 100 * win / n, 100 * loss / n,
                   win > 0 ? ko / win : 0.0, big / n, 60 * hard / secs, joules / h, rpm_hit / h,
                   taken / n, pins / n, mean / n, slow / n, led / n, mah / n);
        }
    }
    return 0;
}
