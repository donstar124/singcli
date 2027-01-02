#include "filesystem/path_util.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

/**
 * @brief 辅助函数：检查单个目录路径是否存在，不存在则按 0755 权限创建。
 *
 * @param dir 目标目录路径。
 * @retval PATH_OK        目录已存在或创建成功。
 * @retval PATH_ERR_MKDIR 创建失败，或路径已存在但并非目录。
 */
static PathStatus ensure_single_dir(const char *dir) {
    if (mkdir(dir, 0755) == 0) {
        return PATH_OK;
    }

    if (errno == EEXIST) {
        // 路径已存在时必须确认它是目录，拦截中间路径为普通文件的情况
        struct stat st = {0};
        if (stat(dir, &st) == 0 && S_ISDIR(st.st_mode)) {
            return PATH_OK;
        }
        fprintf(stderr, "Path exists and is not a directory: %s\n", dir);
        return PATH_ERR_MKDIR;
    }

    fprintf(stderr, "Failed to create directory %s: %s\n", dir, strerror(errno));
    return PATH_ERR_MKDIR;
}

/**
 * @brief 辅助函数：按 mkdir -p 语义递归创建文件路径 path 的所有缺失父目录。
 *
 * @param path 目标文件路径。
 * @retval PATH_OK        所有父目录已存在或创建成功。
 * @retval PATH_ERR_MKDIR 分配副本失败或创建某级父目录失败。
 */
static PathStatus ensure_parent_dirs(const char *path) {
    char *copy = strdup(path);
    if (copy == nullptr) {
        fprintf(stderr, "Out of memory while duplicating path.\n");
        return PATH_ERR_MKDIR;
    }

    char *last_slash = strrchr(copy, '/');
    // 无父目录（当前目录相对路径）或父目录为根目录 "/" 时无需建目录
    if (last_slash == nullptr || last_slash == copy) {
        free(copy);
        return PATH_OK;
    }

    // 截断掉文件名部分，仅保留父目录路径
    *last_slash = '\0';

    // 逐级切分并确保每一层目录存在（跳过开头的 '/' 避免对根路径调用 mkdir）
    for (char *p = copy + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            if (ensure_single_dir(copy) != PATH_OK) {
                free(copy);
                return PATH_ERR_MKDIR;
            }
            *p = '/';
        }
    }

    const PathStatus status = ensure_single_dir(copy);
    free(copy);
    return status;
}

PathStatus ensure_file_exists(const char *path) {
    if (path == nullptr) {
        fprintf(stderr, "Invalid argument: path is null.\n");
        return PATH_ERR_NULL_POINTER;
    }

    const size_t len = strlen(path);
    if (len == 0 || path[len - 1] == '/') {
        fprintf(stderr, "Invalid argument: path is empty or ends with '/'.\n");
        return PATH_ERR_INVALID_ARG;
    }

    const PathStatus dir_status = ensure_parent_dirs(path);
    if (dir_status != PATH_OK) {
        return dir_status;
    }

    // 不带 O_TRUNC：文件不存在时按 0644 创建，已存在时保留原内容不做截断
    const int fd = open(path, O_WRONLY | O_CREAT, 0644);
    if (fd < 0) {
        fprintf(stderr, "Failed to create file %s: %s\n", path, strerror(errno));
        return PATH_ERR_CREATE_FILE;
    }

    close(fd);
    return PATH_OK;
}

PathStatus resolve_real_path(const char *path, char *out, const size_t max_length) {
    if (path == nullptr || out == nullptr) {
        fprintf(stderr, "Invalid argument: path or out is null.\n");
        return PATH_ERR_NULL_POINTER;
    }

    if (max_length == 0) {
        fprintf(stderr, "Invalid argument: max_length is 0.\n");
        return PATH_ERR_INVALID_SIZE;
    }

    if (path[0] == '\0') {
        fprintf(stderr, "Invalid argument: path is empty.\n");
        return PATH_ERR_INVALID_ARG;
    }

    // 传入 nullptr 由 realpath() 动态分配结果缓冲区，避免固定 PATH_MAX 截断风险
    char *resolved = realpath(path, nullptr);
    if (resolved == nullptr) {
        fprintf(stderr, "Failed to resolve real path %s: %s\n", path, strerror(errno));
        return PATH_ERR_RESOLVE;
    }

    const size_t len = strlen(resolved);
    if (len >= max_length) {
        fprintf(stderr, "buffer overflow.\n");
        free(resolved);
        return PATH_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(out, resolved, len + 1);
    free(resolved);
    return PATH_OK;
}
