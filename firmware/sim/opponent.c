#include "opponent.h"

#include "math/angle.h"

#include <math.h>

#define GRAVITY 9.80665f

void opponent_init(opponent_t *o, opponent_kind_t kind) {
    *o = (opponent_t){0};
    o->kind = kind;
    o->mass_kg = 0.454f;
    o->half_l = 0.075f;
    o->half_w = 0.070f;
    o->inertia = o->mass_kg * (o->half_l * o->half_l + o->half_w * o->half_w) / 3.0f;
    o->mu = 0.8f;
    o->top_speed = 2.0f;
    o->top_turn = 12.0f;
    o->weapon_tau_s = 1.0f;
    o->stun_s_per_j = 0.06f;
    /* Ask Aaron works out 10 to 53 J for 1 lb blades at 8,000 to 16,000 rpm; which
     * of these has which is a guess. The speed of the last three is a 1 lb drive
     * sprint quoted by Ask Aaron: 6 mph after 6 ft. */
    switch (kind) {
    case OPP_VERT:
        o->weapon_type = WEAPON_VERTICAL;
        o->weapon_j = 25.0f;
        o->weapon_teeth_hz = 400.0f;    /* 12,000 rpm, 2 teeth */
        break;
    case OPP_WEDGE:
        o->wedge = true;
        o->careful = true;
        o->top_speed = 2.7f;
        break;
    case OPP_BAR:
        o->weapon_type = WEAPON_BAR;
        o->weapon_j = 45.0f;
        o->weapon_teeth_hz = 270.0f;    /* 8,000 rpm */
        o->weapon_tau_s = 2.0f;
        o->careful = true;
        o->top_speed = 2.2f;
        break;
    case OPP_DRUM:
        o->weapon_type = WEAPON_VERTICAL;
        o->weapon_j = 15.0f;
        o->weapon_teeth_hz = 530.0f;    /* 16,000 rpm */
        o->weapon_tau_s = 0.5f;
        o->careful = true;
        o->top_speed = 2.7f;
        break;
    default:
        break;
    }
    /* The first vertical spinner starts at full speed; the rest spin up from
     * the start, as the melty does. */
    if (kind == OPP_VERT) o->weapon = 1.0f;
}

void opponent_command(opponent_t *o, float speed, float turn) {
    o->cmd_speed = speed;
    o->cmd_turn = turn;
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* Drives like someone who has fought spinners: aims where the target will be,
 * slows down rather than overshoot, and backs off while its weapon is slow. */
static void careful_steer(opponent_t *o, float tx, float ty, float tvx, float tvy,
                          float target_omega, float arena_half) {
    float dx = tx - o->x, dy = ty - o->y;
    float dist = sqrtf(dx * dx + dy * dy);
    float lead = clampf(dist / o->top_speed, 0.0f, 0.4f);
    float lim = arena_half - 0.09f;
    dx = clampf(tx + tvx * lead, -lim, lim) - o->x;
    dy = clampf(ty + tvy * lead, -lim, lim) - o->y;
    float err = wrap_pi(atan2f(dy, dx) - o->heading);
    float turn = clampf(12.0f * err, -o->top_turn, o->top_turn);
    float facing = clampf(cosf(err), 0.0f, 1.0f);
    bool dangerous = fabsf(target_omega) > 230.0f;
    float speed;

    if (o->weapon_type != WEAPON_NONE && o->weapon < 0.8f && dist < 0.8f) {
        float bx = o->x - 0.2f * cosf(o->heading), by = o->y - 0.2f * sinf(o->heading);
        bool room = fabsf(bx) < lim && fabsf(by) < lim;
        speed = room ? -o->top_speed : 0.0f;
    } else if (dangerous && dist < 0.8f && dist > 0.3f) {
        /* Creep, so that it cannot be sidestepped. */
        speed = 0.35f * o->top_speed * facing * facing;
    } else {
        speed = o->top_speed * facing * facing * facing;
    }
    opponent_command(o, speed, turn);
}

void opponent_steer(opponent_t *o, float tx, float ty, float tvx, float tvy,
                    float target_omega, float arena_half) {
    if (o->kind == OPP_STILL) {
        opponent_command(o, 0.0f, 0.0f);
        return;
    }
    if (o->careful) {
        careful_steer(o, tx, ty, tvx, tvy, target_omega, arena_half);
        return;
    }
    float dx = tx - o->x, dy = ty - o->y;
    float dist = sqrtf(dx * dx + dy * dy);
    float err = wrap_pi(atan2f(dy, dx) - o->heading);
    float turn = clampf(10.0f * err, -o->top_turn, o->top_turn);

    /* Drive in only when roughly pointing at the target. */
    float speed = o->top_speed * clampf(cosf(err) * 1.5f - 0.5f, 0.0f, 1.0f);

    if (o->kind == OPP_PATIENT && fabsf(target_omega) > 230.0f && dist < 0.9f) {
        /* Back away while facing the spinner, unless a wall is behind. */
        float bx = o->x - 0.2f * cosf(o->heading), by = o->y - 0.2f * sinf(o->heading);
        bool room = fabsf(bx) < arena_half - 0.05f && fabsf(by) < arena_half - 0.05f;
        speed = room ? -o->top_speed : o->top_speed;
    } else if (o->kind == OPP_PATIENT && fabsf(target_omega) > 230.0f) {
        speed = 0.0f;
    }
    opponent_command(o, speed, turn);
}

void opponent_step(opponent_t *o, float dt) {
    float c = cosf(o->heading), s = sinf(o->heading);
    float vf = o->vx * c + o->vy * s;       /* forward */
    float vl = -o->vx * s + o->vy * c;      /* sideways */

    bool driving = o->stun_left <= 0.0f;
    if (!driving) o->stun_left -= dt;

    /* One grip budget: stop the sideways slide and chase the speed command. */
    float want_f = driving ? (o->cmd_speed - vf) / dt : -vf / dt * 0.1f;
    float want_l = -vl / dt;
    float amax = o->mu * GRAVITY;
    float mag = sqrtf(want_f * want_f + want_l * want_l);
    float k = mag > amax ? amax / mag : 1.0f;
    vf += want_f * k * dt;
    vl += want_l * k * dt;
    o->vx = vf * c - vl * s;
    o->vy = vf * s + vl * c;

    float want_w = ((driving ? o->cmd_turn : 0.0f) - o->omega) / dt;
    float wmax = 0.6f * amax * o->mass_kg * o->half_w / o->inertia;
    o->omega += clampf(want_w, -wmax, wmax) * dt;

    o->x += o->vx * dt;
    o->y += o->vy * dt;
    o->heading += o->omega * dt;

    o->weapon_wait -= dt;
    if (o->weapon_j > 0.0f) o->weapon += (1.0f - o->weapon) * dt / o->weapon_tau_s;
}
