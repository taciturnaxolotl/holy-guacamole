/*
 * Matches in 3D, from the command line.
 *
 *   fights3d run [fights] [setting=value ...]   results against one opponent
 *
 * Settings: opponent (rammer, vertical, wedge, bar, drum, or a real
 * robot: viper_wedge, viper_bar, viper_drum, ddt, forked_vert, viper_lifter,
 * helix), blade_z (m), tactic (number, from
 * sim/pilot.c), seed, strength, flat (rpm), mu (our tyres), floor (grip for both robots, times
 * normal), tread, camera (0 or 1), step (s),
 * head_start (s), contact (s), damping, stun (s/J), amps (per motor), throttle
 * (when attacking),
 * steer (stop steering past this wheelspin, 0 = never), wobble (calm wobbles
 * bigger than this, rad), rock (settle rocking with the wheels, throttle per
 * rad/s), spin (1 counter-clockwise, -1 clockwise), hold and hold_until (no
 * steering until spun up), shake (0 or 1: shake loose when held still), learn_creep (0 or 1), ignore_tilt (0 or 1), beginner (0 or 1: a clumsy person),
 * how the melty is made, times the real one (build3d_t): wheels (inertia), wheel_r,
 * wheel_out, kv, motor, rim, tilt, size, tooth, tread, ring_z (m), and feet (0 or 1),
 * play_out (0 or 1: count out a broken robot), and any of the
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
        for (int r = ROBOT_NONE + 1; r < ROBOT_COUNT; r++)
            if (strcmp(match3d_robot_name((robot_t)r), v) == 0) {
                c->robot = (robot_t)r;
                return true;
            }
        return false;
    }
    char *rest;
    double x = strtod(v, &rest);
    if (rest == v || *rest) return false;
    if (IS("tactic") && x >= 0 && x < tactic_count) c->tactic = (int)x;
    else if (IS("seed") && x >= 0) c->seed = (unsigned)x;
    else if (IS("strength") && x >= 0) c->strength = x;
    else if (IS("mu") && x > 0) c->tyre_mu = x;
    else if (IS("floor") && x > 0) c->floor = x;
    else if (IS("blade_z")) c->blade_z = x;
    else if (IS("step") && x > 0 && x <= 1e-4) c->step_s = x;
    else if (IS("head_start") && x >= 0) c->head_start_s = x;
    else if (IS("contact") && x > 0) c->contact_s = x;
    else if (IS("damping") && x > 0) c->contact_damping = x;
    else if (IS("stun") && x >= 0) c->stun_s_per_j = x;
    else if (IS("throttle") && x > 0 && x <= 1) c->throttle = x;
    else if (IS("wheels") && x > 0) c->build.wheel_inertia = x;
    else if (IS("wheel_r") && x > 0) c->build.wheel_r = x;
    else if (IS("wheel_out") && x > 0) c->build.wheel_out = x;
    else if (IS("kv") && x > 0) c->build.kv = x;
    else if (IS("motor") && x > 0) c->build.motor_size = x;
    else if (IS("rim") && x > 0) c->build.rim = x;
    else if (IS("tilt") && x > 0) c->build.tilt = x;
    else if (IS("size") && x > 0) c->build.size = x;
    else if (IS("tooth") && x > 0) c->build.tooth = x;
    else if (IS("tread") && x > 0) c->build.tread = x;
    else if (IS("ring_z")) c->build.ring_z = x;
    else if (IS("feet")) c->build.feet = x != 0;
    else if (IS("amps") && x > 0) c->battery_a = x;
    else if (IS("steer") && x >= 0) c->steer_slip_max = x;
    else if (IS("flat") && x >= 0) c->steer_flat_rpm = x;
    else if (IS("wobble") && x >= 0) c->wobble_max = x;
    else if (IS("spin") && (x == 1.0 || x == -1.0)) c->spin_dir = x;
    else if (IS("rock") && x >= 0) c->rock_damp = x;
    else if (IS("hold") && x >= 0) c->hold_below = x;
    else if (IS("shake")) c->shake = x != 0;
    else if (IS("ignore_tilt")) c->ignore_tilt = x != 0;
    else if (IS("learn_creep")) c->learn_creep = x != 0;
    else if (IS("hold_until") && x >= 0) c->hold_until = x;
    else if (IS("beginner")) c->beginner = x != 0;
    else if (IS("play_out")) c->play_out = x != 0;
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
        flips_them = 0, pins = 0, broke[PART_COUNT] = {0};
    double t = 0, dealt = 0, taken = 0, rpm = 0, path = 0, air = 0, big_us = 0, big_them = 0,
           wall = 0, floor = 0, wear[PART_COUNT] = {0}, arena = 0, shook_us = 0, shook_them = 0;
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
        for (int k = 0; k < PART_COUNT; k++) {
            broke[k] += m.wear[k] >= 1.0;
            wear[k] += m.wear[k] / fights;
        }
        arena += m.board_arena;
        shook_us = fmax(shook_us, fmax(m.w.board[BOARD_MAIN].worst, m.w.board[BOARD_ESC].worst));
        shook_them = fmax(shook_them, m.w.board[BOARD_FOE].worst);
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
           "highest %.0f cm |", c->robot ? match3d_robot_name(c->robot) : match3d_foe_name(c->opponent), tactics[c->tactic].name, won, fights,
           t / fights, dealt / fights, (double)hits_them / fights, big_them, taken / fights,
           (double)hits_us / fights, big_us, rpm / t, path / t, (double)flips_us / fights,
           (double)flips_them / fights, (double)pins / fights, wall / fights, floor / fights, air * 100);
    for (int e = END_WE_BROKE; e <= END_VOID; e++)
        if (ends[e]) printf(" %s %d", match3d_end_name((end_t)e), ends[e]);
    printf("; broke: our motors %d, frame %d, electronics %d; their wheels %d, weapon %d, frame %d, "
           "electronics %d; wear: our motors %.2f %.2f, frame %.2f, electronics %.2f (arena %.2f, worst "
           "%.1f m/s); their wheels %.2f %.2f, weapon %.2f, frame %.2f, electronics %.2f (worst %.1f)\n",
           broke[PART_MOTOR_A] + broke[PART_MOTOR_B], broke[PART_FRAME],
           broke[PART_BOARD], broke[PART_FOE_L] + broke[PART_FOE_R], broke[PART_WEAPON],
           broke[PART_FOE_FRAME], broke[PART_FOE_BOARD],
           wear[PART_MOTOR_A], wear[PART_MOTOR_B], wear[PART_FRAME], wear[PART_BOARD], arena / fights, shook_us,
           wear[PART_FOE_L], wear[PART_FOE_R], wear[PART_WEAPON], wear[PART_FOE_FRAME],
           wear[PART_FOE_BOARD], shook_them);
    return 0;
}

int main(int argc, char **argv) {
    const char *dir = getenv("FOES_DIR");
    if (!dir) dir = "sim3d/foes";
    match3d_config_t c;
    match3d_config_default(&c);
    if (argc < 2 || strcmp(argv[1], "run") != 0) {
        fprintf(stderr, "usage: fights3d run [fights] [setting=value ...]\n");
        return 2;
    }
    int fights = 8;
    for (int i = 2; i < argc; i++) {
        if (i == 2 && atoi(argv[i]) > 0) {
            fights = atoi(argv[i]);
        } else if (!set(&c, argv[i])) {
            fprintf(stderr, "what is \"%s\"?\n", argv[i]);
            return 2;
        }
    }
    return run(&c, dir, fights);
}
