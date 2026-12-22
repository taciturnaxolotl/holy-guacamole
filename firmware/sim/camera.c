#include "camera.h"

#include <math.h>

void camera_default(camera_params_t *c) {
    c->on = true;
    c->delay_s = 0.05f;
    c->noise_m = 0.01f;
    c->bias_m = 0.03f;
    c->spin_noise = 0.03f;
    c->lost_share = 0.1f;
    c->gap_s = 0.5f;
    c->merge_m = 0.19f;
    c->swap_chance = 0.3f;
}

/* 0 to 1 */
static float uniform(uint64_t *s) {
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return (float)((x * 0x2545F4914F6CDD1DULL) >> 40) / (float)(1 << 24);
}

static float gauss(uint64_t *s) {
    return sqrtf(-2.0f * logf(1.0f - uniform(s))) * cosf(6.2831853f * uniform(s));
}

void camera_init(camera_t *c, const camera_params_t *p, uint64_t seed) {
    *c = (camera_t){ .p = *p, .rng = seed * 0x9E3779B97F4A7C15ULL + 77 };
    float a = 6.2831853f * uniform(&c->rng);
    c->bias_x = p->bias_m * cosf(a);
    c->bias_y = p->bias_m * sinf(a);
}

camera_view_t camera_look(camera_t *c, float x, float y, float opp_x, float opp_y,
                          float spin, float dt) {
    const camera_params_t *p = &c->p;
    uint64_t *r = &c->rng;

    bool merged = hypotf(opp_x - x, opp_y - y) < p->merge_m;
    if (c->merged && !merged && uniform(r) < p->swap_chance)
        c->swap_left = 0.5f + 0.5f * uniform(r);
    c->merged = merged;
    c->swap_left -= dt;

    /* Gaps last gap_s on average and come often enough to lose lost_share. */
    c->gap_left -= dt;
    if (c->gap_left <= 0.0f && p->lost_share > 0.0f &&
        uniform(r) < dt * p->lost_share / (p->gap_s * (1.0f - p->lost_share)))
        c->gap_left = -p->gap_s * logf(1.0f - uniform(r));

    if (merged) {
        x = opp_x = 0.5f * (x + opp_x);
        y = opp_y = 0.5f * (y + opp_y);
    } else if (c->swap_left > 0.0f) {
        float t = x; x = opp_x; opp_x = t;
        t = y; y = opp_y; opp_y = t;
    }
    camera_view_t v = {
        .x = x + c->bias_x + p->noise_m * gauss(r),
        .y = y + c->bias_y + p->noise_m * gauss(r),
        .opp_x = opp_x + c->bias_x + p->noise_m * gauss(r),
        .opp_y = opp_y + c->bias_y + p->noise_m * gauss(r),
        .spin = spin * (1.0f + p->spin_noise * gauss(r)),
        .valid = c->gap_left <= 0.0f,
    };
    return v;
}
