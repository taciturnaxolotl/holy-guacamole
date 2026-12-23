#include "plant.h"
#include "imu_synth.h"
#include "math/angle.h"

#include <stdlib.h>
#include <math.h>

#define TWO_PI 6.28318530718f
#define GRAVITY 9.80665f
#define NUM_TEETH 2         /* 180 deg apart */
/* AM32's current limit: 50 readings at 1 kHz, then a proportional step on the
 * duty ceiling. The gain is about its default. */
#define LIMIT_AVERAGE_S 0.025f
#define LIMIT_GAIN 2.0f         /* duty per second, per amp over */
/* A wedge is a slope: teeth skate up it, and it carries part of the robot. The
 * three numbers are guesses. */
#define WEDGE_MU 0.1f
#define WEDGE_TYRE_LOAD 0.35f
#define WEDGE_LIFT_S 0.15f
#define BAR_AXIS 0.4f           /* share of the half length ahead of centre */
#define BITE_FULL_M 0.00635f    /* 1/4 inch */
#define SLIP_SPEED_FLOOR 0.5f   /* m/s: keeps slip finite at a standstill */

struct plant {
    plant_params_t prm;
    float motor_k;      /* V s/rad and N m/A, from KV */

    double x, y;        /* position (m) */
    double vx, vy;      /* velocity (m/s) */
    double heading;     /* integral of omega (rad) */
    double omega;       /* rad/s */
    float  alpha;       /* rad/s^2, over the last plant_step */
    float  duty_a, duty_b;      /* throttle after the ESC lag */
    float  wheel_a, wheel_b;    /* rad/s */
    float  amps_a, amps_b;      /* battery current as the ESC averages it */
    float  ceil_a, ceil_b;      /* duty ceiling from the current limit */
    float  slip;                /* worst wheel, m/s */
    float  volts, used_mah;

    /* Velocity changes since the last IMU read, body frame. */
    float  dv_x, dv_y;
    double omega_at_read;

    opponent_t *opp;
    float  lifted;      /* s left with a wedge under the tyres */
    plant_contacts_t contacts;
    imu_synth_t synth;
};

void plant_params_default(plant_params_t *p) {
    p->mass_kg         = 0.454f;
    p->inertia         = 1.39e-3f;
    p->body_radius_m   = 0.078f;
    p->tip_radius_m    = 0.090f;

    p->spin_dir        = 1.0f;
    p->motor_offset_m  = 0.05745f;
    p->wheel_radius_m  = 0.021f;
    p->wheel_inertia   = 5.7e-6f;
    p->motor_kv        = 1100.0f;
    p->motor_r         = 0.20f;
    p->motor_i0        = 0.6f;
    p->current_limit_a = 5.0f;
    p->phase_limit_a   = 20.0f;
    p->esc_tau_s       = 0.001f;

    p->batt_v          = 12.9f;
    p->batt_v_empty    = 11.1f;
    p->batt_mah        = 380.0f;
    p->batt_r          = 0.08f;

    p->tyre_mu         = 0.8f;
    p->tyre_stiffness  = 25.0f;
    p->rolling_resist  = 0.03f;
    p->windage         = 7.0e-8f;
    p->arena_half_m    = 1.22f;     /* 8 ft square */

    p->wall_restitution= 0.35f;
    p->wall_mu         = 0.3f;
    p->tooth_mu        = 0.6f;
}

plant_t *plant_create_params(uint64_t seed, const plant_params_t *params) {
    plant_t *p = calloc(1, sizeof(plant_t));
    if (!p) return NULL;
    p->prm = *params;
    p->motor_k = 60.0f / (TWO_PI * params->motor_kv);
    imu_synth_init(&p->synth, seed);
    plant_reset(p);
    return p;
}

plant_t *plant_create(uint64_t seed) {
    plant_params_t d;
    plant_params_default(&d);
    return plant_create_params(seed, &d);
}

void plant_destroy(plant_t *p) {
    free(p);
}

void plant_reset(plant_t *p) {
    p->x = p->y = 0.0;
    p->vx = p->vy = 0.0;
    p->heading = 0.0;
    p->omega = p->omega_at_read = 0.0;
    p->alpha = 0.0f;
    p->duty_a = p->duty_b = 0.0f;
    p->wheel_a = p->wheel_b = 0.0f;
    p->amps_a = p->amps_b = 0.0f;
    p->ceil_a = p->ceil_b = 1.0f;
    p->slip = 0.0f;
    p->lifted = 0.0f;
    p->volts = p->prm.batt_v;
    p->used_mah = 0.0f;
    p->dv_x = p->dv_y = 0.0f;
    p->contacts = (plant_contacts_t){0};
}

void plant_set_opponent(plant_t *p, opponent_t *o) {
    p->opp = o;
}

/* Change velocity and let the IMU feel it. */
static void add_velocity(plant_t *p, float dvx, float dvy) {
    p->vx += (double)dvx;
    p->vy += (double)dvy;
    float h = (float)p->heading, c = cosf(h), s = sinf(h);
    p->dv_x += dvx * c + dvy * s;
    p->dv_y += -dvx * s + dvy * c;
}

/* ---- drivetrain ---- */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static void current_limit(const plant_t *p, float amps, float *average, float *ceil, float dt) {
    *average += (amps - *average) * dt / LIMIT_AVERAGE_S;
    *ceil += LIMIT_GAIN * (p->prm.current_limit_a - *average) * dt;
    *ceil = clampf(*ceil, 0.05f, 1.0f);
}

/* Motor torque at the given duty and speed. The ESC drives and brakes the
 * motor at its duty voltage (complementary PWM), so torque is proportional to
 * the gap between that and the back-EMF. *i_batt gets the battery current. */
static float motor_torque(const plant_t *p, float duty, float wheel, float *i_batt) {
    const plant_params_t *m = &p->prm;
    *i_batt = 0.0f;
    if (duty < 0.001f) return 0.0f;      /* ESC off: coast */
    float amps = (duty * p->volts - p->motor_k * wheel) / m->motor_r;
    amps = clampf(amps, -m->phase_limit_a, m->phase_limit_a);
    *i_batt = amps * duty;
    return p->motor_k * amps;
}

typedef struct { float along, across; } tyre_force_t;

/* Grip on one wheel. `rim` is the tyre surface speed, `along` and `across`
 * the ground speed of the contact patch along and across the rolling
 * direction. Force opposes the slip vector and saturates at mu*N. */
static tyre_force_t tyre_force(const plant_params_t *m, float grip, float rim,
                               float along, float across, float *slip) {
    float sx = rim - along, sy = -across;
    float s = sqrtf(sx * sx + sy * sy);
    if (s > *slip) *slip = s;
    float roll = fabsf(rim) > fabsf(along) ? fabsf(rim) : fabsf(along);
    if (roll < SLIP_SPEED_FLOOR) roll = SLIP_SPEED_FLOOR;
    float q = m->tyre_stiffness / roll;         /* per m/s of slip */
    float load = 0.5f * m->mass_kg * GRAVITY * grip;
    float gain = m->tyre_mu * load * q / sqrtf(1.0f + q * q * s * s);
    return (tyre_force_t){ gain * sx, gain * sy };
}

/* Wheel speed update: motor in, tyre reaction and no-load drag out. */
static float wheel_step(const plant_t *p, float wheel, float torque, float push, float dt) {
    const plant_params_t *m = &p->prm;
    float drag = p->motor_k * m->motor_i0;
    float w = wheel + (torque - push * m->wheel_radius_m) / m->wheel_inertia * dt;
    float d = drag / m->wheel_inertia * dt;
    return fabsf(w) <= d ? 0.0f : w - (w > 0.0f ? d : -d);
}

static void drive_substep(plant_t *p, float ta, float tb, float dt) {
    const plant_params_t *m = &p->prm;
    float a = dt / (m->esc_tau_s + dt);
    p->duty_a += ((ta < p->ceil_a ? ta : p->ceil_a) - p->duty_a) * a;
    p->duty_b += ((tb < p->ceil_b ? tb : p->ceil_b) - p->duty_b) * a;

    float ia, ib;
    float qa = motor_torque(p, p->duty_a, p->wheel_a, &ia);
    float qb = motor_torque(p, p->duty_b, p->wheel_b, &ib);
    current_limit(p, ia, &p->amps_a, &p->ceil_a, dt);
    current_limit(p, ib, &p->amps_b, &p->ceil_b, dt);
    float i_batt = ia + ib;
    p->used_mah += i_batt * dt / 3.6f;
    float left = 1.0f - p->used_mah / m->batt_mah;
    if (left < 0.0f) left = 0.0f;
    p->volts = m->batt_v_empty + (m->batt_v - m->batt_v_empty) * left - i_batt * m->batt_r;

    float h = (float)p->heading, c = cosf(h), s = sinf(h);
    float vbx = (float)p->vx * c + (float)p->vy * s;
    float vby = -(float)p->vx * s + (float)p->vy * c;
    float rim_v = (float)p->omega * m->motor_offset_m;
    float rw = m->wheel_radius_m, dir = m->spin_dir;

    /* Wheel A at body -x rolls towards -y, wheel B at +x towards +y; with dir -1
     * both roll the other way. */
    p->slip = 0.0f;
    float grip = p->lifted > 0.0f ? WEDGE_TYRE_LOAD : 1.0f;
    p->lifted -= dt;
    tyre_force_t fa = tyre_force(m, grip, p->wheel_a * rw, dir * (rim_v - vby), -vbx, &p->slip);
    tyre_force_t fb = tyre_force(m, grip, p->wheel_b * rw, dir * (rim_v + vby), vbx, &p->slip);
    p->wheel_a = wheel_step(p, p->wheel_a, qa, fa.along, dt);
    p->wheel_b = wheel_step(p, p->wheel_b, qb, fb.along, dt);

    float fx = fb.across - fa.across;
    float fy = dir * (fb.along - fa.along);
    float k = dt / m->mass_kg;
    add_velocity(p, (fx * c - fy * s) * k, (fx * s + fy * c) * k);

    float w = (float)p->omega;
    float torque = dir * m->motor_offset_m * (fa.along + fb.along);
    p->omega += (double)(torque / m->inertia * dt);
    float drag = (m->rolling_resist * m->mass_kg * GRAVITY * m->motor_offset_m
                  + m->windage * w * w) / m->inertia * dt;
    if (fabs(p->omega) <= (double)drag) p->omega = 0.0;
    else p->omega -= p->omega > 0.0 ? (double)drag : -(double)drag;
}

/* ---- contact ---- */

/* One point contact. The point is at (rx, ry) from the spin centre, (nx, ny)
 * points out of the obstacle into this robot, and `o` is the opponent or NULL
 * for a wall. Applies a restitution impulse with Coulomb friction and returns
 * the kinetic energy destroyed. */
static float contact(plant_t *p, opponent_t *o, float rx, float ry,
                     float nx, float ny, float pen, float mu) {
    const plant_params_t *m = &p->prm;
    float im = 1.0f / m->mass_kg, ii = 1.0f / m->inertia;
    float om = 0.0f, oi = 0.0f, qx = 0.0f, qy = 0.0f;
    if (o) {
        om = 1.0f / o->mass_kg;
        oi = 1.0f / o->inertia;
        qx = (float)p->x + rx - o->x;
        qy = (float)p->y + ry - o->y;
    }

    /* Separate the bodies so the point cannot nest inside. */
    float share = im / (im + om);
    p->x += (double)(nx * pen * share);
    p->y += (double)(ny * pen * share);
    if (o) {
        o->x -= nx * pen * (1.0f - share);
        o->y -= ny * pen * (1.0f - share);
    }

    float w = (float)p->omega;
    float rvx = (float)p->vx - w * ry, rvy = (float)p->vy + w * rx;
    if (o) {
        rvx -= o->vx - o->omega * qy;
        rvy -= o->vy + o->omega * qx;
    }
    float vn = rvx * nx + rvy * ny;
    if (vn >= 0.0f) return 0.0f;

    float tx = -ny, ty = nx;
    float vt = rvx * tx + rvy * ty;
    float rn = rx * ny - ry * nx, rt = rx * ty - ry * tx;
    float qn = qx * ny - qy * nx, qt = qx * ty - qy * tx;

    /* Relative velocity change per unit impulse: normal, tangent, coupling. */
    float knn = im + om + ii * rn * rn + oi * qn * qn;
    float ktt = im + om + ii * rt * rt + oi * qt * qt;
    float knt = ii * rn * rt + oi * qn * qt;

    /* Try a sticking contact first; slide if it needs too much friction. */
    float an = -(1.0f + m->wall_restitution) * vn, at = -vt;
    float det = knn * ktt - knt * knt;
    float jn = (an * ktt - at * knt) / det;
    float jt = (at * knn - an * knt) / det;
    if (jn <= 0.0f || fabsf(jt) > mu * jn) {
        float dir = vt > 0.0f ? -mu : mu;
        float k = knn + dir * knt;
        if (k < 0.1f * knn) { k = knn; dir = 0.0f; }
        jn = an / k;
        jt = dir * jn;
    }

    float jx = jn * nx + jt * tx, jy = jn * ny + jt * ty;
    float vn2 = vn + knn * jn + knt * jt;
    float vt2 = vt + knt * jn + ktt * jt;
    float lost = -0.5f * (jn * (vn + vn2) + jt * (vt + vt2));

    add_velocity(p, jx * im, jy * im);
    p->omega += (double)((rx * jy - ry * jx) * ii);
    if (o) {
        o->vx -= jx * om;
        o->vy -= jy * om;
        o->omega -= (qx * jy - qy * jx) * oi;
    }
    return lost > 0.0f ? lost : 0.0f;
}

static void collide_wall_point(plant_t *p, float rx, float ry, float mu) {
    float a = p->prm.arena_half_m;
    static const float nx[4] = { -1.0f, 1.0f, 0.0f, 0.0f };
    static const float ny[4] = { 0.0f, 0.0f, -1.0f, 1.0f };
    for (int i = 0; i < 4; i++) {
        float d = -(((float)p->x + rx) * nx[i] + ((float)p->y + ry) * ny[i]) - a;
        if (d > 0.0f)
            p->contacts.wall_j += contact(p, NULL, rx, ry, nx[i], ny[i], d, mu);
    }
}

static void collide_walls(plant_t *p) {
    const plant_params_t *m = &p->prm;
    float a = m->arena_half_m, reach = a - m->tip_radius_m;
    if (fabs(p->x) < (double)reach && fabs(p->y) < (double)reach) return;

    float r = m->body_radius_m;
    if (p->x > 0.0) collide_wall_point(p, r, 0.0f, m->wall_mu);
    else            collide_wall_point(p, -r, 0.0f, m->wall_mu);
    if (p->y > 0.0) collide_wall_point(p, 0.0f, r, m->wall_mu);
    else            collide_wall_point(p, 0.0f, -r, m->wall_mu);

    for (int i = 0; i < NUM_TEETH; i++) {
        float ang = (float)p->heading + (float)i * (TWO_PI / NUM_TEETH);
        collide_wall_point(p, m->tip_radius_m * cosf(ang), m->tip_radius_m * sinf(ang),
                           m->wall_mu);
    }
}

/* The opponent's weapon, when it is what got touched.
 *
 * How much of its energy goes over depends on bite: how far the robots close
 * between one tooth and the next. All of it at BITE_FULL_M, which is the usual
 * rule of thumb for a good bite, and little when it only skitters. Most of that
 * goes into cuts and lift; a quarter comes back as a shove. A vertical spinner
 * throws the melty back. A bar strikes sideways, against or with the melty's
 * spin. The reaction upsets the striker as well: half as long, per joule, as
 * being hit does. (lx, ly) is the contact in the opponent's own frame. */
static void opponent_weapon(plant_t *p, float nx, float ny, float lx, float ly,
                            float closing) {
    opponent_t *o = p->opp;
    if (o->weapon_type == WEAPON_NONE || o->weapon < 0.3f || o->weapon_wait > 0.0f) return;
    float bite = closing / (o->weapon * o->weapon_teeth_hz);
    float share = clampf(bite / BITE_FULL_M, 0.1f, 1.0f);
    float e = o->weapon_j * o->weapon * o->weapon * share;
    p->contacts.opp_weapon_j += e;
    o->weapon *= sqrtf(1.0f - 0.96f * share);
    o->weapon_wait = 0.1f;
    float upset = 0.5f * e * o->stun_s_per_j;
    if (upset > o->stun_left) o->stun_left = upset;
    if (o->weapon_type == WEAPON_BAR) {
        float im = 1.0f / p->prm.mass_kg, om = 1.0f / o->mass_kg;
        float j = sqrtf(2.0f * 0.25f * e / (im + om));
        /* The bar turns counter-clockwise about a point near the front. Push
         * halfway between the way it moves there and straight out. */
        float c = cosf(o->heading), s = sinf(o->heading), ax = lx - BAR_AXIS * o->half_l;
        float r_bar = sqrtf(ax * ax + ly * ly) + 1e-6f;
        float dx = nx + (-ly * c - ax * s) / r_bar, dy = ny + (-ly * s + ax * c) / r_bar;
        float n = sqrtf(dx * dx + dy * dy) + 1e-6f;
        float jx = j * dx / n, jy = j * dy / n;
        add_velocity(p, jx * im, jy * im);
        float r = p->prm.body_radius_m;
        p->omega += (double)((-nx * r * jy + ny * r * jx) / p->prm.inertia);
        o->vx -= jx * om;
        o->vy -= jy * om;
        return;
    }
    float dv = sqrtf(2.0f * 0.25f * e / p->prm.mass_kg);
    add_velocity(p, nx * dv, ny * dv);
}

static void collide_opponent(plant_t *p) {
    opponent_t *o = p->opp;
    const plant_params_t *m = &p->prm;
    float dx = (float)p->x - o->x, dy = (float)p->y - o->y;
    float reach = m->tip_radius_m + sqrtf(o->half_l * o->half_l + o->half_w * o->half_w);
    if (dx * dx + dy * dy > reach * reach) return;

    float gap = sqrtf(dx * dx + dy * dy) + 1e-6f;
    float closing = -(((float)p->vx - o->vx) * dx + ((float)p->vy - o->vy) * dy) / gap;

    float c = cosf(o->heading), s = sinf(o->heading);
    bool front = false;
    float fnx = 0.0f, fny = 0.0f, flx = 0.0f, fly = 0.0f, hard = 0.0f;

    /* Teeth: a point inside the box leaves by the nearest face. */
    for (int i = 0; i < NUM_TEETH; i++) {
        float ang = (float)p->heading + (float)i * (TWO_PI / NUM_TEETH);
        float rx = m->tip_radius_m * cosf(ang), ry = m->tip_radius_m * sinf(ang);
        float ex = (float)p->x + rx - o->x, ey = (float)p->y + ry - o->y;
        float lx = ex * c + ey * s, ly = -ex * s + ey * c;
        float px = o->half_l - fabsf(lx), py = o->half_w - fabsf(ly);
        if (px <= 0.0f || py <= 0.0f) continue;
        float nlx = 0.0f, nly = 0.0f, pen;
        if (px < py) { nlx = lx > 0.0f ? 1.0f : -1.0f; pen = px; }
        else         { nly = ly > 0.0f ? 1.0f : -1.0f; pen = py; }
        float nx = nlx * c - nly * s, ny = nlx * s + nly * c;
        bool on_wedge = o->wedge && nlx > 0.5f;
        float e = contact(p, o, rx, ry, nx, ny, pen, on_wedge ? WEDGE_MU : m->tooth_mu);
        if (e > 0.0f) {
            p->contacts.tooth_j += e;
            p->contacts.tooth_hits++;
            hard += e;
        }
        /* A bar also sweeps the front part of both sides. */
        bool swept = o->weapon_type == WEAPON_BAR && lx > 0.4f * o->half_l;
        if (nlx > 0.5f || swept) { front = true; fnx = nx; fny = ny; flx = lx; fly = ly; }
    }

    /* Ring: closest point of the box to the spin centre. */
    dx = (float)p->x - o->x;
    dy = (float)p->y - o->y;
    float lx = dx * c + dy * s, ly = -dx * s + dy * c;
    float qx = clampf(lx, -o->half_l, o->half_l), qy = clampf(ly, -o->half_w, o->half_w);
    float gx = lx - qx, gy = ly - qy;
    float d = sqrtf(gx * gx + gy * gy);
    if (d > 1e-5f && d < m->body_radius_m) {
        float nlx = gx / d, nly = gy / d;
        float nx = nlx * c - nly * s, ny = nlx * s + nly * c;
        float r = m->body_radius_m;
        p->contacts.body_j += contact(p, o, -nx * r, -ny * r, nx, ny, r - d, m->wall_mu);
        if (nlx > 0.7f) { front = true; fnx = nx; fny = ny; flx = qx; fly = qy; }
    }

    if (front && o->wedge) p->lifted = WEDGE_LIFT_S;
    if (front) opponent_weapon(p, fnx, fny, flx, fly, closing);
    float stun = hard * o->stun_s_per_j;
    if (hard > 3.0f && stun > o->stun_left) o->stun_left = stun;
}

/* The opponent is a box; keep its corners inside the arena. */
static void opponent_walls(opponent_t *o, float a) {
    float c = fabsf(cosf(o->heading)), s = fabsf(sinf(o->heading));
    float ex = a - (o->half_l * c + o->half_w * s);
    float ey = a - (o->half_l * s + o->half_w * c);
    if (o->x >  ex) { o->x =  ex; if (o->vx > 0.0f) o->vx *= -0.3f; }
    if (o->x < -ex) { o->x = -ex; if (o->vx < 0.0f) o->vx *= -0.3f; }
    if (o->y >  ey) { o->y =  ey; if (o->vy > 0.0f) o->vy *= -0.3f; }
    if (o->y < -ey) { o->y = -ey; if (o->vy < 0.0f) o->vy *= -0.3f; }
}

/* ---- stepping ---- */

void plant_step(plant_t *p, float throttle_a, float throttle_b, float dt) {
    if (dt <= 0.0f) return;
    throttle_a = clampf(throttle_a, 0.0f, 1.0f);
    throttle_b = clampf(throttle_b, 0.0f, 1.0f);
    int n = (int)(dt / PLANT_SUBSTEP_S + 0.5f);
    if (n < 1) n = 1;
    float h = dt / (float)n;
    double omega_start = p->omega;

    for (int i = 0; i < n; i++) {
        double omega_before = p->omega;
        drive_substep(p, throttle_a, throttle_b, h);
        p->x += p->vx * h;
        p->y += p->vy * h;
        p->heading += 0.5 * (omega_before + p->omega) * h;
        if (p->opp) {
            opponent_step(p->opp, h);
            collide_opponent(p);
            opponent_walls(p->opp, p->prm.arena_half_m);
        }
        collide_walls(p);
    }
    p->alpha = (float)(p->omega - omega_start) / dt;
}

void plant_kick_omega(plant_t *p, float domega) {
    p->omega += (double)domega;
    float ratio = p->prm.spin_dir * p->prm.motor_offset_m / p->prm.wheel_radius_m;
    p->wheel_a += domega * ratio;
    p->wheel_b += domega * ratio;
}

void plant_kick_velocity(plant_t *p, float dvx, float dvy) {
    add_velocity(p, dvx, dvy);
}

void plant_set_pose(plant_t *p, float x, float y, float vx, float vy) {
    p->x = x;  p->y = y;
    p->vx = vx; p->vy = vy;
}

imu_synth_t *plant_synth(plant_t *p) {
    return &p->synth;
}

void plant_read_imu(plant_t *p, mat_t *z, float dt) {
    float k = dt > 0.0f ? 1.0f / dt : 0.0f;
    float alpha = (float)(p->omega - p->omega_at_read) * k;
    imu_synth_read(&p->synth, (float)p->omega, alpha, p->dv_x * k, p->dv_y * k, dt, z);
    p->omega_at_read = p->omega;
    p->dv_x = p->dv_y = 0.0f;
}

plant_contacts_t plant_take_contacts(plant_t *p) {
    plant_contacts_t c = p->contacts;
    p->contacts = (plant_contacts_t){0};
    return c;
}

float plant_true_heading(const plant_t *p) {
    return wrap_0_2pi((float)fmod(p->heading, 6.283185307179586));
}
float plant_true_omega(const plant_t *p) { return (float)p->omega; }
float plant_true_alpha(const plant_t *p) { return p->alpha; }

void plant_position(const plant_t *p, float *x, float *y) {
    *x = (float)p->x;
    *y = (float)p->y;
}
void plant_velocity(const plant_t *p, float *vx, float *vy) {
    *vx = (float)p->vx;
    *vy = (float)p->vy;
}
void plant_wheel_rpm(const plant_t *p, float *a, float *b) {
    *a = p->wheel_a * (60.0f / TWO_PI);
    *b = p->wheel_b * (60.0f / TWO_PI);
}
float plant_wheel_slip(const plant_t *p)    { return p->slip; }
float plant_battery_volts(const plant_t *p) { return p->volts; }
float plant_battery_mah(const plant_t *p)   { return p->used_mah; }
float plant_arena_size(const plant_t *p)    { return p->prm.arena_half_m; }
float plant_body_radius(const plant_t *p)   { return p->prm.body_radius_m; }
float plant_tip_radius(const plant_t *p)    { return p->prm.tip_radius_m; }
