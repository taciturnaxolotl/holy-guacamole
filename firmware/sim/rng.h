#pragma once

#include <math.h>
#include <stdint.h>

/* xorshift64*. Deterministic; keep a nonzero state. Returns 0 up to 1. */
static inline float rng_unit(uint64_t *s) {
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return (float)((x * 0x2545F4914F6CDD1DULL) >> 40) / (float)(1 << 24);
}

/* Mean 0, standard deviation 1. */
static inline float rng_gauss(uint64_t *s) {
    float u1 = rng_unit(s), u2 = rng_unit(s);
    if (u1 < 1e-7f) u1 = 1e-7f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
}
