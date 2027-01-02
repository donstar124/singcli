#include "filesystem/file_util.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/**
 * @brief 辅助函数：校验目标路径是否已存在且为普通文件。
 *
 * @param path 待校验的文件路径。
 * @retval FILE_OK               路径存在且为普通文件。
 * @retval FILE_ERR_NULL_POINTER path 为 nullptr。
 * @retval FILE_ERR_INVALID_ARG  path 为空字符串，或目标不是普通文件（如目录）。
 * @retval FILE_ERR_NOT_FOUND    目标路径不存在。
 * @retval FILE_ERR_OPEN         查询文件元信息失败（如权限不足）。
 */
static FileStatus validate_existing_regular_file(const char *path) {
    if (path == nullptr) {
        fprintf(stderr, "Invalid argument: path is null.\n");
        return FILE_ERR_NULL_POINTER;
    }

    if (path[0] == '\0') {
        fprintf(stderr, "Invalid argument: path is empty.\n");
        return FILE_ERR_INVALID_ARG;
    }

    struct stat st = {0};
    if (stat(path, &st) != 0) {
        if (errno == ENOENT || errno == ENOTDIR) {
            fprintf(stderr, "File not found: %s\n", path);
            return FILE_ERR_NOT_FOUND;
        }
        fprintf(stderr, "Failed to stat file %s: %s\n", path, strerror(errno));
        return FILE_ERR_OPEN;
    }

    // 仅允许写入普通文件，拦截目录或特殊设备路径
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "Path is not a regular file: %s\n", path);
        return FILE_ERR_INVALID_ARG;
    }

    return FILE_OK;
}

/**
 * @brief 辅助函数：按指定 fopen 模式（如 "wb" / "ab"）将 buf 写入已存在的普通文件。
 *
 * @param path 目标文件路径。
 * @param buf  待写入的源缓冲区。
 * @param mode fopen 打开模式字符串。
 * @return 操作状态码 FileStatus。
 */
static FileStatus write_buffer_with_mode(const char *path, const Buffer *buf, const char *mode) {
    if (path == nullptr || buf == nullptr) {
        fprintf(stderr, "Invalid argument: path or buf is null.\n");
        return FILE_ERR_NULL_POINTER;
    }

    if (buf->size > 0 && buf->data == nullptr) {
        fprintf(stderr, "Invalid argument: buffer has non-zero size with null data.\n");
        return FILE_ERR_INVALID_ARG;
    }

    const FileStatus path_status = validate_existing_regular_file(path);
    if (path_status != FILE_OK) {
        return path_status;
    }

    FILE *fp = fopen(path, mode);
    if (fp == nullptr) {
        fprintf(stderr, "Failed to open file %s: %s\n", path, strerror(errno));
        return FILE_ERR_OPEN;
    }

    // buf->size == 0 时跳过 fwrite："wb" 模式下会清空文件，"ab" 模式下为空操作
    if (buf->size > 0) {
        if (fwrite(buf->data, 1, buf->size, fp) != buf->size) {
            fprintf(stderr, "Failed to write file %s: %s\n", path, strerror(errno));
            fclose(fp);
            return FILE_ERR_WRITE;
        }
    }

    // 检查 fclose 返回值，捕获底层缓冲区刷盘失败（如磁盘空间不足）
    if (fclose(fp) != 0) {
        fprintf(stderr, "Failed to close file %s: %s\n", path, strerror(errno));
        return FILE_ERR_WRITE;
    }

    return FILE_OK;
}

FileStatus overwrite_file(const char *path, const Buffer *buf) {
    return write_buffer_with_mode(path, buf, "wb");
}

FileStatus append_file(const char *path, const Buffer *buf) {
    return write_buffer_with_mode(path, buf, "ab");
}
