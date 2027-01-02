#ifndef SINGCLI_PATH_UTIL_H
#define SINGCLI_PATH_UTIL_H

#include <stdlib.h>

/**
 * @brief path_util 模块操作状态码。
 */
typedef enum {
    PATH_OK = 0,                    /**< 路径解析或文件操作成功 */
    PATH_ERR_NULL_POINTER = -1,     /**< 传入了非法的空指针 */
    PATH_ERR_INVALID_SIZE = -2,     /**< 输出缓冲区容量为 0 */
    PATH_ERR_ENV_NOT_SET = -3,      /**< 所需 XDG 环境变量与 HOME 均未设置或均为空 */
    PATH_ERR_BUFFER_TOO_SMALL = -4, /**< 输出缓冲区容量不足 */
    PATH_ERR_FORMAT = -5,           /**< snprintf 格式化失败 */
    PATH_ERR_INVALID_ARG = -6,      /**< 传入了非法的参数（如未知 PathType 或无效路径） */
    PATH_ERR_MKDIR = -7,            /**< 递归创建父目录失败 */
    PATH_ERR_CREATE_FILE = -8,      /**< 创建或打开目标文件失败 */
    PATH_ERR_RESOLVE = -9,          /**< 解析规范绝对路径失败（如路径不存在、权限不足或符号链接成环） */
} PathStatus;

/**
 * @brief singcli 管理的路径类型。
 */
typedef enum {
    PATH_CONFIG_SINGCLI = 0, /**< singcli 自身配置：.../singcli/singcli.json */
    PATH_CONFIG_ORIGIN = 1,  /**< 原始导入配置：.../singcli/origin.json */
    PATH_CONFIG_CURRENT = 2, /**< 运行时配置：.../singcli/current.json */
} PathType;

/**
 * @brief 按 XDG Base Directory 规范解析 singcli 各类文件或目录路径。
 *
 * 对于配置类路径（PATH_CONFIG_*），优先使用 $XDG_CONFIG_HOME/singcli/<filename>；
 * 若 XDG_CONFIG_HOME 未设置或为空字符串，则回退至 $HOME/.config/singcli/<filename>。
 * 仅拼接路径字符串，不检查或创建对应目录与文件；发生错误时会向 stderr 输出错误信息。
 *
 * @param type       需要解析的路径类型（PathType 枚举值）。
 * @param out        接收解析结果的输出缓冲区（建议大小为 PATH_MAX）。
 * @param max_length 输出缓冲区容量（字节数，含末尾 '\0'），必须大于 0。
 * @retval PATH_OK                   解析成功，结果已以 '\0' 结尾写入 out。
 * @retval PATH_ERR_NULL_POINTER     out 为 nullptr。
 * @retval PATH_ERR_INVALID_SIZE     max_length 为 0。
 * @retval PATH_ERR_INVALID_ARG      type 不是合法的 PathType 枚举值。
 * @retval PATH_ERR_ENV_NOT_SET      对应 XDG 环境变量与 HOME 均未设置或均为空字符串。
 * @retval PATH_ERR_BUFFER_TOO_SMALL 输出缓冲区容量不足（含 '\0' 所需空间超过 max_length）。
 * @retval PATH_ERR_FORMAT           snprintf 格式化失败。
 * @warning 返回 PATH_ERR_BUFFER_TOO_SMALL 时，out 中仅包含被截断的内容，不应作为有效路径使用。
 */
PathStatus singcli_path(PathType type, char *out, size_t max_length);

/**
 * @brief 确保指定路径对应的文件存在，必要时递归创建缺失的父目录。
 *
 * 按类似 `mkdir -p` 的方式递归创建 path 的父目录（权限 0755），随后以不截断方式创建目标文件（权限 0644）；
 * 若目标文件已存在，保持其原有内容不变并返回 PATH_OK；发生错误时会向 stderr 输出错误信息。
 *
 * @param path 目标文件路径（以 '\0' 结尾，不能为空字符串且不能以 '/' 结尾）。
 * @retval PATH_OK               文件已存在或创建成功。
 * @retval PATH_ERR_NULL_POINTER path 为 nullptr。
 * @retval PATH_ERR_INVALID_ARG  path 为空字符串或以 '/' 结尾（指向目录而非文件）。
 * @retval PATH_ERR_MKDIR        递归创建父目录失败（如权限不足或中间路径存在同名非目录文件）。
 * @retval PATH_ERR_CREATE_FILE  创建目标文件失败（如权限不足或目标路径已存在同名目录）。
 * @note 若在创建过程中中途失败，已创建的父目录不会自动回滚。
 */
PathStatus ensure_file_exists(const char *path);

/**
 * @brief 将指定路径解析为不含符号链接与相对段（. / ..）的规范绝对路径。
 *
 * 内部调用 POSIX realpath() 解析 path，并将结果以 '\0' 结尾写入调用方提供的缓冲区 out；
 * 发生错误时会向 stderr 输出错误信息。
 *
 * @param path       待解析的源路径（以 '\0' 结尾，必须已存在于文件系统中）。
 * @param out        接收规范绝对路径的输出缓冲区（建议大小为 PATH_MAX）。
 * @param max_length 输出缓冲区容量（字节数，含末尾 '\0'），必须大于 0。
 * @retval PATH_OK                   解析成功，规范绝对路径已写入 out。
 * @retval PATH_ERR_NULL_POINTER     path 或 out 为 nullptr。
 * @retval PATH_ERR_INVALID_SIZE     max_length 为 0。
 * @retval PATH_ERR_INVALID_ARG      path 为空字符串。
 * @retval PATH_ERR_RESOLVE          realpath() 解析失败（如文件不存在、权限不足或符号链接成环）。
 * @retval PATH_ERR_BUFFER_TOO_SMALL 输出缓冲区容量不足（含 '\0' 所需空间超过 max_length）。
 */
PathStatus resolve_real_path(const char *path, char *out, size_t max_length);

#endif //SINGCLI_PATH_UTIL_H
