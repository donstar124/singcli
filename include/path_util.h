#ifndef SINGCLI_PATH_UTIL_H
#define SINGCLI_PATH_UTIL_H

#include <stdlib.h>

/**
 * @brief path_util 模块操作状态码。
 */
typedef enum {
    PATH_OK = 0,                    /**< 路径解析成功 */
    PATH_ERR_NULL_POINTER = -1,     /**< 输出缓冲区指针为 nullptr */
    PATH_ERR_INVALID_SIZE = -2,     /**< 输出缓冲区容量为 0 */
    PATH_ERR_ENV_NOT_SET = -3,      /**< XDG_CONFIG_HOME 与 HOME 均未设置或均为空 */
    PATH_ERR_BUFFER_TOO_SMALL = -4, /**< 输出缓冲区容量不足 */
    PATH_ERR_FORMAT = -5,           /**< snprintf 格式化失败 */
} PathStatus;

/**
 * @brief 解析 sing-box 当前配置文件路径（遵循 XDG Base Directory 规范）。
 *
 * 优先使用 $XDG_CONFIG_HOME/singcli/current.json；
 * 若 XDG_CONFIG_HOME 未设置或为空字符串，则回退至 $HOME/.config/singcli/current.json。
 * 仅拼接路径字符串，不检查或创建对应目录与文件；发生错误时会向 stderr 输出错误信息。
 *
 * @param out        接收解析结果的输出缓冲区（建议大小为 PATH_MAX）。
 * @param max_length 输出缓冲区容量（字节数，含末尾 '\0'），必须大于 0。
 * @retval PATH_OK                   解析成功，结果已以 '\0' 结尾写入 out。
 * @retval PATH_ERR_NULL_POINTER     out 为 nullptr。
 * @retval PATH_ERR_INVALID_SIZE     max_length 为 0。
 * @retval PATH_ERR_ENV_NOT_SET      XDG_CONFIG_HOME 与 HOME 均未设置或均为空字符串。
 * @retval PATH_ERR_BUFFER_TOO_SMALL 输出缓冲区容量不足（含 '\0' 所需空间超过 max_length）。
 * @retval PATH_ERR_FORMAT           snprintf 格式化失败。
 * @warning 返回 PATH_ERR_BUFFER_TOO_SMALL 时，out 中仅包含被截断的内容，不应作为有效路径使用。
 */
PathStatus sing_box_path(char *out, size_t max_length);

#endif //SINGCLI_PATH_UTIL_H
