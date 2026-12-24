#pragma once

/*
 * Which way the robot points, followed through tilting, tumbling and flips.
 *
 * The filter in ekf.h gives the spin about the robot's own axis. Adding that up is only
 * the heading while the robot lies flat: rocked on its rim, or thrown, it also turns about
 * the other two axes, and each knock then leaves the heading somewhere else. So this
 * follows all three rates and reads the heading off the result.
 *
 * Nothing measures the tilt itself, so it is eased back to level, which is where the
 * robot spends nearly all its time.
 */

#include "math/linalg.h"

#include <stdbool.h>

typedef struct {
    float q[4];              /* body to arena, w x y z */
    float spun;              /* the filter's heading at the last step */
} attitude_t;

void attitude_init(attitude_t *a, bool upside_down);

/* Rocking swings the accelerometers too, which reads as spin. Take it out of a
 * measurement vector (meas_model.h) before the filter sees it. gyro_x and gyro_y are the
 * robot's own, rad/s, as from imu_gyro_xy(). */
void attitude_unrock(mat_t *z, float gyro_x, float gyro_y);

/* `spun` is the filter's heading, not its rate: after a hit it corrects the heading for
 * the moments it was behind, which the rate alone would lose. `upside_down` is what the control loop makes of the way the
 * robot spins, and is believed over the tilt here once it spins fast. Returns the heading
 * in [0, 2 pi) counted as the filter counts it: the way the robot itself turns, so
 * backwards while it is upside down. */
float attitude_step(attitude_t *a, float gyro_x, float gyro_y, float spun,
                    bool upside_down, float dt);
