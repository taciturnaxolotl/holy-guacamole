/*
 * Compare driving tactics over many simulated two-minute fights.
 *
 *   strategy [fights per case] [key=value ...]
 *
 * Keys change one assumption for the whole run: mu, stiffness, wheel_j, r,
 * amps, arena, delay, cal, phase, margin (grip control, 0 = off), free (its
 * omega_free), authority, cruise (rpm level), base_attack, bounce, head_start,
 * opp_tough, melty_tough.
 * arena is the full width in metres.
 * opponent=0..6, or its name, runs only that one, so several copies can run side by side.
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

/* A number and nothing else, within [lo, hi]. */
static float number(const char *arg, const char *text, float lo, float hi) {
    char *end;
    float v = strtof(text, &end);
    if (end == text || *end != '\0' || !(v >= lo && v <= hi)) {
        fprintf(stderr, "%s: expected a number from %g to %g\n", arg, (double)lo, (double)hi);
        exit(2);
    }
    return v;
}

/* -1 leaves the tactic's own value alone. */
typedef struct { float opponent, tactic, stick, reset, go, quit, arena; } picks_t;

static void set_option(match_config_t *c, picks_t *k, const char *arg) {
    const struct { const char *key; float *to, lo, hi; } keys[] = {
        { "opponent", &k->opponent, 0, OPP_KIND_COUNT - 1 },
        { "tactic", &k->tactic, 0, (float)(tactic_count - 1) },
        { "stick", &k->stick, 0, 1 },
        { "reset", &k->reset, 0, 1 },
        { "go", &k->go, 0, 6000 },
        { "quit", &k->quit, 0, 6000 },
        { "arena", &k->arena, 0.6f, 20 },
        { "mu", &c->plant.tyre_mu, 0.05f, 3 },
        { "stiffness", &c->plant.tyre_stiffness, 1, 1000 },
        { "wheel_j", &c->plant.wheel_inertia, 1e-7f, 1e-3f },
        { "r", &c->plant.motor_r, 0.001f, 10 },
        { "amps", &c->plant.current_limit_a, 0.1f, 200 },
        { "delay", &c->driver.delay_s, 0, PILOT_DELAY_MAX_S },
        { "cal", &c->speed_cal_error, -0.2f, 0.2f },
        { "phase", &c->control.drift_phase, -7, 7 },
        { "margin", &c->control.slip_margin, 0, 1 },
        { "free", &c->control.omega_free, 1, 5000 },
        { "cruise", &c->control.rpm_high, 0, 6000 },
        { "head_start", &c->head_start_s, 0, 60 },
        { "authority", &c->control.max_authority, 0, 1 },
        { "base_attack", &c->control.attack_throttle_max, 0, 1 },
        { "bounce", &c->plant.wall_restitution, 0, 1 },
        { "opp_tough", &c->opponent_tough_j, 1, 1e9f },
        { "melty_tough", &c->melty_tough_j, 1, 1e9f },
    };
    const char *text = strchr(arg, '=') + 1;
    size_t len = (size_t)(text - arg - 1);
    if (len == 8 && strncmp(arg, "opponent", len) == 0) {
        for (int o = 0; o < OPP_KIND_COUNT; o++) {
            if (strcmp(text, opponent_names[o]) == 0) {
                k->opponent = (float)o;
                return;
            }
        }
    }
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        if (strlen(keys[i].key) == len && strncmp(keys[i].key, arg, len) == 0) {
            *keys[i].to = number(arg, text, keys[i].lo, keys[i].hi);
            return;
        }
    }
    fprintf(stderr, "unknown option %s\n", arg);
    exit(2);
}

int main(int argc, char **argv) {
    match_config_t cfg;
    match_config_default(&cfg);
    int fights = 20;
    picks_t k = { -1, -1, -1, -1, -1, -1, 2.0f * cfg.plant.arena_half_m };
    for (int i = 1; i < argc; i++) {
        if (strchr(argv[i], '=')) set_option(&cfg, &k, argv[i]);
        else fights = (int)number(argv[i], argv[i], 1, 1e6f);
    }
    cfg.plant.arena_half_m = 0.5f * k.arena;

    printf("opponent\ttactic\twin%%\tloss%%\tko_s\tbig_hits\tover20J_per_min\tJ_per_hit\trpm_at_hit\t"
           "taken_J\tpins\tmean_rpm\tslow_s\tled_deg\tmAh\n");
    static match_t m;
    for (int o = 0; o < OPP_KIND_COUNT; o++) {
        if (k.opponent >= 0.0f && o != (int)k.opponent) continue;
        for (int t = 0; t < tactic_count; t++) {
            if (k.tactic >= 0.0f && t != (int)k.tactic) continue;
            tactic_t tac = tactics[t];
            if (k.stick >= 0.0f) tac.approach_stick = k.stick;
            if (k.reset >= 0.0f) tac.reset_stick = k.reset;
            if (k.go >= 0.0f) tac.go_rpm = k.go;
            if (k.quit >= 0.0f) tac.quit_rpm = k.quit;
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
