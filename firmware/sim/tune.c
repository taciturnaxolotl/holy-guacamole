/*
 * Tune the fighter (brain/brain.h) by the cross-entropy method: try many settings,
 * keep the best few, look closer around them, repeat.
 *
 *   tune [generations] [population] [fights per opponent] [first seed]
 *   tune eval [fights per opponent] [first seed]
 *
 * Every generation gets new seeds, so the settings can't learn one fight, and
 * the fights take turns at three tyre grips, since the real one is unknown.
 * `eval` scores the built-in settings against each opponent. Work is split
 * over four processes.
 */

#include "match.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define WORKERS 4
#define MAX_POP 96
#define FIGHT_S 120.0f

/* The parked robot teaches nothing. */
static const opponent_kind_t pool[] = {
    OPP_RAMMER, OPP_VERT, OPP_PATIENT, OPP_WEDGE, OPP_BAR, OPP_DRUM
};
#define POOL ((int)(sizeof pool / sizeof pool[0]))

static const float lowest[BRAIN_TUNINGS] = {
    800, 1500, 500, 1800, .3f, 0, -.5f, .3f, .2f, .1f, .6f, .3f, .2f, -.5f, 0, 0, 0, .2f
};
static const float highest[BRAIN_TUNINGS] = {
    2600, 3500, 2500, 4200, 1.2f, 1, 1.5f, 1, 1, 1, 2.6f, 1.3f, 1, .8f, 6, 1, 1, 1
};
static const char *const names[BRAIN_TUNINGS] = {
    "slow_rpm", "ready_rpm", "finish_rpm", "trade_rpm", "evade_range", "evade_stick",
    "evade_out", "cross_stick", "strike_range", "strike_stick", "open_angle",
    "step_range", "step_stick", "step_in", "patience_s", "centre_stick", "circle", "press_stick"
};

static match_t m;

/* Share of their damage budget used up minus ours, plus a bonus for a win and
 * a little more for a quick one. */
static float score_fight(const float *x, opponent_kind_t opp, uint64_t seed) {
    match_config_t c;
    match_config_default(&c);
    c.opponent = opp;
    c.seed = seed;
    c.plant.tyre_mu = 0.8f + 0.2f * (float)(seed % 3);
    if (seed & 1) c.speed_cal_error = -c.speed_cal_error;
    if (!match_init(&m, &c, &tactics[tactic_count - 1])) exit(1);
    memcpy(&m.pilot.brain.tune, x, sizeof m.pilot.brain.tune);
    while (m.t < FIGHT_S && m.result == MATCH_RUNNING) {
        pilot_out_t in = match_autopilot(&m);
        match_step(&m, &in);
    }
    float score = fminf(m.dealt_big_j / c.opponent_tough_j, 1.0f)
                - fminf(m.taken_j / c.melty_tough_j, 1.0f);
    if (m.result == MATCH_WON) score += 0.5f + 0.3f * (1.0f - m.t / FIGHT_S);
    if (m.result == MATCH_LOST) score -= 0.5f;
    match_free(&m);
    return score;
}

static float uniform(void) { return (float)drand48(); }
static float gauss(void) {
    return sqrtf(-2.0f * logf(1.0f - uniform())) * cosf(6.2831853f * uniform());
}

/* out[i * POOL + o]: mean score of setting i against opponent o. */
static void score_all(const float (*x)[BRAIN_TUNINGS], int n, int fights,
                      uint64_t seed, float *out) {
    fflush(stdout);
    for (int w = 0; w < WORKERS; w++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            exit(1);
        }
        if (pid > 0) continue;
        for (int job = w; job < n * POOL; job += WORKERS) {
            float sum = 0.0f;
            for (int f = 0; f < fights; f++)
                sum += score_fight(x[job / POOL], pool[job % POOL], seed + (uint64_t)f);
            out[job] = sum / (float)fights;
        }
        _exit(0);
    }
    int status;
    while (wait(&status) > 0) {
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "a worker failed\n");
            exit(1);
        }
    }
}

static float mean(const float *v, int n) {
    float s = 0.0f;
    for (int i = 0; i < n; i++) s += v[i];
    return s / (float)n;
}

int main(int argc, char **argv) {
    float *out = mmap(NULL, MAX_POP * POOL * sizeof(float), PROT_READ | PROT_WRITE,
                      MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (out == MAP_FAILED) return 1;
    float centre[BRAIN_TUNINGS], spread[BRAIN_TUNINGS];
    memcpy(centre, &brain_tuning_default, sizeof centre);

    if (argc > 1 && strcmp(argv[1], "eval") == 0) {
        int fights = argc > 2 ? atoi(argv[2]) : 16;
        if (fights < 1) fights = 1;
        uint64_t seed = argc > 3 ? strtoull(argv[3], NULL, 10) : 900000u;
        score_all((const float (*)[BRAIN_TUNINGS])centre, 1, fights, seed, out);
        for (int o = 0; o < POOL; o++) printf("%d:%+.2f ", (int)pool[o], (double)out[o]);
        printf(" mean %+.3f\n", (double)mean(out, POOL));
        return 0;
    }

    int gens = argc > 1 ? atoi(argv[1]) : 10;
    int pop = argc > 2 ? atoi(argv[2]) : 40;
    int fights = argc > 3 ? atoi(argv[3]) : 3;
    uint64_t seed = argc > 4 ? strtoull(argv[4], NULL, 10) : 1000u;
    if (pop > MAX_POP) pop = MAX_POP;
    if (pop < 2) pop = 2;
    if (fights < 1) fights = 1;
    int elite = pop / 5 > 2 ? pop / 5 : 2;
    srand48((long)seed);
    for (int k = 0; k < BRAIN_TUNINGS; k++) spread[k] = 0.25f * (highest[k] - lowest[k]);

    static float x[MAX_POP][BRAIN_TUNINGS];
    for (int g = 0; g < gens; g++) {
        for (int i = 0; i < pop; i++)
            for (int k = 0; k < BRAIN_TUNINGS; k++) {
                float v = i == 0 ? centre[k] : centre[k] + spread[k] * gauss();
                x[i][k] = fminf(fmaxf(v, lowest[k]), highest[k]);
            }
        score_all((const float (*)[BRAIN_TUNINGS])x, pop, fights,
                  seed + (uint64_t)(g + 1) * 1000u, out);
        int order[MAX_POP];
        float s[MAX_POP];
        for (int i = 0; i < pop; i++) {
            s[i] = mean(out + i * POOL, POOL);
            int j = i;
            while (j > 0 && s[order[j - 1]] < s[i]) { order[j] = order[j - 1]; j--; }
            order[j] = i;
        }
        for (int k = 0; k < BRAIN_TUNINGS; k++) {
            float a = 0.0f, b = 0.0f;
            for (int e = 0; e < elite; e++) a += x[order[e]][k];
            a /= (float)elite;
            for (int e = 0; e < elite; e++) {
                float d = x[order[e]][k] - a;
                b += d * d;
            }
            centre[k] = 0.3f * centre[k] + 0.7f * a;
            spread[k] = 0.3f * spread[k] + 0.7f * sqrtf(b / (float)elite)
                      + 0.01f * (highest[k] - lowest[k]);
        }
        printf("gen %d: centre %+.3f, all %+.3f, best %+.3f |", g, (double)s[0],
               (double)mean(s, pop), (double)s[order[0]]);
        for (int k = 0; k < BRAIN_TUNINGS; k++) printf(" %.3g", (double)centre[k]);
        printf("\n");
    }
    for (int k = 0; k < BRAIN_TUNINGS; k++)
        printf("    .%s = %.3gf,\n", names[k], (double)centre[k]);
    return 0;
}
