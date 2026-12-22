#include "path_util.h"
#include "test_common.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *xdg;
    char *home;
} SavedEnv;

static SavedEnv save_env(void) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    SavedEnv saved = {
        .xdg = xdg ? strdup(xdg) : nullptr,
        .home = home ? strdup(home) : nullptr,
    };
    return saved;
}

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

static void test_xdg_config_home_priority(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "/tmp/custom_xdg", 1);
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const int rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, 0);
    TEST_ASSERT_STR_EQ(out, "/tmp/custom_xdg/singcli/current.json");
}

static void test_fallback_to_home_when_xdg_unset(void) {
    SavedEnv saved = save_env();
    unsetenv("XDG_CONFIG_HOME");
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const int rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, 0);
    TEST_ASSERT_STR_EQ(out, "/tmp/fake_home/.config/singcli/current.json");
}

static void test_fallback_to_home_when_xdg_empty(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "", 1);
    setenv("HOME", "/tmp/fake_home", 1);

    char out[256];
    const int rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, 0);
    TEST_ASSERT_STR_EQ(out, "/tmp/fake_home/.config/singcli/current.json");
}

static void test_both_env_unset_fails(void) {
    SavedEnv saved = save_env();
    unsetenv("XDG_CONFIG_HOME");
    unsetenv("HOME");

    char out[256];
    const int rc = sing_box_path(out, sizeof(out));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc, 1);
}

static void test_buffer_overflow_and_exact_fit(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "/cfg", 1);
    // 预期结果: "/cfg/singcli/current.json" (长度 25, 含 '\0' 需要 26)
    const char *expected = "/cfg/singcli/current.json";
    const size_t exact_len = strlen(expected) + 1;

    char small_buf[16];
    const int rc_small = sing_box_path(small_buf, sizeof(small_buf));

    char off_by_one[25];
    const int rc_off = sing_box_path(off_by_one, sizeof(off_by_one));

    char exact_buf[26];
    const int rc_exact = sing_box_path(exact_buf, exact_len);

    restore_env(&saved);

    TEST_ASSERT_EQ(rc_small, 1);
    TEST_ASSERT_EQ(rc_off, 1);
    TEST_ASSERT_EQ(rc_exact, 0);
    TEST_ASSERT_STR_EQ(exact_buf, expected);
}

int main(void) {
    RUN_TEST(test_xdg_config_home_priority);
    RUN_TEST(test_fallback_to_home_when_xdg_unset);
    RUN_TEST(test_fallback_to_home_when_xdg_empty);
    RUN_TEST(test_both_env_unset_fails);
    RUN_TEST(test_buffer_overflow_and_exact_fit);
    TEST_SUMMARY();
}
