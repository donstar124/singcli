#ifndef SINGCLI_TEST_COMMON_H
#define SINGCLI_TEST_COMMON_H

#include <stdio.h>
#include <string.h>

// 测试运行统计与当前用例失败标记（每个测试可执行文件独立持有）
static int g_tests_run = 0;
static int g_tests_failed = 0;
static int g_current_test_failed = 0;

/**
 * @brief 通用布尔断言：验证条件 cond 为真。
 *
 * 失败时向 stderr 打印文件、行号与条件表达式，标记当前用例失败并立即 return 结束当前测试函数。
 *
 * @param cond 待验证的布尔表达式。
 */
#define TEST_ASSERT(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_current_test_failed = 1;                                        \
            return;                                                           \
        }                                                                     \
    } while (0)

/**
 * @brief 相等性断言：使用 C23 auto 求值一次并验证 actual == expected。
 *
 * 适用于整数、枚举、字符、指针等支持 != 比较的标量类型；失败时标记当前用例失败并立即 return。
 *
 * @param actual   实际值表达式。
 * @param expected 期望值表达式。
 */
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

/**
 * @brief C 字符串相等断言：验证 actual 与 expected 均非空且内容完全一致（strcmp == 0）。
 *
 * 失败时打印期望字符串与实际字符串（空指针显示为 "(null)"），标记失败并立即 return。
 *
 * @param actual   实际字符串指针。
 * @param expected 期望字符串指针。
 */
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

/**
 * @brief 执行单个测试函数 fn，统计运行/失败次数，并输出 [PASS] 或 [FAIL] 状态行。
 *
 * @param fn 无参无返回值的测试函数名（void fn(void)）。
 */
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

/**
 * @brief 打印全部测试用例的汇总结果（总数、通过数、失败数），并从 main() 返回进程退出码（0 全通过，1 有失败）。
 */
#define TEST_SUMMARY()                                                        \
    do {                                                                      \
        printf("\nTotal: %d, Passed: %d, Failed: %d\n",                       \
               g_tests_run, g_tests_run - g_tests_failed, g_tests_failed);    \
        return g_tests_failed == 0 ? 0 : 1;                                   \
    } while (0)

#endif //SINGCLI_TEST_COMMON_H
