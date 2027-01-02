#include "filesystem/path_util.h"
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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
 * @brief 测试 singcli_path() 的非法参数校验。
 *
 * 验证 out 为 nullptr 返回 PATH_ERR_NULL_POINTER，max_length 为 0 返回 PATH_ERR_INVALID_SIZE，
 * 未知 PathType 枚举返回 PATH_ERR_INVALID_ARG。
 */
static void test_invalid_args(void) {
    char out[256];
    TEST_ASSERT_EQ(singcli_path(PATH_CONFIG_CURRENT, nullptr, sizeof(out)), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(singcli_path(PATH_CONFIG_CURRENT, out, 0), PATH_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(singcli_path(PATH_CONFIG_CURRENT, nullptr, 0), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(singcli_path((PathType) 99, out, sizeof(out)), PATH_ERR_INVALID_ARG);
}

/**
 * @brief 测试 XDG_CONFIG_HOME 优先级与三种配置路径类型。
 *
 * 当 XDG_CONFIG_HOME 与 HOME 同时存在时，应分别拼接 singcli.json、origin.json 与 current.json。
 */
static void test_xdg_config_home_priority(void) {
    SavedEnv saved = save_env();
    setenv("XDG_CONFIG_HOME", "/tmp/custom_xdg", 1);
    setenv("HOME", "/tmp/fake_home", 1);

    char out_singcli[256];
    char out_origin[256];
    char out_current[256];

    const PathStatus rc_singcli = singcli_path(PATH_CONFIG_SINGCLI, out_singcli, sizeof(out_singcli));
    const PathStatus rc_origin = singcli_path(PATH_CONFIG_ORIGIN, out_origin, sizeof(out_origin));
    const PathStatus rc_current = singcli_path(PATH_CONFIG_CURRENT, out_current, sizeof(out_current));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc_singcli, PATH_OK);
    TEST_ASSERT_STR_EQ(out_singcli, "/tmp/custom_xdg/singcli/singcli.json");
    TEST_ASSERT_EQ(rc_origin, PATH_OK);
    TEST_ASSERT_STR_EQ(out_origin, "/tmp/custom_xdg/singcli/origin.json");
    TEST_ASSERT_EQ(rc_current, PATH_OK);
    TEST_ASSERT_STR_EQ(out_current, "/tmp/custom_xdg/singcli/current.json");
}

/**
 * @brief 测试 XDG_CONFIG_HOME 未设置时的回退逻辑。
 *
 * 三种配置类型均应自动回退至 $HOME/.config/singcli/<filename>。
 */
static void test_fallback_to_home_when_xdg_unset(void) {
    SavedEnv saved = save_env();
    unsetenv("XDG_CONFIG_HOME");
    setenv("HOME", "/tmp/fake_home", 1);

    char out_singcli[256];
    char out_origin[256];
    char out_current[256];

    const PathStatus rc_singcli = singcli_path(PATH_CONFIG_SINGCLI, out_singcli, sizeof(out_singcli));
    const PathStatus rc_origin = singcli_path(PATH_CONFIG_ORIGIN, out_origin, sizeof(out_origin));
    const PathStatus rc_current = singcli_path(PATH_CONFIG_CURRENT, out_current, sizeof(out_current));
    restore_env(&saved);

    TEST_ASSERT_EQ(rc_singcli, PATH_OK);
    TEST_ASSERT_STR_EQ(out_singcli, "/tmp/fake_home/.config/singcli/singcli.json");
    TEST_ASSERT_EQ(rc_origin, PATH_OK);
    TEST_ASSERT_STR_EQ(out_origin, "/tmp/fake_home/.config/singcli/origin.json");
    TEST_ASSERT_EQ(rc_current, PATH_OK);
    TEST_ASSERT_STR_EQ(out_current, "/tmp/fake_home/.config/singcli/current.json");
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
    const PathStatus rc = singcli_path(PATH_CONFIG_CURRENT, out, sizeof(out));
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
    const PathStatus rc_unset = singcli_path(PATH_CONFIG_CURRENT, out, sizeof(out));

    setenv("XDG_CONFIG_HOME", "", 1);
    setenv("HOME", "", 1);
    const PathStatus rc_empty = singcli_path(PATH_CONFIG_CURRENT, out, sizeof(out));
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
    const PathStatus rc_small = singcli_path(PATH_CONFIG_CURRENT, small_buf, sizeof(small_buf));

    char off_by_one[25];
    const PathStatus rc_off = singcli_path(PATH_CONFIG_CURRENT, off_by_one, sizeof(off_by_one));

    char exact_buf[26];
    const PathStatus rc_exact = singcli_path(PATH_CONFIG_CURRENT, exact_buf, exact_len);

    restore_env(&saved);

    TEST_ASSERT_EQ(rc_small, PATH_ERR_BUFFER_TOO_SMALL);
    TEST_ASSERT_EQ(rc_off, PATH_ERR_BUFFER_TOO_SMALL);
    TEST_ASSERT_EQ(rc_exact, PATH_OK);
    TEST_ASSERT_STR_EQ(exact_buf, expected);
}

/**
 * @brief 测试 ensure_file_exists() 的递归建目录、文件创建、幂等保护与错误处理。
 *
 * 验证非法参数、多级缺失父目录自动创建、已存在文件不破坏原内容、
 * 目标为已存在目录（PATH_ERR_CREATE_FILE）以及中间路径为普通文件（PATH_ERR_MKDIR）。
 */
static void test_ensure_file_exists(void) {
    // 1. 非法参数校验
    TEST_ASSERT_EQ(ensure_file_exists(nullptr), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(ensure_file_exists(""), PATH_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(ensure_file_exists("/tmp/singcli_trailing_slash/"), PATH_ERR_INVALID_ARG);

    // 2. 创建独立临时根目录，验证多级不存在父目录与目标文件自动创建
    char root_dir[] = "/tmp/singcli_path_test_XXXXXX";
    TEST_ASSERT(mkdtemp(root_dir) != nullptr);

    char dir_a[256];
    char dir_b[256];
    char target_file[256];
    char conflict_file[256];
    snprintf(dir_a, sizeof(dir_a), "%s/a", root_dir);
    snprintf(dir_b, sizeof(dir_b), "%s/a/b", root_dir);
    snprintf(target_file, sizeof(target_file), "%s/a/b/current.json", root_dir);
    snprintf(conflict_file, sizeof(conflict_file), "%s/a/b/current.json/sub.json", root_dir);

    TEST_ASSERT_EQ(ensure_file_exists(target_file), PATH_OK);

    struct stat st = {0};
    TEST_ASSERT_EQ(stat(target_file, &st), 0);
    TEST_ASSERT(S_ISREG(st.st_mode));

    // 3. 写入内容后再次调用 ensure_file_exists()，不应截断或破坏原文件内容
    const char *sample = "{\"keep\":true}";
    FILE *fp = fopen(target_file, "wb");
    TEST_ASSERT(fp != nullptr);
    TEST_ASSERT_EQ(fwrite(sample, 1, strlen(sample), fp), strlen(sample));
    fclose(fp);

    TEST_ASSERT_EQ(ensure_file_exists(target_file), PATH_OK);

    char read_buf[64] = {0};
    fp = fopen(target_file, "rb");
    TEST_ASSERT(fp != nullptr);
    const size_t nread = fread(read_buf, 1, sizeof(read_buf) - 1, fp);
    fclose(fp);
    read_buf[nread] = '\0';
    TEST_ASSERT_STR_EQ(read_buf, sample);

    // 4. 目标路径已存在同名目录时应返回 PATH_ERR_CREATE_FILE
    TEST_ASSERT_EQ(ensure_file_exists(dir_b), PATH_ERR_CREATE_FILE);

    // 5. 中间父路径为普通文件时应返回 PATH_ERR_MKDIR
    TEST_ASSERT_EQ(ensure_file_exists(conflict_file), PATH_ERR_MKDIR);

    // 清理测试目录
    unlink(target_file);
    rmdir(dir_b);
    rmdir(dir_a);
    rmdir(root_dir);
}

/**
 * @brief 测试 resolve_real_path() 的相对段规范化、符号链接解析、边界与错误处理。
 *
 * 验证空指针、零长度、空字符串、不存在路径、含 ".." 的路径、符号链接解析及缓冲区容量边界。
 */
static void test_resolve_real_path(void) {
    char out[256];
    TEST_ASSERT_EQ(resolve_real_path(nullptr, out, sizeof(out)), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(resolve_real_path("/tmp", nullptr, sizeof(out)), PATH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(resolve_real_path("/tmp", out, 0), PATH_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(resolve_real_path("", out, sizeof(out)), PATH_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(resolve_real_path("/tmp/definitely_not_existing_singcli_realpath.json", out, sizeof(out)),
                   PATH_ERR_RESOLVE);

    // 创建临时目录、目标文件、子目录与符号链接
    char root_dir[] = "/tmp/singcli_realpath_test_XXXXXX";
    TEST_ASSERT(mkdtemp(root_dir) != nullptr);

    char sub_dir[256];
    char target_file[256];
    char link_file[256];
    char dotdot_path[256];
    snprintf(sub_dir, sizeof(sub_dir), "%s/sub", root_dir);
    snprintf(target_file, sizeof(target_file), "%s/target.json", root_dir);
    snprintf(link_file, sizeof(link_file), "%s/link.json", root_dir);
    snprintf(dotdot_path, sizeof(dotdot_path), "%s/sub/../target.json", root_dir);

    TEST_ASSERT_EQ(mkdir(sub_dir, 0755), 0);
    TEST_ASSERT_EQ(ensure_file_exists(target_file), PATH_OK);
    TEST_ASSERT_EQ(symlink(target_file, link_file), 0);

    // 先取目标文件自身规范路径作为基准（兼容 /tmp 为符号链接的平台）
    char canonical[256];
    TEST_ASSERT_EQ(resolve_real_path(target_file, canonical, sizeof(canonical)), PATH_OK);

    // 含 ".." 的路径应规范化为 canonical
    char from_dotdot[256];
    TEST_ASSERT_EQ(resolve_real_path(dotdot_path, from_dotdot, sizeof(from_dotdot)), PATH_OK);
    TEST_ASSERT_STR_EQ(from_dotdot, canonical);

    // 符号链接应解析为实际目标 canonical
    char from_link[256];
    TEST_ASSERT_EQ(resolve_real_path(link_file, from_link, sizeof(from_link)), PATH_OK);
    TEST_ASSERT_STR_EQ(from_link, canonical);

    // 缓冲区容量边界：差 1 字节失败，刚好容纳成功
    const size_t canonical_len = strlen(canonical);
    TEST_ASSERT_EQ(resolve_real_path(target_file, out, canonical_len), PATH_ERR_BUFFER_TOO_SMALL);
    TEST_ASSERT_EQ(resolve_real_path(target_file, out, canonical_len + 1), PATH_OK);
    TEST_ASSERT_STR_EQ(out, canonical);

    // 清理临时目录
    unlink(link_file);
    unlink(target_file);
    rmdir(sub_dir);
    rmdir(root_dir);
}

int main(void) {
    RUN_TEST(test_invalid_args);
    RUN_TEST(test_xdg_config_home_priority);
    RUN_TEST(test_fallback_to_home_when_xdg_unset);
    RUN_TEST(test_fallback_to_home_when_xdg_empty);
    RUN_TEST(test_both_env_unset_or_empty_fails);
    RUN_TEST(test_buffer_overflow_and_exact_fit);
    RUN_TEST(test_ensure_file_exists);
    RUN_TEST(test_resolve_real_path);
    TEST_SUMMARY();
}
