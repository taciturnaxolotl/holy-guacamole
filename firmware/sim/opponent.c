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
}

void opponent_command(opponent_t *o, float speed, float turn) {
    o->cmd_speed = speed;
    o->cmd_turn = turn;
}

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* How a person who has fought spinners drives. */
#define REACTION_S 0.22f      /* the target is seen this late */
#define TURN_GAIN 10.0f       /* rad/s asked for per rad off */
#define TURN_FIX 6.0f         /* more stick while it does not turn as asked, 1/s */
#define FAST_RAD_S 230.0f     /* a melty this fast bites */
#define WEAK_RAD_S 130.0f     /* and this slow it is easy prey */
#define CREEP 0.35f           /* of full speed */
#define SCOOP_M 0.18f         /* a target this close ahead is on the scoop */
#define LIFT_S 2.0f           /* holds it up at most this long */
#define STUCK_S 0.35f
#define UNSTICK_S 0.30f

typedef struct { float x, y; } spot_t;

/* Point the front, or the back if `reverse`, at a spot and go there. */
static void drive_to(opponent_t *o, spot_t to, float speed, bool reverse, float dt) {
    float want = atan2f(to.y - o->y, to.x - o->x) - (reverse ? 3.14159265f : 0.0f);
    float err = wrap_pi(want - o->heading);
    float rate = clampf(TURN_GAIN * err, -o->top_turn, o->top_turn);
    /* It turns less than asked while the weapon's motor twists it round. */
    o->turn_fix = clampf(o->turn_fix + TURN_FIX * (rate - o->omega) * dt,
                         -o->top_turn, o->top_turn);
    if (rate * o->turn_fix < 0.0f && fabsf(err) > 0.3f) o->turn_fix = 0.0f;
    /* Curve in rather than stop to aim. */
    float go = clampf(1.4f * cosf(err) - 0.2f, 0.0f, 1.0f) * speed;
    /* Full stick is full stick: what one wheel gains to turn, both lose ahead. */
    float turn = rate + o->turn_fix;
    float most = clampf(o->top_speed - o->half_w * fabsf(turn), 0.0f, o->top_speed);
    if (go > most) go = most;
    opponent_command(o, reverse ? -go : go, turn);
}

/* Away from the target, the way that leaves most room. */
static void keep_away(opponent_t *o, spot_t foe, float lim, float dt) {
    spot_t best = { 0.0f, 0.0f };
    float most = -1e9f;
    for (int i = 0; i < 12; i++) {
        float a = 0.5235988f * (float)i;
        spot_t s = { clampf(o->x + 0.5f * cosf(a), -lim, lim),
                     clampf(o->y + 0.5f * sinf(a), -lim, lim) };
        float mx = 0.5f * (o->x + s.x), my = 0.5f * (o->y + s.y);
        float room = hypotf(s.x - foe.x, s.y - foe.y) + hypotf(mx - foe.x, my - foe.y);
        /* Corners are traps, and turning round takes time. */
        float corner = clampf(hypotf(s.x, s.y) - 0.9f, 0.0f, 1.0f);
        float turn = fabsf(sinf(a - o->heading));
        float score = room - corner - 0.2f * turn + 0.5f * hypotf(s.x - o->x, s.y - o->y);
        if (score > most) {
            most = score;
            best = s;
        }
    }
    bool back = cosf(atan2f(best.y - o->y, best.x - o->x) - o->heading) < 0.0f;
    drive_to(o, best, o->top_speed, back, dt);
}

void opponent_steer(opponent_t *o, float tx, float ty, float tvx, float tvy,
                    float target_omega, float arena_half, float dt) {
    if (o->kind == OPP_STILL) {
        opponent_command(o, 0.0f, 0.0f);
        return;
    }
    float lim = arena_half - 0.09f, spin = fabsf(target_omega);
    float dist = hypotf(tx - o->x, ty - o->y);
    bool fast = spin > FAST_RAD_S, weak = spin < WEAK_RAD_S;
    bool armed = o->weapon_type != WEAPON_NONE;

    /* Against a wall or on its edge: back off with a twist and try again. */
    bool pushing = fabsf(o->cmd_speed) > 0.3f * o->top_speed && dist > 0.25f;
    bool still = hypotf(o->vx, o->vy) < 0.1f;
    o->stuck_s = pushing && still ? o->stuck_s + dt : 0.0f;
    if (o->stuck_s > STUCK_S) {
        o->unstick_s = UNSTICK_S;
        o->unstick_speed = o->cmd_speed > 0.0f ? -o->top_speed : o->top_speed;
        o->stuck_s = 0.0f;
    }
    if (o->unstick_s > 0.0f) {
        o->unstick_s -= dt;
        opponent_command(o, o->unstick_speed, 0.5f * o->top_turn);
        return;
    }

    /* Where the target is now, and will be when it gets there. One without a
     * weapon does better chasing than cutting it off. */
    float lead = (armed ? REACTION_S : 0.0f) + clampf(dist / o->top_speed, 0.0f, 0.4f);
    spot_t now = { clampf(tx + tvx * REACTION_S, -lim, lim),
                   clampf(ty + tvy * REACTION_S, -lim, lim) };
    spot_t meet = { clampf(tx + tvx * lead, -lim, lim), clampf(ty + tvy * lead, -lim, lim) };

    /* Wait for the weapon, unless the target is as slow. */
    bool wait = armed && o->weapon < (weak ? 0.4f : 0.8f);
    if (o->kind == OPP_PATIENT) wait = fast;
    if (wait) {
        if (dist < (armed ? 0.5f : 0.9f)) keep_away(o, now, lim, dt);
        else drive_to(o, meet, 0.0f, false, dt);      /* turn to face it */
        return;
    }
    /* Creep in on one that bites, so that it cannot be sidestepped. */
    bool creep = o->careful && fast && dist < 0.8f && dist > 0.3f;
    if (o->all_round) creep = false;
    bool back = o->all_round && cosf(atan2f(meet.y - o->y, meet.x - o->x) - o->heading) < 0.0f;
    drive_to(o, meet, creep ? CREEP * o->top_speed : o->top_speed, back, dt);
}

bool opponent_lift(opponent_t *o, float tx, float ty, bool on_its_back, float dt) {
    if (!o->lifter) return false;
    float c = cosf(o->heading), s = sinf(o->heading), dx = tx - o->x, dy = ty - o->y;
    float ahead = dx * c + dy * s, aside = -dx * s + dy * c;
    bool on_scoop = ahead > 0.0f && ahead < SCOOP_M && fabsf(aside) < 0.07f;
    if (o->lift_s > 0.0f) {
        o->lift_s += dt;
        /* The arm needs a moment to do anything, so do not give up on it at once. */
        bool done = o->righting ? o->lift_s > 0.8f
                                : o->lift_s > LIFT_S || (!on_scoop && o->lift_s > 0.4f);
        if (done) {
            o->lift_s = 0.0f;
            o->lower_s = 0.5f;
        }
    } else if (o->lower_s > 0.0f) {
        o->lower_s -= dt;
    } else if (on_scoop || on_its_back) {
        o->lift_s = dt;
        o->righting = on_its_back;
    }
    if (o->righting && o->lift_s > 0.0f) opponent_command(o, -o->top_speed, 0.0f);
    return o->lift_s > 0.0f;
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
