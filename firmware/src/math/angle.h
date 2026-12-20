#pragma once

#include <math.h>

/* Angle wrapping helpers. One canonical implementation so EKF, drift
 * control, LED strobe and the simulator agree on the convention. */

/* Wrap angle into [0, 2*pi). */
static inline float wrap_0_2pi(float a) {
    const float two_pi = 2.0f * (float)M_PI;
    a = fmodf(a, two_pi);
    if (a < 0.0f) a += two_pi;
    return a;
}

/* Wrap angle into [-pi, pi). */
static inline float wrap_pi(float a) {
    const float two_pi = 2.0f * (float)M_PI;
    a = fmodf(a + (float)M_PI, two_pi);
    if (a < 0.0f) a += two_pi;
    return a - (float)M_PI;
}
