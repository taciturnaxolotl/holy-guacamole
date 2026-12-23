#pragma once

/*
 * What an overhead camera and its tracker would report: late, noisy, offset,
 * with gaps, robots that melt into one blob when they touch, and names swapped
 * for a while afterwards, and now and then a confident wrong answer. Gaps and
 * wrong answers follow a colour tracker tried on NHRL overhead video; delay,
 * offset, swaps and noise are guesses.
 */

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool  on;
    float delay_s;       /* shutter to stick */
    float noise_m;       /* each axis, each picture */
    float bias_m;        /* fixed for the fight, in a random direction */
    float spin_noise;    /* fraction */
    float lost_share;    /* of the time, neither robot is found */
    float gap_s;         /* typical length of one such gap */
    float merge_m;       /* closer than this they are seen as one */
    float swap_chance;   /* that they come apart with their names swapped */
    float wrong_share;   /* of the time near each other, the opponent is reported */
    float wrong_m;       /* this far from where it is */
    float led_noise;     /* rad */
    bool  sees_led;      /* and so can work the trim stick */
} camera_params_t;

void camera_default(camera_params_t *c);

typedef struct {
    camera_params_t p;
    uint64_t rng;
    float bias_x, bias_y;
    float gap_left, swap_left, wrong_left, wrong_dir;
    bool  merged;
} camera_t;

typedef struct {
    float x, y, opp_x, opp_y, spin, led_error;
    bool  valid, led_valid;
} camera_view_t;

void camera_init(camera_t *c, const camera_params_t *p, uint64_t seed);

/* One picture, `dt` after the last. Pass where things were when it was taken. */
camera_view_t camera_look(camera_t *c, float x, float y, float opp_x, float opp_y,
                          float spin, float led_error, float dt);
