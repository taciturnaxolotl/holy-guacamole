#pragma once

/*
 * One estimator tick on an SI measurement vector (m/s^2, rad/s).
 *
 * The firmware's 2 kHz sensor loop and the SITL simulator both call this,
 * so the simulated and real heading paths are the same code.
 */

#include "estimation/ekf.h"
#include "estimation/heading_estimate.h"

heading_estimate_t heading_ekf_step(ekf_t *ekf, const mat_t *z, float dt);
