#ifndef SINGCLI_PATH_UTIL_H
#define SINGCLI_PATH_UTIL_H

#include <stdlib.h>

typedef enum {
    PATH_OK = 0,
    PATH_ERR_NULL_POINTER = -1,
    PATH_ERR_INVALID_SIZE = -2,
    PATH_ERR_ENV_NOT_SET = -3,
    PATH_ERR_BUFFER_TOO_SMALL = -4,
    PATH_ERR_FORMAT = -5,
} PathStatus;

/*
 * 解析 sing-box 当前配置文件路径（遵循 XDG Base Directory 规范）
 *
 * 参数:
 *   out        - 接收解析结果的输出缓冲区
 *   max_length - 输出缓冲区容量（字节数，含末尾 '\0'）
 *
 * 行为:
 *   - 优先使用 $XDG_CONFIG_HOME/singcli/current.json。
 *   - 若 XDG_CONFIG_HOME 未设置或为空字符串，则回退至 $HOME/.config/singcli/current.json。
 *   - 仅拼接并返回路径字符串，不检查或创建对应目录与文件。
 *   - 发生错误时会向 stderr 输出错误信息。
 *
 * 调用规则:
 *   - out 不得为 nullptr，max_length 必须大于 0（建议传入 PATH_MAX 大小的缓冲区）。
 *   - 返回 PATH_ERR_BUFFER_TOO_SMALL 时，out 中仅包含被截断的内容，不应作为有效路径使用。
 *
 * 返回值:
 *   PATH_OK                   - 解析成功，结果已以 '\0' 结尾写入 out
 *   PATH_ERR_NULL_POINTER     - out 为 nullptr
 *   PATH_ERR_INVALID_SIZE     - max_length 为 0
 *   PATH_ERR_ENV_NOT_SET      - XDG_CONFIG_HOME 与 HOME 均未设置或均为空字符串
 *   PATH_ERR_BUFFER_TOO_SMALL - 输出缓冲区容量不足（含 '\0' 所需空间超过 max_length）
 *   PATH_ERR_FORMAT           - snprintf 格式化失败
 */
PathStatus sing_box_path(char *out, size_t max_length);

#endif //SINGCLI_PATH_UTIL_H