#include "drift.h"

#include <math.h>

static float clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static drift_throttles_t drift_sinusoidal(float theta, float base,
                                          float authority, float phi) {
    /* Net translational force points at heading ± 90 deg. Adding pi/2
     * to phi compensates so commanded direction phi translates toward phi. */
    float mod = authority * cosf(theta - phi - (float)M_PI / 2.0f);
    drift_throttles_t out;
    out.a = clamp01(base + mod);
    out.b = clamp01(base - mod);
    return out;
}

static drift_throttles_t drift_square(float theta, float base,
                                      float authority, float phi) {
    /* Square wave modulation, after arithebiker's AM32 approach: whichever
     * motor pushes towards phi gets base + authority for its half of the turn,
     * and the other base - authority. The offset is the sinusoidal one's, so
     * both modes push the same way. */
    float mod = cosf(theta - phi - (float)M_PI / 2.0f) >= 0.0f ? authority : -authority;
    drift_throttles_t out;
    out.a = clamp01(base + mod);
    out.b = clamp01(base - mod);
    return out;
}

drift_throttles_t drift_compute(float theta, float base, float authority,
                                float phi, drift_mod_t mode) {
    if (mode == DRIFT_MOD_SQUARE)
        return drift_square(theta, base, authority, phi);
    return drift_sinusoidal(theta, base, authority, phi);
}

void drift_from_stick(float stick_x, float stick_y, float max_authority,
                      float *authority, float *phi) {
    float mag = sqrtf(stick_x * stick_x + stick_y * stick_y);

    if (mag < 1e-3f) {
        *authority = 0.0f;
        *phi = 0.0f;
        return;
    }

    if (mag > 1.0f) mag = 1.0f;
    *authority = mag * max_authority;
    *phi = atan2f(stick_y, stick_x);
}
