#include "ekf.h"
#include "math/angle.h"

/* 5 to 10 ms, depending on the filter rate. */
#define SIGN_AGAINST_SAMPLES 10

void ekf_init(ekf_t *e, float omega0) {
    mat_zero(&e->x, ST_DIM, 1);
    mat_set(&e->x, ST_OMEGA, 0, omega0);

    /* Large initial uncertainty: we don't trust the starting guess. */
    mat_identity(&e->P, ST_DIM);
    mat_set(&e->P, ST_THETA, ST_THETA, 100.0f);
    mat_set(&e->P, ST_OMEGA, ST_OMEGA, 100.0f);
    mat_set(&e->P, ST_ALPHA, ST_ALPHA, 100.0f);

    /* Defaults; tune against the simulator and later real logs.
     * r_gyro/r_accel are variances matched to expected sensor noise:
     * an over-large r_gyro makes omega lag during spin-up (heading
     * offset), so it tracks the gyro's true ~0.02 rad/s sigma. */
    e->q_theta = 1e-5f;
    e->q_omega = 20.0f;   /* omega changes fast under motor torque/impact */
    e->q_alpha = 2.0f;
    e->r_accel = 1.0f;    /* (m/s^2)^2 */
    e->r_gyro  = 0.00001f; /* (rad/s)^2, matches ~0.02 rad/s sigma */
    /* Saturation inflation must be large enough to truly drop a railed
     * channel. r_gyro is tiny (1e-5), so a modest factor leaves the railed
     * gyro (pinned at +/-4000 dps) still tugging omega below its true value
     * by ~0.2 rad/s at combat RPM -- a constant bias that dead-reckons into
     * rapid heading drift. 1e10 makes the effective sigma huge (~1e5) so the
     * railed reading contributes nothing. */
    e->sat_inflation = 1e10f;

    e->sign_against = 0;
    e->turned_against = 0.0f;
}

void ekf_predict(ekf_t *e, float dt) {
    float theta = mat_get(&e->x, ST_THETA, 0);
    float omega = mat_get(&e->x, ST_OMEGA, 0);
    float alpha = mat_get(&e->x, ST_ALPHA, 0);

    /* Rate-limit alpha to reject gyro spikes from wall impacts.
     * Derivation: max motor torque produces ~300 rad/s^2 during spin-up.
     * Wall bounces produce 5000+ rad/s^2 transients that are physically
     * impossible from motors alone. 500 rad/s^2 passes all legitimate
     * dynamics while rejecting impact artifacts. */
    const float alpha_max = 500.0f;
    if (alpha > alpha_max) alpha = alpha_max;
    if (alpha < -alpha_max) alpha = -alpha_max;
    mat_set(&e->x, ST_ALPHA, 0, alpha);

    /* State transition (constant-alpha kinematics). Wrap theta into
     * [0, 2*pi) so the stored angle never grows large: at high RPM an
     * unbounded float32 heading loses precision (tens of degrees of
     * phantom drift over a match). theta is decoupled from the
     * measurement model, so wrapping it is exact and side-effect-free. */
    float turn = omega * dt + 0.5f * alpha * dt * dt;
    mat_set(&e->x, ST_THETA, 0, wrap_0_2pi(theta + turn));
    if (e->sign_against > 0) e->turned_against += turn;
    mat_set(&e->x, ST_OMEGA, 0, omega + alpha * dt);
    /* alpha unchanged */

    /* Jacobian F of the transition. */
    mat_t *F = &e->scratch.F, *FP = &e->scratch.FP, *FPFt = &e->scratch.FPFt;
    mat_identity(F, ST_DIM);
    mat_set(F, ST_THETA, ST_OMEGA, dt);
    mat_set(F, ST_THETA, ST_ALPHA, 0.5f * dt * dt);
    mat_set(F, ST_OMEGA, ST_ALPHA, dt);

    /* P = F P F^T + Q, with diagonal Q folded in */
    mat_mul(FP, F, &e->P);
    mat_mul_transpose(FPFt, FP, F);
    e->P = *FPFt;
    mat_set(&e->P, ST_THETA, ST_THETA, mat_get(&e->P, ST_THETA, ST_THETA) + e->q_theta * dt);
    mat_set(&e->P, ST_OMEGA, ST_OMEGA, mat_get(&e->P, ST_OMEGA, ST_OMEGA) + e->q_omega * dt);
    mat_set(&e->P, ST_ALPHA, ST_ALPHA, mat_get(&e->P, ST_ALPHA, ST_ALPHA) + e->q_alpha * dt);
    mat_symmetrize(&e->P);
}

void ekf_update(ekf_t *e, const mat_t *z) {
    mat_t *h = &e->scratch.h, *H = &e->scratch.H;
    meas_predict(&e->x, h);
    meas_jacobian(&e->x, H);

    bool sat[MEAS_DIM];
    meas_saturation_flags(z, sat);

    /* R is diagonal, so the rows are independent. Fuse them one scalar
     * Kalman step at a time instead of building and inverting a 7x7 S.
     * The linearisation stays at the tick's starting state, as in the
     * batched update. */
    float x0[ST_DIM];
    for (int j = 0; j < ST_DIM; j++) x0[j] = mat_get(&e->x, j, 0);

    mat_t *A = &e->scratch.A, *AP = &e->scratch.AP;
    mat_t *term1 = &e->scratch.term1, *term2 = &e->scratch.term2;
    for (int i = 0; i < MEAS_DIM; i++) {
        float r = (i == MEAS_A_GYRO) ? e->r_gyro : e->r_accel;
        if (sat[i]) r *= e->sat_inflation;

        /* p = P h_i^T, s = h_i p + r */
        float p[ST_DIM];
        for (int j = 0; j < ST_DIM; j++) {
            p[j] = mat_get(&e->P, j, 0) * mat_get(H, i, 0) +
                   mat_get(&e->P, j, 1) * mat_get(H, i, 1) +
                   mat_get(&e->P, j, 2) * mat_get(H, i, 2);
        }
        float s = mat_get(H, i, 0) * p[0] + mat_get(H, i, 1) * p[1] +
                  mat_get(H, i, 2) * p[2] + r;
        if (s < 1e-12f) continue;  /* degenerate row */

        /* innovation: z_i - h_i(x0), corrected for rows already applied */
        float err = mat_get(z, i, 0) - mat_get(h, i, 0);
        for (int j = 0; j < ST_DIM; j++) {
            err -= mat_get(H, i, j) * (mat_get(&e->x, j, 0) - x0[j]);
        }
        float k[ST_DIM];
        for (int j = 0; j < ST_DIM; j++) {
            k[j] = p[j] / s;
            mat_set(&e->x, j, 0, mat_get(&e->x, j, 0) + k[j] * err);
        }

        /* Joseph form: P = A P A^T + k r k^T, A = I - k h_i. Keeps P
         * positive-definite under float32. */
        mat_identity(A, ST_DIM);
        for (int j = 0; j < ST_DIM; j++)
            for (int c = 0; c < ST_DIM; c++)
                mat_set(A, j, c, mat_get(A, j, c) - k[j] * mat_get(H, i, c));
        mat_mul(AP, A, &e->P);
        mat_mul_transpose(term1, AP, A);
        mat_zero(term2, ST_DIM, ST_DIM);
        for (int j = 0; j < ST_DIM; j++)
            for (int c = 0; c < ST_DIM; c++)
                mat_set(term2, j, c, k[j] * r * k[c]);
        mat_add(&e->P, term1, term2);
    }
    mat_symmetrize(&e->P);

    /* omega^2 r cannot tell which way the robot spins, so a hard hit can push
     * omega through zero and leave it settled at the right speed with the
     * wrong sign: heading then runs backwards until the robot slows into the
     * gyro's range. A railed gyro is no use for speed but its sign is still
     * right, so take the direction from it, once it has insisted for long
     * enough not to be a shock or a bad read, and undo the backwards turn. */
    float omega = mat_get(&e->x, ST_OMEGA, 0);
    if (!sat[MEAS_A_GYRO] || omega * mat_get(z, MEAS_A_GYRO, 0) >= 0.0f) {
        e->sign_against = 0;
        e->turned_against = 0.0f;
    } else if (++e->sign_against >= SIGN_AGAINST_SAMPLES) {
        mat_set(&e->x, ST_THETA, 0, 
                wrap_0_2pi(mat_get(&e->x, ST_THETA, 0) - 2.0f * e->turned_against));
        mat_set(&e->x, ST_OMEGA, 0, -omega);
        for (int j = 0; j < ST_DIM; j++) {
            if (j == ST_OMEGA) continue;
            mat_set(&e->P, j, ST_OMEGA, -mat_get(&e->P, j, ST_OMEGA));
            mat_set(&e->P, ST_OMEGA, j, -mat_get(&e->P, ST_OMEGA, j));
        }
        e->sign_against = 0;
        e->turned_against = 0.0f;
    }
}

void ekf_zupt(ekf_t *e) {
    mat_set(&e->x, ST_OMEGA, 0, 0.0f);
    mat_set(&e->x, ST_ALPHA, 0, 0.0f);
    mat_set(&e->P, ST_THETA, ST_OMEGA, 0.0f);
    mat_set(&e->P, ST_OMEGA, ST_THETA, 0.0f);
    mat_set(&e->P, ST_THETA, ST_ALPHA, 0.0f);
    mat_set(&e->P, ST_ALPHA, ST_THETA, 0.0f);
    mat_set(&e->P, ST_OMEGA, ST_ALPHA, 0.0f);
    mat_set(&e->P, ST_ALPHA, ST_OMEGA, 0.0f);
    mat_set(&e->P, ST_OMEGA, ST_OMEGA, 1e-4f);
    mat_set(&e->P, ST_ALPHA, ST_ALPHA, 1e-2f);
}

float ekf_theta(const ekf_t *e) { return mat_get(&e->x, ST_THETA, 0); }
float ekf_omega(const ekf_t *e) { return mat_get(&e->x, ST_OMEGA, 0); }
float ekf_alpha(const ekf_t *e) { return mat_get(&e->x, ST_ALPHA, 0); }

float ekf_heading_wrapped(const ekf_t *e) {
    return wrap_0_2pi(ekf_theta(e));
}
