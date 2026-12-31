#ifndef SINGCLI_FILE_UTIL_H
#define SINGCLI_FILE_UTIL_H

#include "mem.h"

/**
 * @brief file_util 模块操作状态码。
 */
typedef enum {
    FILE_OK = 0,               /**< 文件写入成功 */
    FILE_ERR_NULL_POINTER = -1,/**< path 或 buf 为 nullptr */
    FILE_ERR_INVALID_ARG = -2, /**< path 为空、目标不是普通文件，或 buf 状态非法（size > 0 但 data 为 nullptr） */
    FILE_ERR_NOT_FOUND = -3,   /**< 目标文件路径不存在 */
    FILE_ERR_OPEN = -4,        /**< 打开目标文件失败（如权限不足） */
    FILE_ERR_WRITE = -5,       /**< 写入数据或刷新关闭文件失败 */
} FileStatus;

/**
 * @brief 将缓冲区内容覆盖写入已存在的目标文件。
 *
 * 写入前会先检查目标路径是否存在且为普通文件（不会自动创建文件或父目录）；
 * 随后以二进制覆盖模式（"wb"）写入 buf 中的全部字节。
 * 若 buf->size == 0，会清空目标文件内容并返回 FILE_OK；发生错误时会向 stderr 输出错误信息。
 *
 * @param path 目标文件路径（以 '\0' 结尾，必须已存在且为普通文件）。
 * @param buf  待写入的源缓冲区（只读）。
 * @retval FILE_OK               覆盖写入成功（含 buf->size == 0 清空文件）。
 * @retval FILE_ERR_NULL_POINTER path 或 buf 为 nullptr。
 * @retval FILE_ERR_INVALID_ARG  path 为空字符串、目标不是普通文件，或 buf->size > 0 但 buf->data 为 nullptr。
 * @retval FILE_ERR_NOT_FOUND    目标文件路径不存在。
 * @retval FILE_ERR_OPEN         打开目标文件失败。
 * @retval FILE_ERR_WRITE        写入数据或关闭刷新文件失败。
 */
FileStatus overwrite_file(const char *path, const Buffer *buf);

/**
 * @brief 将缓冲区内容追加写入已存在的目标文件末尾。
 *
 * 写入前会先检查目标路径是否存在且为普通文件（不会自动创建文件或父目录）；
 * 随后以二进制追加模式（"ab"）将 buf 中的字节写入文件末尾。
 * 若 buf->size == 0，不写入任何字节并直接返回 FILE_OK；发生错误时会向 stderr 输出错误信息。
 *
 * @param path 目标文件路径（以 '\0' 结尾，必须已存在且为普通文件）。
 * @param buf  待写入的源缓冲区（只读）。
 * @retval FILE_OK               追加写入成功（含 buf->size == 0 空写入）。
 * @retval FILE_ERR_NULL_POINTER path 或 buf 为 nullptr。
 * @retval FILE_ERR_INVALID_ARG  path 为空字符串、目标不是普通文件，或 buf->size > 0 但 buf->data 为 nullptr。
 * @retval FILE_ERR_NOT_FOUND    目标文件路径不存在。
 * @retval FILE_ERR_OPEN         打开目标文件失败。
 * @retval FILE_ERR_WRITE        写入数据或关闭刷新文件失败。
 */
FileStatus append_file(const char *path, const Buffer *buf);

#endif //SINGCLI_FILE_UTIL_H
