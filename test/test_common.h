#ifndef SINGCLI_TEST_COMMON_H
#define SINGCLI_TEST_COMMON_H

#include <stdio.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;
static int g_current_test_failed = 0;

#define TEST_ASSERT(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_current_test_failed = 1;                                        \
            return;                                                           \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_EQ(actual, expected)                                      \
    do {                                                                      \
        auto _a = (actual);                                                   \
        auto _e = (expected);                                                 \
        if (_a != _e) {                                                       \
            fprintf(stderr, "  [FAIL] %s:%d: expected %s == %s\n",            \
                    __FILE__, __LINE__, #actual, #expected);                  \
            g_current_test_failed = 1;                                        \
            return;                                                           \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_STR_EQ(actual, expected)                                  \
    do {                                                                      \
        const char *_a = (actual);                                            \
        const char *_e = (expected);                                          \
        if (_a == nullptr || _e == nullptr || strcmp(_a, _e) != 0) {          \
            fprintf(stderr, "  [FAIL] %s:%d: expected \"%s\", got \"%s\"\n",  \
                    __FILE__, __LINE__,                                       \
                    _e ? _e : "(null)", _a ? _a : "(null)");                  \
            g_current_test_failed = 1;                                        \
            return;                                                           \
        }                                                                     \
    } while (0)

#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        g_tests_run++;                                                        \
        g_current_test_failed = 0;                                            \
        fn();                                                                 \
        if (g_current_test_failed) {                                          \
            g_tests_failed++;                                                 \
            fprintf(stderr, "[FAIL] %s\n", #fn);                              \
        } else {                                                              \
            printf("[PASS] %s\n", #fn);                                       \
        }                                                                     \
    } while (0)

#define TEST_SUMMARY()                                                        \
    do {                                                                      \
        printf("\nTotal: %d, Passed: %d, Failed: %d\n",                       \
               g_tests_run, g_tests_run - g_tests_failed, g_tests_failed);    \
        return g_tests_failed == 0 ? 0 : 1;                                   \
    } while (0)

#endif //SINGCLI_TEST_COMMON_H
