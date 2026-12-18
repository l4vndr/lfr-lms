#pragma once

#include <stdio.h>
#include <string.h>

static int test_checks_run = 0;
static int test_checks_failed = 0;

#define CHECK(condition)                                                     \
    do {                                                                     \
        test_checks_run++;                                                   \
        if (!(condition)) {                                                  \
            test_checks_failed++;                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,          \
                    #condition);                                             \
        }                                                                    \
    } while (0)

#define CHECK_INT(actual, expected)                                          \
    do {                                                                     \
        long actual_value = (long)(actual);                                  \
        long expected_value = (long)(expected);                              \
        test_checks_run++;                                                   \
        if (actual_value != expected_value) {                                \
            test_checks_failed++;                                            \
            fprintf(stderr, "FAIL %s:%d: %s == %ld, expected %ld\n",         \
                    __FILE__, __LINE__, #actual, actual_value,               \
                    expected_value);                                         \
        }                                                                    \
    } while (0)

#define CHECK_STR(actual, expected)                                          \
    do {                                                                     \
        const char *actual_str = (actual);                                   \
        const char *expected_str = (expected);                               \
        test_checks_run++;                                                   \
        if (actual_str == 0 || expected_str == 0 ||                          \
            strcmp(actual_str, expected_str) != 0) {                         \
            test_checks_failed++;                                            \
            fprintf(stderr, "FAIL %s:%d: %s == \"%s\", expected \"%s\"\n",   \
                    __FILE__, __LINE__, #actual,                             \
                    actual_str ? actual_str : "(null)",                      \
                    expected_str ? expected_str : "(null)");                 \
        }                                                                    \
    } while (0)

#define TEST_SUMMARY()                                                       \
    do {                                                                     \
        printf("%s: %d checks, %d failed\n", __FILE__, test_checks_run,      \
               test_checks_failed);                                          \
        return test_checks_failed ? 1 : 0;                                   \
    } while (0)
