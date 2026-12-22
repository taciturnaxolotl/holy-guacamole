#pragma once

/*
 * Tune the simulator to a real robot: replay the throttles in a flight log
 * through the plant and adjust its parameters until the wheel speeds, the spin,
 * the battery voltage and the inner accelerometer come out as logged.
 *
 * It is a least-squares fit (Levenberg-Marquardt on the logarithm of each
 * parameter). Every parameter starts from the plant's default with a stated
 * doubt about it, and a log that says nothing about a parameter leaves it there.
 * So look at how much the doubt shrank, not only at the value.
 *
 * Hits, and driving that was only logged at 50 Hz, can't be replayed. Those
 * stretches are skipped.
 */

#include "log_file.h"
#include "plant.h"

#define FIT_MAX_LOGS 8

typedef enum {
    FIT_TYRE_MU, FIT_TYRE_STIFFNESS, FIT_WHEEL_INERTIA, FIT_MOTOR_KV, FIT_MOTOR_R,
    FIT_MOTOR_I0, FIT_BATT_R, FIT_ESC_TAU, FIT_ROLLING, FIT_WINDAGE,
    FIT_PLANT_PARAMS,
    /* About the sensors, not the plant. */
    FIT_SPIN_GAIN = FIT_PLANT_PARAMS,   /* logged spin / true spin */
    FIT_IMU_DELAY,                      /* s */
    FIT_SHARED,
} fit_param_t;

typedef struct {
    float value, start;
    float sd, start_sd;     /* fractions of the value */
} fit_value_t;

/* Below this share of the starting doubt, the log has measured it. */
#define FIT_MEASURED 0.5f

typedef struct {
    fit_value_t v[FIT_SHARED];
    plant_params_t plant;           /* the start with the fitted values put in */
    /* Typical miss after and before the fit. */
    struct { float rpm, spin, volts, accel; } rms, rms_before;
    float used_s, skipped_s;        /* time armed or spinning */
    int   hits;
    float slide_cruise, slide_attack;   /* log_fit_slide() of the fitted plant */
} fit_result_t;

extern const char *const fit_names[FIT_SHARED];

/* `start` also holds what is not fitted: mass, inertia and sizes. Returns false
 * if the logs hold nothing to fit. */
bool log_fit(const log_file_t *logs, int n_logs, const plant_params_t *start, fit_result_t *out);

/* Where a robot goes when told to drive with the firmware's default settings and
 * a perfect heading: rad to the side, towards the spin direction, at cruise or
 * attack speed. drift_phase should be about this. */
float log_fit_slide(const plant_params_t *prm, bool attack);

/* Write logged and fitted traces of one log as CSV. */
bool log_fit_csv(const char *path, const log_file_t *log, const fit_result_t *fit);
