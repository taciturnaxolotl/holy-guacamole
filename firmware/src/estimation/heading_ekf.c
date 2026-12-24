#include "heading_ekf.h"

#include "estimation/accel_cal.h"

/* dt guard: if timestep is outside this band, fall back to
 * 1 ms (the sensor loop itself runs at 2 kHz). */
#define DT_MIN 0.0f
#define DT_MAX 0.1f
#define NOMINAL_DT 0.001f

heading_estimate_t heading_ekf_step(ekf_t *ekf, const mat_t *z, float dt) {
    if (dt <= DT_MIN || dt > DT_MAX) dt = NOMINAL_DT;

    mat_t zc = *z;
    accel_cal_apply(&zc);

    ekf_predict(ekf, dt);
    ekf_update(ekf, &zc);

    heading_estimate_t est;
    est.heading = ekf_heading_wrapped(ekf);
    est.omega = ekf_omega(ekf);
    est.alpha = ekf_alpha(ekf);
    return est;
}
