#include "camera.h"

#include "rng.h"

#include <math.h>

#define WRONG_NEAR_M 0.5f
#define WRONG_S 0.15f      /* typical length of a mistake: a guess */

void camera_default(camera_params_t *c) {
    c->on = true;
    c->delay_s = 0.05f;
    c->noise_m = 0.01f;
    c->bias_m = 0.03f;
    c->spin_noise = 0.03f;
    c->lost_share = 0.05f;
    c->gap_s = 0.2f;
    c->merge_m = 0.19f;
    c->swap_chance = 0.1f;
    c->wrong_share = 0.05f;
    c->wrong_m = 0.6f;
    c->led_noise = 0.09f;
    c->sees_led = true;
}

void camera_init(camera_t *c, const camera_params_t *p, uint64_t seed) {
    *c = (camera_t){ .p = *p, .rng = seed * 0x9E3779B97F4A7C15ULL + 77 };
    float a = 6.2831853f * rng_unit(&c->rng);
    c->bias_x = p->bias_m * cosf(a);
    c->bias_y = p->bias_m * sinf(a);
}

camera_view_t camera_look(camera_t *c, float x, float y, float opp_x, float opp_y,
                          float spin, float led_error, float dt) {
    const camera_params_t *p = &c->p;
    uint64_t *r = &c->rng;

    bool merged = hypotf(opp_x - x, opp_y - y) < p->merge_m;
    if (c->merged && !merged && rng_unit(r) < p->swap_chance)
        c->swap_left = 0.5f + 0.5f * rng_unit(r);
    c->merged = merged;
    c->swap_left -= dt;

    /* Gaps last gap_s on average and come often enough to lose lost_share. */
    c->gap_left -= dt;
    if (c->gap_left <= 0.0f && p->lost_share > 0.0f &&
        rng_unit(r) < dt * p->lost_share / (p->gap_s * (1.0f - p->lost_share)))
        c->gap_left = -p->gap_s * logf(1.0f - rng_unit(r));

    if (merged) {
        x = opp_x = 0.5f * (x + opp_x);
        y = opp_y = 0.5f * (y + opp_y);
    } else if (c->swap_left > 0.0f) {
        float t = x; x = opp_x; opp_x = t;
        t = y; y = opp_y; opp_y = t;
    }
    /* A confident mistake about the opponent, only with the robots close. */
    c->wrong_left -= dt;
    float away = hypotf(opp_x - x, opp_y - y);
    if (c->wrong_left <= 0.0f && away < WRONG_NEAR_M && p->wrong_share > 0.0f &&
        rng_unit(r) < dt * p->wrong_share / (WRONG_S * (1.0f - p->wrong_share))) {
        c->wrong_left = -WRONG_S * logf(1.0f - rng_unit(r));
        c->wrong_dir = 6.2831853f * rng_unit(r);
    }
    if (c->wrong_left > 0.0f) {
        opp_x += p->wrong_m * cosf(c->wrong_dir);
        opp_y += p->wrong_m * sinf(c->wrong_dir);
    }

    camera_view_t v = {
        .x = x + c->bias_x + p->noise_m * rng_gauss(r),
        .y = y + c->bias_y + p->noise_m * rng_gauss(r),
        .opp_x = opp_x + c->bias_x + p->noise_m * rng_gauss(r),
        .opp_y = opp_y + c->bias_y + p->noise_m * rng_gauss(r),
        .spin = spin * (1.0f + p->spin_noise * rng_gauss(r)),
        .led_error = led_error + p->led_noise * rng_gauss(r),
        .led_valid = p->sees_led && c->gap_left <= 0.0f,
        .valid = c->gap_left <= 0.0f,
    };
    return v;
}
