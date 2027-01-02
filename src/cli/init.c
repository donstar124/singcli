#include "cli/init.h"
#include "cli/help.h"
#include "cli_internal.h"
#include "config/config.h"
#include "fetcher.h"
#include "filesystem/file_util.h"
#include "filesystem/path_util.h"
#include "mem.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/**
 * @brief 辅助函数：确保目标文件存在并写入默认初始化的 singcli.json 配置。
 *
 * @param path 目标 singcli.json 文件路径。
 * @retval 0 创建并写入成功。
 * @retval 1 创建目录/文件、序列化或写入失败。
 */
static int write_default_config_file(const char *path) {
    if (ensure_file_exists(path) != PATH_OK) {
        return 1;
    }

    const SingcliConfig default_cfg = config_init();
    Buffer buf = buffer_new(256);
    if (buf.data == nullptr) {
        fprintf(stderr, "Failed to allocate buffer for default config.\n");
        return 1;
    }

    const ConfigStatus save_status = config_save(&default_cfg, &buf);
    if (save_status != CONFIG_OK) {
        fprintf(stderr, "Failed to serialize default config: %s\n", cli_config_status_str(save_status));
        buffer_destroy(&buf);
        return 1;
    }

    const FileStatus write_status = overwrite_file(path, &buf);
    buffer_destroy(&buf);
    if (write_status != FILE_OK) {
        return 1;
    }

    return 0;
}

int cli_init(int argc, char **argv) {
    // 只要存在 -h 或 --help，无论其他参数如何，仅打印 init 帮助信息并返回 0
    for (int i = 1; i < argc && argv != nullptr; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            cli_print_init_usage(stdout);
            return 0;
        }
    }

    if (argc > 1) {
        fprintf(stderr, "init does not accept any arguments.\n\n");
        cli_print_init_usage(stderr);
        return 1;
    }

    char config_path[PATH_MAX];
    if (singcli_path(PATH_CONFIG_SINGCLI, config_path, sizeof(config_path)) != PATH_OK) {
        return 1;
    }

    struct stat st = {0};
    if (stat(config_path, &st) != 0) {
        // 仅当文件确不存在时自动创建默认配置；权限不足等其他 stat 错误直接失败退出
        if (errno == ENOENT) {
            if (write_default_config_file(config_path) != 0) {
                return 1;
            }
            printf("Initialized default config at %s\n", config_path);
            return 0;
        }
        fprintf(stderr, "Failed to access config file %s: %s\n", config_path, strerror(errno));
        return 1;
    }

    // 路径已存在但不是普通文件（如目录）时直接失败，不提示覆盖
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "Config path exists and is not a regular file: %s\n", config_path);
        return 1;
    }

    Buffer buf = buffer_new(256);
    if (buf.data == nullptr) {
        fprintf(stderr, "Failed to allocate buffer for reading config.\n");
        return 1;
    }

    // 文件存在但无法打开或读取时直接返回 1，不触发交互覆盖
    if (fetch_local_subscription(config_path, &buf) != FETCH_OK) {
        buffer_destroy(&buf);
        return 1;
    }

    const ConfigStatus check_status = config_check(&buf);
    buffer_destroy(&buf);
    if (check_status == CONFIG_OK) {
        return 0;
    }

    fprintf(stderr, "Invalid config file %s: %s\n", config_path, cli_config_status_str(check_status));
    if (!cli_confirm("Overwrite with default configuration?", false, stdin, stdout)) {
        return 1;
    }

    if (write_default_config_file(config_path) != 0) {
        return 1;
    }

    printf("Overwrote config with default at %s\n", config_path);
    return 0;
}
