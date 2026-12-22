#pragma once

/*
 * What an overhead camera and its tracker would report: late, noisy, offset,
 * with gaps, robots that melt into one blob when they touch, and names swapped
 * for a while afterwards. The default numbers are mostly guesses, to be
 * replaced once there is footage of this robot.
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
} camera_params_t;

void camera_default(camera_params_t *c);

typedef struct {
    camera_params_t p;
    uint64_t rng;
    float bias_x, bias_y;
    float gap_left, swap_left;
    bool  merged;
} camera_t;

typedef struct {
    float x, y, opp_x, opp_y, spin;
    bool  valid;
} camera_view_t;

void camera_init(camera_t *c, const camera_params_t *p, uint64_t seed);

/* One picture, `dt` after the last. Pass where things were when it was taken. */
camera_view_t camera_look(camera_t *c, float x, float y, float opp_x, float opp_y,
                          float spin, float dt);
