#include "attitude.h"

#include "estimation/imu_geom.h"
#include "estimation/meas_model.h"
#include "math/angle.h"

#include <math.h>

#define LEVEL_S      1.0f     /* how fast it is eased back to level */
#define PUT_RIGHT_S  0.1f     /* the same when the spin says it is the other way up */
#define FAST_RADS    100.0f   /* about 950 rpm */

void attitude_init(attitude_t *a, bool upside_down) {
    *a = (attitude_t){ .q = { upside_down ? 0.0f : 1.0f, 0.0f, upside_down ? 1.0f : 0.0f, 0.0f } };
}

/* A point r out from the axle line, on a body turning at w, is pulled in by
 * (|w|^2 - w_r^2) r and along by w_r w_t r, w_r and w_t being the rates about the radial
 * and tangential directions. The filter wants just w_z^2 r and nothing. */
void attitude_unrock(mat_t *z, float gyro_x, float gyro_y) {
    static const int radial[IMU_COUNT_GEOM] = { MEAS_A_RADIAL, MEAS_B_RADIAL, MEAS_C_RADIAL };
    static const int tangential[IMU_COUNT_GEOM] = { MEAS_A_TANGENTIAL, MEAS_B_TANGENTIAL,
                                                    MEAS_C_TANGENTIAL };
    bool railed[MEAS_DIM];
    meas_saturation_flags(z, railed);
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        float c = cosf(imu_geom[i].angle_rad), s = sinf(imu_geom[i].angle_rad);
        float r = imu_geom[i].radius_m;
        float w_r = gyro_x * c + gyro_y * s, w_t = gyro_y * c - gyro_x * s;
        if (!railed[radial[i]])
            mat_set(z, radial[i], 0, mat_get(z, radial[i], 0) - w_t * w_t * r);
        if (!railed[tangential[i]])
            mat_set(z, tangential[i], 0, mat_get(z, tangential[i], 0) - w_r * w_t * r);
    }
}

/* q = p * q, or q * p when `body` */
static void turn(float q[4], const float p[4], bool body) {
    const float *a = body ? q : p, *b = body ? p : q;
    float r[4] = {
        a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3],
        a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
        a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1],
        a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0],
    };
    float n = 1.0f / sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
    for (int i = 0; i < 4; i++) q[i] = r[i] * n;
}

float attitude_step(attitude_t *a, float gyro_x, float gyro_y, float spun,
                    bool upside_down, float dt) {
    float *q = a->q, omega = wrap_pi(spun - a->spun) / dt;
    a->spun = spun;
    float w = sqrtf(gyro_x * gyro_x + gyro_y * gyro_y + omega * omega), half = 0.5f * w * dt;
    if (w > 1e-6f) {
        float s = sinf(half) / w;
        turn(q, (float[4]){ cosf(half), s * gyro_x, s * gyro_y, s * omega }, true);
    }

    /* The spin axis in the arena, and which end of it should be up. */
    float zx = 2.0f * (q[1] * q[3] + q[0] * q[2]), zy = 2.0f * (q[2] * q[3] - q[0] * q[1]);
    float zz = 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]);
    bool fast = fabsf(omega) > FAST_RADS;
    float up = (fast ? upside_down : zz < 0.0f) ? -1.0f : 1.0f;
    float x = up * zy, y = -up * zx, tau = LEVEL_S;
    if (up * zz < 0.0f) {                    /* past its edge: turn at full rate */
        float n = sqrtf(x * x + y * y);
        x = n > 1e-3f ? x / n : 1.0f;
        y = n > 1e-3f ? y / n : 0.0f;
        tau = PUT_RIGHT_S;
    }
    turn(q, (float[4]){ 1.0f, 0.5f * x * dt / tau, 0.5f * y * dt / tau, 0.0f }, false);

    /* Where the robot's y, the heading light's side, points from above. */
    float light = atan2f(1.0f - 2.0f * (q[1] * q[1] + q[3] * q[3]),
                         2.0f * (q[1] * q[2] - q[0] * q[3])) - 0.5f * (float)M_PI;
    return wrap_0_2pi(upside_down ? -light : light);
}
