#include "pid.h"
#include "test_common.h"

static pid_t make_pid(float kp, float ki, float kd) {
    pid_t pid = {0};
    pid.kp = kp;
    pid.ki = ki;
    pid.kd = kd;
    return pid;
}

static void test_proportional_only(void) {
    pid_t pid = make_pid(1.0f, 0.0f, 0.0f);

    CHECK_INT(pid_update(&pid, 10), 10);
    CHECK_INT(pid_update(&pid, -10), -10);
    CHECK_INT(pid_update(&pid, 0), 0);
    CHECK_INT(pid.prev, 0);
}

static void test_derivative_term(void) {
    pid_t pid = make_pid(0.0f, 0.0f, 1.0f);

    /* First call differentiates against the zero-initialized previous error. */
    CHECK_INT(pid_update(&pid, 5), 5);
    CHECK_INT(pid_update(&pid, 5), 0);
    CHECK_INT(pid_update(&pid, 8), 3);
    CHECK_INT(pid_update(&pid, 4), -4);
    CHECK_INT(pid.prev, 4);
}

static void test_integral_term(void) {
    pid_t pid = make_pid(0.0f, 1.0f, 0.0f);

    CHECK_INT(pid_update(&pid, 10), 10);
    CHECK_INT(pid_update(&pid, 10), 20);
    CHECK_INT(pid.I, 20);
}

static void test_integral_anti_windup(void) {
    pid_t pid = make_pid(0.0f, 1.0f, 0.0f);

    for (int i = 0; i < 4; i++) {
        CHECK_INT(pid_update(&pid, 1000), 510);
    }
    CHECK_INT(pid.I, 3000);

    for (int i = 0; i < 6; i++) {
        pid_update(&pid, -1000);
    }
    CHECK_INT(pid.I, -3000);
    CHECK_INT(pid_update(&pid, 0), -510);
}

static void test_output_clamp(void) {
    pid_t pid = make_pid(1.0f, 0.0f, 0.0f);

    CHECK_INT(pid_update(&pid, 510), 510);
    CHECK_INT(pid_update(&pid, 511), 510);
    CHECK_INT(pid_update(&pid, -511), -510);

    pid = make_pid(1.0f, 0.0f, 0.0f);
    CHECK_INT(pid_update(&pid, -510), -510);
}

static void test_combined_formula(void) {
    pid_t pid = make_pid(2.0f, 3.0f, 4.0f);

    /* First call: P=10, I=10, D=10 -> 20 + 30 + 40 = 90. */
    CHECK_INT(pid_update(&pid, 10), 90);
    CHECK_INT(pid.I, 10);
    CHECK_INT(pid.prev, 10);

    /* Second call: P=20, I=30, D=10 -> 40 + 90 + 40 = 170. */
    CHECK_INT(pid_update(&pid, 20), 170);
    CHECK_INT(pid.I, 30);
    CHECK_INT(pid.prev, 20);
}

int main(void) {
    test_proportional_only();
    test_derivative_term();
    test_integral_term();
    test_integral_anti_windup();
    test_output_clamp();
    test_combined_formula();
    TEST_SUMMARY();
}
