#pragma once

/*
 * A simulated logging session: the first-session recipe of docs/logging.md,
 * driven through the real estimator, controller and flight recorder against a
 * plant of your choice. It shows what a log looks like before the robot has
 * spun, and checks that log_fit finds the parameters that went in.
 */

#include "log_file.h"
#include "plant.h"

/* Fills `out`; free it with log_file_free(). `test_rate` is the radio switch:
 * 1 kHz instead of 50 Hz. `spin_gain_error` is how far off the measured spin
 * is, as a fraction. */
bool log_sim_session(const plant_params_t *params, uint64_t seed, bool test_rate,
                     float spin_gain_error, log_file_t *out);
