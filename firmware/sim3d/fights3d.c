/*
 * Matches in 3D, from the command line.
 *
 *   fights3d run [fights] [setting=value ...]   results against one opponent
 *   fights3d record [setting=value ...]         one match as JSON, for the replay page
 *
 * Settings: opponent (rammer, vertical, wedge, bar, drum), tactic (number, from
 * sim/pilot.c), seed, tough (J), mu, tread, camera (0 or 1), step (s),
 * head_start (s), contact (s), damping, stun (s/J), wheels (inertia, times the
 * default), amps (per motor),
 * steer (stop steering past this wheelspin, 0 = never), hold and hold_until (no
 * steering until spun up), beginner (0 or 1: a clumsy person), and any of the
 * all-in-one driver's in brain/brain.h.
 * Run it from firmware/, or set FOES_DIR.
 */

#include "match3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static match3d_t m;

static bool set(match3d_config_t *c, const char *arg) {
    const char *eq = strchr(arg, '=');
    if (!eq) return false;
    size_t n = (size_t)(eq - arg);
    const char *v = eq + 1;
#define IS(name) (n == strlen(name) && strncmp(arg, name, n) == 0)
    if (IS("opponent")) {
        for (int k = 0; k < OPP_KIND_COUNT; k++) {
            const char *name = match3d_foe_name((opponent_kind_t)k);
            if (name && strcmp(name, v) == 0) {
                c->opponent = (opponent_kind_t)k;
                return true;
            }
        }
        return false;
    }
    char *rest;
    double x = strtod(v, &rest);
    if (rest == v || *rest) return false;
    if (IS("tactic") && x >= 0 && x < tactic_count) c->tactic = (int)x;
    else if (IS("seed") && x >= 0) c->seed = (unsigned)x;
    else if (IS("tough") && x > 0) c->tough_j = x;
    else if (IS("mu") && x > 0) c->tyre_mu = x;
    else if (IS("tread") && x > 0) c->tread = x;
    else if (IS("step") && x > 0 && x <= 1e-4) c->step_s = x;
    else if (IS("head_start") && x >= 0) c->head_start_s = x;
    else if (IS("contact") && x > 0) c->contact_s = x;
    else if (IS("damping") && x > 0) c->contact_damping = x;
    else if (IS("stun") && x >= 0) c->stun_s_per_j = x;
    else if (IS("wheels") && x > 0) c->wheel_inertia = x;
    else if (IS("amps") && x > 0) c->battery_a = x;
    else if (IS("steer") && x >= 0) c->steer_slip_max = x;
    else if (IS("hold") && x >= 0) c->hold_below = x;
    else if (IS("hold_until") && x >= 0) c->hold_until = x;
    else if (IS("beginner")) c->beginner = x != 0;
    else if (IS("camera")) c->camera = x != 0;
    else {
        float *tune = (float *)&c->tune;
        for (int i = 0; i < BRAIN_TUNINGS; i++)
            if (IS(brain_tuning_names[i])) {
                tune[i] = (float)x;
                return true;
            }
        return false;
    }
#undef IS
    return true;
}

static int run(const match3d_config_t *c, const char *dir, int fights) {
    int won = 0, ends[END_VOID + 1] = {0}, hits_us = 0, hits_them = 0, flips_us = 0,
        flips_them = 0, pins = 0;
    double t = 0, dealt = 0, taken = 0, rpm = 0, path = 0, air = 0, big_us = 0, big_them = 0,
           wall = 0, floor = 0;
    for (int i = 0; i < fights; i++) {
        match3d_config_t k = *c;
        k.seed += (unsigned)i;
        if (!match3d_init(&m, &k, dir)) return 1;
        while (m.end == END_NONE) match3d_step(&m, NULL);
        won += match3d_won(m.end);
        ends[m.end]++;
        t += match3d_time(&m);
        dealt += m.hurt_foe;
        taken += m.hurt_melty;
        rpm += m.rpm_sum * TICK_S;
        path += m.path;
        hits_us += m.hits_melty;
        hits_them += m.hits_foe;
        flips_us += m.flips_melty;
        flips_them += m.flips_foe;
        pins += m.pins;
        wall += m.w.lost_wall;
        floor += m.w.lost_floor;
        air = fmax(air, m.air_max);
        big_us = fmax(big_us, m.biggest_melty);
        big_them = fmax(big_them, m.biggest_foe);
        match3d_free(&m);
    }
    printf("%-8s %-22s won %2d of %2d, %3.0f s; dealt %3.0f J in %4.1f hits (most %3.0f), took %3.0f J "
           "in %4.1f (most %3.0f); %4.0f rpm, %.2f m/s; flipped us %.1f them %.1f, pins %.1f, "
           "walls took %.0f J and floor %.0f, "
           "highest %.0f cm |", match3d_foe_name(c->opponent), tactics[c->tactic].name, won, fights,
           t / fights, dealt / fights, (double)hits_them / fights, big_them, taken / fights,
           (double)hits_us / fights, big_us, rpm / t, path / t, (double)flips_us / fights,
           (double)flips_them / fights, (double)pins / fights, wall / fights, floor / fights, air * 100);
    for (int e = END_WE_BROKE; e <= END_VOID; e++)
        if (ends[e]) printf(" %s %d", match3d_end_name((end_t)e), ends[e]);
    printf("\n");
    return 0;
}

/* Every 4 ms: both poses (0.1 mm, quaternion / 30000), the weapon's angle, rpm,
 * the LED error, damage to each (0.01 J), sticks and the time since contact. */
static int record(const match3d_config_t *c, const char *dir) {
    if (!match3d_init(&m, c, dir)) return 1;
    printf("{\"foe\":\"%s\",\"driver\":\"%s\",\"dt\":0.004,\"tough\":%g,\"frames\":[",
           match3d_foe_name(c->opponent), tactics[c->tactic].name, c->tough_j);
    double over = -1.0;
    for (int i = 0; over < 0.0 || match3d_time(&m) < over + 1.5; i++) {
        if (i % 8 == 0) {
            const world3d_t *w = &m.w;
            const mjtNum *q = w->d->qpos + w->melty_q, *f = w->d->qpos + w->foe_q;
            printf("%s[", i ? "," : "");
            for (int k = 0; k < 14; k++) {
                const mjtNum *from = k < 7 ? q : f;
                printf("%.0f,", from[k % 7] * (k % 7 < 3 ? 1e4 : 3e4));
            }
            double a = w->has_weapon ? remainder(w->d->qpos[w->weapon_q], 6.2831853) : 0.0;
            printf("%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f]", a * 1e4, world3d_rpm(w),
                   (double)w->led_error * 1e4, fmin(m.hurt_melty * 100, 32000),
                   fmin(m.hurt_foe * 100, 32000), (double)m.pilot.out.stick_x * 1e4,
                   (double)m.pilot.out.stick_y * 1e4);
        }
        end_t was = m.end;
        match3d_step(&m, NULL);
        if (over >= 0.0) m.end = was;
        else if (m.end != END_NONE) over = match3d_time(&m);
    }
    printf("],\"end\":\"%s\",\"won\":%s,\"time\":%.1f}\n", match3d_end_name(m.end),
           match3d_won(m.end) ? "true" : "false", over);
    match3d_free(&m);
    return 0;
}

int main(int argc, char **argv) {
    const char *dir = getenv("FOES_DIR");
    if (!dir) dir = "sim3d/foes";
    match3d_config_t c;
    match3d_config_default(&c);
    bool running = argc > 1 && strcmp(argv[1], "run") == 0;
    if (!running && !(argc > 1 && strcmp(argv[1], "record") == 0)) {
        fprintf(stderr, "usage: fights3d run [fights] | record [setting=value ...]\n");
        return 2;
    }
    int fights = 8;
    for (int i = 2; i < argc; i++) {
        if (running && i == 2 && atoi(argv[i]) > 0) {
            fights = atoi(argv[i]);
        } else if (!set(&c, argv[i])) {
            fprintf(stderr, "what is \"%s\"?\n", argv[i]);
            return 2;
        }
    }
    return running ? run(&c, dir, fights) : record(&c, dir);
}
