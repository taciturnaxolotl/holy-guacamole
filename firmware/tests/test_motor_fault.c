/*
 * Dropped-command latch (safety/motor_fault.h), alone and wired to the
 * arming interlock the way main.c wires them.
 */

#include "test_assert.h"

#include "safety/arming.h"
#include "safety/motor_fault.h"

static void test_no_fault_while_sends_succeed(void) {
    ASSERT_TRUE(!motor_fault_update(false, true, false));
    ASSERT_TRUE(!motor_fault_update(false, true, true));
}

static void test_drop_latches_until_switch_low(void) {
    bool f = motor_fault_update(false, false, false);
    ASSERT_TRUE(f);
    for (int i = 0; i < 1000; i++) f = motor_fault_update(f, true, false);
    ASSERT_TRUE(f);
    ASSERT_TRUE(!motor_fault_update(f, true, true));
}

static void test_switch_low_does_not_clear_while_still_dropping(void) {
    ASSERT_TRUE(motor_fault_update(true, false, true));
}

/* One main.c control tick: interlock first, then send, then the latch. */
static bool tick(arming_t *a, bool *fault, bool sent_ok, bool low, bool high) {
    bool armed = arming_update(a, !*fault, low, high);
    *fault = motor_fault_update(*fault, sent_ok, low);
    return armed;
}

static void test_drop_disarms_and_needs_a_fresh_gesture(void) {
    arming_t a;
    bool fault = false;
    arming_init(&a);
    tick(&a, &fault, true, true, false);
    ASSERT_TRUE(tick(&a, &fault, true, false, true));

    tick(&a, &fault, false, false, true);              /* dropped frame */
    for (int i = 0; i < 1000; i++) {
        ASSERT_TRUE(!tick(&a, &fault, true, false, true)); /* switch still high */
    }
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(!tick(&a, &fault, true, true, false)); /* back to low */
    }
    ASSERT_TRUE(!fault);
    ASSERT_TRUE(tick(&a, &fault, true, false, true));   /* re-arms, no reboot */
}

int main(void) {
    RUN_TEST(test_no_fault_while_sends_succeed);
    RUN_TEST(test_drop_latches_until_switch_low);
    RUN_TEST(test_switch_low_does_not_clear_while_still_dropping);
    RUN_TEST(test_drop_disarms_and_needs_a_fresh_gesture);
    return test_report();
}
