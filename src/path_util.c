#include "path_util.h"
#include <stdio.h>

// typedef enum {
//     PATH_OK = 0,
//     PATH_ERR_NULL_POINTER = -1,
//     PATH_ERR_INVALID_SIZE = -2,
//     PATH_ERR_ENV_NOT_SET = -3,
//     PATH_ERR_BUFFER_TOO_SMALL = -4,
//     PATH_ERR_FORMAT = -5,
// } PathStatus;

/**
 * @brief 按 XDG 规范解析 sing-box 当前配置文件路径，并写入调用方提供的缓冲区 out。
 */
PathStatus sing_box_path(char *out, const size_t max_length) {
    if (out == nullptr) {
        fprintf(stderr, "Invalid argument: out is null.\n");
        return PATH_ERR_NULL_POINTER;
    }

    if (max_length == 0) {
        fprintf(stderr, "Invalid argument: max_length is 0.\n");
        return PATH_ERR_INVALID_SIZE;
    }

    // 优先遵循 XDG_CONFIG_HOME；未设置或为空字符串时回退到 $HOME/.config
    const char *base = getenv("XDG_CONFIG_HOME");
    const char *relative_path = "/singcli/current.json";

    if (base == nullptr || base[0] == '\0') {
        base = getenv("HOME");
        relative_path = "/.config/singcli/current.json";
    }

    // 两个环境变量均未设置或均为空时拒绝拼接，避免生成错误的根目录路径
    if (base == nullptr || base[0] == '\0') {
        fprintf(stderr, "environment variable XDG_CONFIG_HOME or HOME not set\n");
        return PATH_ERR_ENV_NOT_SET;
    }

    const int ret = snprintf(out, max_length, "%s%s", base, relative_path);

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