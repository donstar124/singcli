#include "path_util.h"
#include "test_common.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *xdg;
    char *home;
} SavedEnv;

/**
 * @brief 保存当前进程中的 XDG_CONFIG_HOME 与 HOME 环境变量，供用例结束后恢复。
 *
 * @return 保存的环境变量副本结构体。
 */
static SavedEnv save_env(void) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    SavedEnv saved = {
        .xdg = xdg ? strdup(xdg) : nullptr,
        .home = home ? strdup(home) : nullptr,
    };
    return saved;
}

/**
 * @brief 将环境变量恢复至测试前状态，并释放保存的副本内存。
 *
 * @param saved 待恢复并释放的环境变量结构体指针。
 */
static void restore_env(SavedEnv *saved) {
    if (saved->xdg != nullptr) {
        setenv("XDG_CONFIG_HOME", saved->xdg, 1);
        free(saved->xdg);
        saved->xdg = nullptr;
    } else {
        unsetenv("XDG_CONFIG_HOME");
    }

    if (saved->home != nullptr) {
        setenv("HOME", saved->home, 1);
        free(saved->home);
        saved->home = nullptr;
    } else {
        unsetenv("HOME");
    }
}

/**
 * @brief 测试 sing_box_path() 的非法参数校验。
 *
 * 验证 out 为 nullptr 返回 PATH_ERR_NULL_POINTER，max_length 为 0 返回 PATH_ERR_INVALID_SIZE。
 */
static void test_invalid_args(void) {
    char out[256];
    TEST_ASSERT_EQ(sing_box_path(nullptr, sizeof(out)), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(sing_box_path(out, 0), PATH_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(sing_box_path(nullptr, 0), PATH_ERR_NULL_POINTER);
}

/**
 * @brief 测试 XDG_CONFIG_HOME 优先级。
 *
 * 当 XDG_CONFIG_HOME 与 HOME 同时存在时，应优先拼接 $XDG_CONFIG_HOME/singcli/current.json。
 */
static void test_xdg_config_home_priority(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "/tmp/custom_xdg", 1);
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const PathStatus rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, PATH_OK);
    TEST_ASSERT_STR_EQ(out, "/tmp/custom_xdg/singcli/current.json");
}

/**
 * @brief 测试 XDG_CONFIG_HOME 未设置时的回退逻辑。
 *
 * 应自动回退至 $HOME/.config/singcli/current.json。
 */
static void test_fallback_to_home_when_xdg_unset(void) {
    SavedEnv saved = save_env();
    unsetenv("XDG_CONFIG_HOME");
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const PathStatus rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, PATH_OK);
    TEST_ASSERT_STR_EQ(out, "/tmp/fake_home/.config/singcli/current.json");
}

/**
 * @brief 测试 XDG_CONFIG_HOME 为空字符串时的回退逻辑。
 *
 * 空字符串应视同未设置，回退至 $HOME/.config/singcli/current.json。
 */
static void test_fallback_to_home_when_xdg_empty(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "", 1);
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const PathStatus rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, PATH_OK);
    TEST_ASSERT_STR_EQ(out, "/tmp/fake_home/.config/singcli/current.json");
}

/**
 * @brief 测试环境变量缺失或全为空时的错误处理。
 *
 * XDG_CONFIG_HOME 与 HOME 均未设置或均为空字符串时，应返回 PATH_ERR_ENV_NOT_SET。
 */
static void test_both_env_unset_or_empty_fails(void) {
    SavedEnv saved = save_env();
    unsetenv("XDG_CONFIG_HOME");
    unsetenv("HOME");

    char out[256];
    const PathStatus rc_unset = sing_box_path(out, sizeof(out));

    setenv("XDG_CONFIG_HOME", "", 1);
    setenv("HOME", "", 1);
    const PathStatus rc_empty = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc_unset, PATH_ERR_ENV_NOT_SET);
    TEST_ASSERT_EQ(rc_empty, PATH_ERR_ENV_NOT_SET);
}

/**
 * @brief 测试输出缓冲区容量边界。
 *
 * 验证缓冲区过小、恰好差 1 字节（缺 '\0' 空间）时返回 PATH_ERR_BUFFER_TOO_SMALL，刚好容纳时返回 PATH_OK。
 */
static void test_buffer_overflow_and_exact_fit(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "/cfg", 1);
    // 预期结果: "/cfg/singcli/current.json" (长度 25, 含 '\0' 需要 26)
    const char *expected = "/cfg/singcli/current.json";
    const size_t exact_len = strlen(expected) + 1;

    char small_buf[16];
    const PathStatus rc_small = sing_box_path(small_buf, sizeof(small_buf));

    char off_by_one[25];
    const PathStatus rc_off = sing_box_path(off_by_one, sizeof(off_by_one));

    char exact_buf[26];
    const PathStatus rc_exact = sing_box_path(exact_buf, exact_len);

    restore_env(&saved);

    TEST_ASSERT_EQ(rc_small, PATH_ERR_BUFFER_TOO_SMALL);
    TEST_ASSERT_EQ(rc_off, PATH_ERR_BUFFER_TOO_SMALL);
    TEST_ASSERT_EQ(rc_exact, PATH_OK);
    TEST_ASSERT_STR_EQ(exact_buf, expected);
}

int main(void) {
    RUN_TEST(test_invalid_args);
    RUN_TEST(test_xdg_config_home_priority);
    RUN_TEST(test_fallback_to_home_when_xdg_unset);
    RUN_TEST(test_fallback_to_home_when_xdg_empty);
    RUN_TEST(test_both_env_unset_or_empty_fails);
    RUN_TEST(test_buffer_overflow_and_exact_fit);
    TEST_SUMMARY();
}
