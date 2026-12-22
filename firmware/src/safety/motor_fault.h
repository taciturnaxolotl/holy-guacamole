#pragma once

#include <stdbool.h>

/*
 * Dropped-command latch. Pure logic, no pico headers, so the host tests run
 * the same code as the robot.
 *
 * A dropped DSHOT frame means an ESC may still be executing an old command,
 * so the fault must disarm and stay set. It clears only once commands are
 * getting through again AND the operator holds the arm switch low on a live
 * link. The arming interlock then needs its usual low-to-high move, so
 * clearing the fault can never spin the robot up by itself.
 *
 *   latched  current fault state.
 *   sent_ok  the last command reached both ESC drivers.
 *   arm_low  arm switch at its low stop on a healthy link.
 *
 * Returns the new fault state.
 */
static inline bool motor_fault_update(bool latched, bool sent_ok, bool arm_low) {
    if (!sent_ok) return true;
    return latched && !arm_low;
}
