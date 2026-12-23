/*
 * Tune the simulator from flight logs. docs/logging.md says how to record them.
 *
 *   logfit [options] LOG.guac [LOG.guac ...]
 *     --mass KG        weigh the robot; the default is 0.454
 *     --inertia KGM2   about the spin axis
 *     --csv FILE       logged and fitted traces of the first log
 *   logfit --simulate LOG.guac [--fight]
 *     write a simulated session, to try the tools without a robot
 */

#include "log_fit.h"
#include "log_sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int simulate(const char *path, bool test_rate) {
    plant_params_t p;
    plant_params_default(&p);
    log_file_t log;
    if (!log_sim_session(&p, 1, test_rate, 0.002f, &log)) return 1;
    bool ok = log_file_write(path, &log);
    printf("%u samples\n", log.n_samples);
    log_file_free(&log);
    return ok ? 0 : 1;
}

static void report(const fit_result_t *r) {
    printf("Used %.1f s of spinning, skipped %.1f s, %d hits\n\n", (double)r->used_s,
           (double)r->skipped_s, r->hits);
    printf("%-15s %11s %11s   %s\n", "", "was", "fitted", "");
    for (int i = 0; i < FIT_SHARED; i++) {
        const fit_value_t *v = &r->v[i];
        printf("%-15s %11.4g %11.4g   ", fit_names[i], (double)v->start, (double)v->value);
        if (v->sd < FIT_MEASURED * v->start_sd) printf("+/- %.1f%%\n", 100.0 * (double)v->sd);
        else printf("not measured by these logs\n");
    }
    printf("\nTypical miss     before     after\n");
    printf("wheel rpm      %8.0f  %8.0f\n", (double)r->rms_before.rpm, (double)r->rms.rpm);
    printf("spin (rad/s)   %8.2f  %8.2f\n", (double)r->rms_before.spin, (double)r->rms.spin);
    printf("battery (V)    %8.3f  %8.3f\n", (double)r->rms_before.volts, (double)r->rms.volts);
    printf("accel (m/s^2)  %8.2f  %8.2f\n", (double)r->rms_before.accel, (double)r->rms.accel);
    printf("\nSlide with the default settings: %.0f deg at cruise, %.0f deg at attack speed.\n"
           "drift_phase = %.2f should cancel it.\n", (double)(r->slide_cruise * 57.2958f),
           (double)(r->slide_attack * 57.2958f),
           (double)(0.5f * (r->slide_cruise + r->slide_attack)));
    printf("\nFor plant_params_default() in sim/plant.c:\n");
    for (int i = 0; i < FIT_PLANT_PARAMS; i++) {
        if (r->v[i].sd < FIT_MEASURED * r->v[i].start_sd)
            printf("    p->%-15s = %.4gf;\n", fit_names[i], (double)r->v[i].value);
    }
}

int main(int argc, char **argv) {
    plant_params_t start;
    plant_params_default(&start);
    log_file_t logs[FIT_MAX_LOGS];
    const char *csv = NULL;
    int n = 0;
    for (int i = 1; i < argc; i++) {
        bool more = i + 1 < argc;
        if (!strcmp(argv[i], "--simulate") && more)
            return simulate(argv[i + 1], !(i + 2 < argc && !strcmp(argv[i + 2], "--fight")));
        if (!strcmp(argv[i], "--mass") && more) start.mass_kg = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--inertia") && more) start.inertia = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--csv") && more) csv = argv[++i];
        else if (argv[i][0] == '-' || n == FIT_MAX_LOGS) { n = 0; break; }
        else if (!log_file_read(argv[i], &logs[n++])) return 1;
    }
    if (n == 0 || !(start.mass_kg > 0.0f) || !(start.inertia > 0.0f)) {
        fprintf(stderr, "usage: logfit [--mass KG] [--inertia KGM2] [--csv FILE] LOG.guac ...\n"
                        "       logfit --simulate LOG.guac [--fight]\n");
        return 2;
    }
    fit_result_t r;
    if (!log_fit(logs, n, &start, &r)) {
        fprintf(stderr, "nothing to fit: the logs need at least half a second of spinning\n");
        return 1;
    }
    report(&r);
    if (csv && !log_fit_csv(csv, &logs[0], &r)) fprintf(stderr, "could not write %s\n", csv);
    for (int i = 0; i < n; i++) log_file_free(&logs[i]);
    return 0;
}
