#include "path_util.h"
#include <stdio.h>

/**
 * @brief 内部路径映射描述，用于按 PathType 决定对应的 XDG 环境变量、HOME 回退子目录与文件名。
 */
typedef struct {
    const char *xdg_env;           /**< 优先读取的 XDG 环境变量名（如 XDG_CONFIG_HOME） */
    const char *home_fallback_dir; /**< XDG 环境变量缺失时在 $HOME 下的回退子目录（如 /.config） */
    const char *filename;          /**< singcli 子目录下的目标文件名 */
} PathSpec;

/**
 * @brief 辅助函数：将 PathType 映射为对应的 XDG 路径描述。
 *
 * @param type 目标路径类型。
 * @param spec 接收映射结果的输出结构体指针。
 * @return 合法枚举返回 true，未知枚举返回 false。
 */
static bool resolve_path_spec(const PathType type, PathSpec *spec) {
    switch (type) {
        case PATH_CONFIG_SINGCLI:
            *spec = (PathSpec) {
                .xdg_env = "XDG_CONFIG_HOME",
                .home_fallback_dir = "/.config",
                .filename = "singcli.json",
            };
            return true;
        case PATH_CONFIG_ORIGIN:
            *spec = (PathSpec) {
                .xdg_env = "XDG_CONFIG_HOME",
                .home_fallback_dir = "/.config",
                .filename = "origin.json",
            };
            return true;
        case PATH_CONFIG_CURRENT:
            *spec = (PathSpec) {
                .xdg_env = "XDG_CONFIG_HOME",
                .home_fallback_dir = "/.config",
                .filename = "current.json",
            };
            return true;
        default:
            return false;
    }
}

PathStatus singcli_path(const PathType type, char *out, const size_t max_length) {
    if (out == nullptr) {
        fprintf(stderr, "Invalid argument: out is null.\n");
        return PATH_ERR_NULL_POINTER;
    }

    if (max_length == 0) {
        fprintf(stderr, "Invalid argument: max_length is 0.\n");
        return PATH_ERR_INVALID_SIZE;
    }

    PathSpec spec = {0};
    if (!resolve_path_spec(type, &spec)) {
        fprintf(stderr, "Invalid argument: unknown path type.\n");
        return PATH_ERR_INVALID_ARG;
    }

    // 优先使用对应的 XDG 环境变量；未设置或为空字符串时回退到 $HOME 下的标准目录
    const char *base = getenv(spec.xdg_env);
    const char *fallback_prefix = "";

    if (base == nullptr || base[0] == '\0') {
        base = getenv("HOME");
        fallback_prefix = spec.home_fallback_dir;
    }

    // 对应 XDG 环境变量与 HOME 均未设置或均为空时拒绝拼接，避免生成错误的根目录路径
    if (base == nullptr || base[0] == '\0') {
        fprintf(stderr, "environment variable %s or HOME not set\n", spec.xdg_env);
        return PATH_ERR_ENV_NOT_SET;
    }

    const int ret = snprintf(out, max_length, "%s%s/singcli/%s", base, fallback_prefix, spec.filename);

    // 先判断负值再转为 size_t 比较，避免有符号与无符号比较告警及负数绕回
    if (ret < 0) {
        fprintf(stderr, "snprintf error.\n");
        return PATH_ERR_FORMAT;
    }

    // snprintf 返回不含 '\0' 的目标长度，等于 max_length 时也会发生截断
    if ((size_t) ret >= max_length) {
        fprintf(stderr, "buffer overflow.\n");
        return PATH_ERR_BUFFER_TOO_SMALL;
    }

    return PATH_OK;
}
