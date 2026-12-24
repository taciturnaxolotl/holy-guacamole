#include "estimation/attitude.h"
#include "estimation/imu_geom.h"
#include "estimation/meas_model.h"
#include "app/control_loop.h"
#include "math/angle.h"
#include "test_assert.h"

#include <math.h>

#define DT  0.0005f
#define DEG 0.0174533f

/* A made-up robot whose turning is known: spun by `spin`, then leaned by `lean` about a
 * line that itself goes round at `sweep`, all as seen in the arena. */
typedef struct { double spin, lean, sweep; } pose_t;

static void quat_mul(const double a[4], const double b[4], double r[4]) {
    r[0] = a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3];
    r[1] = a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2];
    r[2] = a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1];
    r[3] = a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0];
}

static void pose_quat(const pose_t *p, double q[4]) {
    double lean[4] = { cos(p->lean / 2), sin(p->lean / 2) * cos(p->sweep),
                       sin(p->lean / 2) * sin(p->sweep), 0 };
    double spin[4] = { cos(p->spin / 2), 0, 0, sin(p->spin / 2) };
    quat_mul(lean, spin, q);
}

/* What a gyro on it reads between two poses a tick apart. */
static void rates(const pose_t *from, const pose_t *to, float w[3]) {
    double a[4], b[4], d[4];
    pose_quat(from, a);
    pose_quat(to, b);
    for (int i = 1; i < 4; i++) a[i] = -a[i];
    quat_mul(a, b, d);
    double s = sqrt(d[1] * d[1] + d[2] * d[2] + d[3] * d[3]);
    double turn = 2.0 * atan2(s, d[0]);
    if (turn > M_PI) turn -= 2.0 * M_PI;
    for (int i = 0; i < 3; i++) w[i] = s > 1e-12 ? (float)(d[i + 1] / s * turn / DT) : 0.0f;
}

/* Where its y points from above, as a heading. */
static float light(const pose_t *p) {
    double q[4];
    pose_quat(p, q);
    return (float)(atan2(1 - 2 * (q[1] * q[1] + q[3] * q[3]), 2 * (q[1] * q[2] - q[0] * q[3])) - M_PI / 2);
}

static float off(float a, float b) { return fabsf(wrap_pi(a - b)); }

static void test_flat_is_the_filters_heading(void) {
    for (int dir = -1; dir <= 1; dir += 2) {
        for (int back = 0; back < 2; back++) {
            attitude_t a;
            attitude_init(&a, back);
            float spun = 0.0f, h = 0.0f;
            for (int i = 0; i < 20000; i++) {
                spun = wrap_0_2pi(spun + (float)dir * 400.0f * DT);
                h = attitude_step(&a, 0.0f, 0.0f, spun, back, DT);
            }
            ASSERT_TRUE(off(h, spun) < 0.5f * DEG);
        }
    }
}

/* Leaned over by 20 degrees while the lean goes round: adding up the spin alone is wrong
 * by (1 - cos 20) of every turn of the lean. */
static void test_rocking_does_not_turn_the_heading(void) {
    for (int dir = -1; dir <= 1; dir += 2) {
        attitude_t a;
        attitude_init(&a, false);
        pose_t was = { 0, 0, 0 };
        float spun = 0.0f, h = 0.0f, worst = 0.0f;
        for (int i = 1; i <= 2000; i++) {
            double t = i * DT;
            pose_t is = { dir * 300.0 * t, 20 * DEG * fmin(1.0, fmin(t, 1.0 - t) * 10.0), dir * 40.0 * t };
            float w[3];
            rates(&was, &is, w);
            spun = wrap_0_2pi(spun + w[2] * DT);
            h = attitude_step(&a, w[0], w[1], spun, false, DT);
            if (off(h, light(&is)) > worst) worst = off(h, light(&is));
            was = is;
        }
        ASSERT_TRUE(off(spun, light(&was)) > 60 * DEG);
        ASSERT_TRUE(worst < 6 * DEG);
        ASSERT_TRUE(off(h, light(&was)) < 4 * DEG);
    }
}

/* Thrown over while spinning. The control loop works out it is on its back from the way it
 * spins, once the motors have turned it round, and the front must be where it was. */
static void test_front_survives_a_flip(void) {
    for (int dir = -1; dir <= 1; dir += 2) {
        attitude_t a;
        attitude_init(&a, false);
        app_state_t state = { .heading_trim = 0.8f };
        pose_t was = { 0, 0, 0 };
        float spun = 0.0f, h = 0.0f, front = 0.0f;
        for (int i = 1; i <= 1200; i++) {
            double t = i * DT;
            /* 0.1 s spinning, 0.15 s going over, then the other way in its own frame. */
            double over = fmin(1.0, fmax(0.0, (t - 0.1) / 0.15));
            double turned = t < 0.25 ? 100.0 * t : 25.0 - 100.0 * (t - 0.25);
            pose_t is = { dir * turned, M_PI * over, 0.3 };
            float w[3];
            rates(&was, &is, w);
            spun = wrap_0_2pi(spun + w[2] * DT);
            if (i == 600) app_turned_over(&state);
            h = attitude_step(&a, w[0], w[1], spun, state.upside_down, DT);
            was = is;
            if (i == 100) front = wrap_pi(light(&is) - (h - state.heading_trim));
        }
        ASSERT_TRUE(state.upside_down);
        /* On its back the heading counts the other way. */
        ASSERT_TRUE(off(-(h - state.heading_trim) + front, light(&was)) < 5 * DEG);
    }
}

static void test_a_wrong_lean_is_forgotten(void) {
    attitude_t a;
    attitude_init(&a, false);
    attitude_step(&a, 0.5f / DT, 0.0f, 0.0f, false, DT);       /* as if half a radian over */
    float spun = 0.0f, h = 0.0f;
    for (int i = 0; i < 12000; i++) {
        spun = wrap_0_2pi(spun + 300.0f * DT);
        h = attitude_step(&a, 0.0f, 0.0f, spun, false, DT);
    }
    ASSERT_TRUE(off(h, spun) < 5 * DEG);
    /* Believing the wrong side altogether comes right too. */
    for (int i = 0; i < 12000; i++) {
        spun = wrap_0_2pi(spun - 300.0f * DT);
        attitude_step(&a, 0.0f, 0.0f, spun, true, DT);
    }
    ASSERT_TRUE(1.0f - 2.0f * (a.q[1] * a.q[1] + a.q[2] * a.q[2]) < -0.99f);
}

/* Turning steadily about a leaning line pulls each sensor in by w x (w x r). */
static void test_rocking_is_taken_out_of_the_accelerometers(void) {
    const float w[3] = { 25.0f, -40.0f, 300.0f };
    static const int radial[IMU_COUNT_GEOM] = { MEAS_A_RADIAL, MEAS_B_RADIAL, MEAS_C_RADIAL };
    static const int tangential[IMU_COUNT_GEOM] = { MEAS_A_TANGENTIAL, MEAS_B_TANGENTIAL,
                                                    MEAS_C_TANGENTIAL };
    mat_t z;
    mat_zero(&z, MEAS_DIM, 1);
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        float c = cosf(imu_geom[i].angle_rad), s = sinf(imu_geom[i].angle_rad);
        float x = c * imu_geom[i].radius_m, y = s * imu_geom[i].radius_m;
        float v[3] = { -w[2] * y, w[2] * x, w[0] * y - w[1] * x };
        float ax = w[1] * v[2] - w[2] * v[1], ay = w[2] * v[0] - w[0] * v[2];
        mat_set(&z, radial[i], 0, -(ax * c + ay * s));
        mat_set(&z, tangential[i], 0, ay * c - ax * s);
    }
    attitude_unrock(&z, w[0], w[1]);
    for (int i = 0; i < IMU_COUNT_GEOM; i++) {
        ASSERT_NEAR(mat_get(&z, radial[i], 0), w[2] * w[2] * imu_geom[i].radius_m, 0.02f);
        ASSERT_NEAR(mat_get(&z, tangential[i], 0), 0.0f, 0.02f);
    }
}

int main(void) {
    RUN_TEST(test_flat_is_the_filters_heading);
    RUN_TEST(test_rocking_does_not_turn_the_heading);
    RUN_TEST(test_front_survives_a_flip);
    RUN_TEST(test_a_wrong_lean_is_forgotten);
    RUN_TEST(test_rocking_is_taken_out_of_the_accelerometers);
    return test_report();
}
