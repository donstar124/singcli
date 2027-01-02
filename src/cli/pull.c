#include "cli/pull.h"
#include "cli/help.h"
#include "cli_internal.h"
#include "config/config.h"
#include "config/sb_config.h"
#include "fetcher.h"
#include "filesystem/file_util.h"
#include "filesystem/path_util.h"
#include "mem.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

/** @brief pull 子命令解析后的参数集合。 */
typedef struct {
    const char *url;
    const char *file;
    uint16_t port;
    InboundType inbound_type;
    const char *inbound_type_name;
} PullArgs;

/**
 * @brief 辅助函数：将命令行传入的代理类型字符串解析为 InboundType 枚举。
 *
 * @param str 代理类型字符串（"mixed" / "http" / "socks"）。
 * @param out 接收解析结果的输出指针。
 * @return 解析合法返回 true，否则返回 false。
 */
static bool parse_inbound_type(const char *str, InboundType *out) {
    if (str == nullptr || out == nullptr) {
        return false;
    }
    if (strcmp(str, "mixed") == 0) {
        *out = INBOUND_MIXED;
        return true;
    }
    if (strcmp(str, "http") == 0) {
        *out = INBOUND_HTTP;
        return true;
    }
    if (strcmp(str, "socks") == 0) {
        *out = INBOUND_SOCKS;
        return true;
    }
    return false;
}

/**
 * @brief 辅助函数：严格解析 1 ~ 65535 范围内的无符号端口号。
 *
 * @param str 待解析的端口字符串。
 * @param out 接收解析结果的输出指针。
 * @return 解析合法返回 true，否则返回 false。
 */
static bool parse_port(const char *str, uint16_t *out) {
    if (str == nullptr || str[0] == '\0' || str[0] == '-' || str[0] == '+') {
        return false;
    }

    errno = 0;
    char *end = nullptr;
    const unsigned long val = strtoul(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || val == 0 || val > 65535UL) {
        return false;
    }

    *out = (uint16_t) val;
    return true;
}

/**
 * @brief 辅助函数：解析并校验 pull 子命令的命令行选项。
 *
 * @param argc 子命令参数个数（含 argv[0]）。
 * @param argv 子命令参数数组。
 * @param args 接收解析结果的输出结构体。
 * @return 解析并校验成功返回 true，失败返回 false。
 */
static bool parse_pull_args(const int argc, char **argv, PullArgs *args) {
    *args = (PullArgs) {
        .url = nullptr,
        .file = nullptr,
        .port = (uint16_t) SINGCLI_DEFAULT_INBOUND_PORT,
        .inbound_type = INBOUND_MIXED,
        .inbound_type_name = "mixed",
    };

    bool port_set = false;
    bool type_set = false;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-u") == 0 || strcmp(arg, "--url") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value for %s.\n", arg);
                return false;
            }
            if (args->url != nullptr) {
                fprintf(stderr, "Duplicate option: %s.\n", arg);
                return false;
            }
            args->url = argv[++i];
        } else if (strcmp(arg, "-f") == 0 || strcmp(arg, "--file") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value for %s.\n", arg);
                return false;
            }
            if (args->file != nullptr) {
                fprintf(stderr, "Duplicate option: %s.\n", arg);
                return false;
            }
            args->file = argv[++i];
        } else if (strcmp(arg, "-p") == 0 || strcmp(arg, "--port") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value for %s.\n", arg);
                return false;
            }
            if (port_set) {
                fprintf(stderr, "Duplicate option: %s.\n", arg);
                return false;
            }
            const char *port_str = argv[++i];
            if (!parse_port(port_str, &args->port)) {
                fprintf(stderr, "Invalid port: %s (expected 1-65535).\n", port_str);
                return false;
            }
            port_set = true;
        } else if (strcmp(arg, "-t") == 0 || strcmp(arg, "--type") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value for %s.\n", arg);
                return false;
            }
            if (type_set) {
                fprintf(stderr, "Duplicate option: %s.\n", arg);
                return false;
            }
            const char *type_str = argv[++i];
            if (!parse_inbound_type(type_str, &args->inbound_type)) {
                fprintf(stderr, "Invalid inbound type: %s (expected mixed, http, or socks).\n", type_str);
                return false;
            }
            args->inbound_type_name = type_str;
            type_set = true;
        } else {
            fprintf(stderr, "Unknown argument for pull: %s\n", arg);
            return false;
        }
    }

    if (args->url != nullptr && args->file != nullptr) {
        fprintf(stderr, "Cannot specify both --url and --file.\n");
        return false;
    }

    if (args->url == nullptr && args->file == nullptr) {
        fprintf(stderr, "Either --url or --file must be specified.\n");
        return false;
    }

    return true;
}

/**
 * @brief 辅助函数：检查路径在文件系统中是否存在。
 *
 * @param path 目标路径。
 * @return 存在返回 true，不存在返回 false。
 */
static bool path_exists(const char *path) {
    struct stat st = {0};
    return stat(path, &st) == 0;
}

/**
 * @brief 辅助函数：确保文件存在并将缓冲区内容覆盖落盘。
 *
 * @param path 目标文件路径。
 * @param buf  待写入的源缓冲区。
 * @retval 0 写入成功。
 * @retval 1 创建文件或写入失败。
 */
static int write_buffer_file(const char *path, const Buffer *buf) {
    if (ensure_file_exists(path) != PATH_OK) {
        return 1;
    }
    if (overwrite_file(path, buf) != FILE_OK) {
        return 1;
    }
    return 0;
}

/**
 * @brief 辅助函数：若 err_buf 非空，向 stderr 打印校验错误详情。
 *
 * @param prefix  错误前缀说明。
 * @param err_buf 包含详细错误信息的缓冲区。
 */
static void print_err_buffer(const char *prefix, const Buffer *err_buf) {
    if (buffer_size(err_buf) > 0) {
        char *msg = buffer_get(err_buf, 0, buffer_size(err_buf));
        if (msg != nullptr) {
            fprintf(stderr, "%s: %s\n", prefix, msg);
            free(msg);
            return;
        }
    }
    fprintf(stderr, "%s.\n", prefix);
}

int cli_pull(int argc, char **argv) {
    // 只要存在 -h 或 --help，无论其他选项如何，仅打印帮助信息并返回 0
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            cli_print_pull_usage(stdout);
            return 0;
        }
    }

    PullArgs args = {0};
    if (!parse_pull_args(argc, argv, &args)) {
        fprintf(stderr, "\n");
        cli_print_pull_usage(stderr);
        return 1;
    }

    char singcli_cfg_path[PATH_MAX];
    char origin_cfg_path[PATH_MAX];
    char current_cfg_path[PATH_MAX];
    if (singcli_path(PATH_CONFIG_SINGCLI, singcli_cfg_path, sizeof(singcli_cfg_path)) != PATH_OK
        || singcli_path(PATH_CONFIG_ORIGIN, origin_cfg_path, sizeof(origin_cfg_path)) != PATH_OK
        || singcli_path(PATH_CONFIG_CURRENT, current_cfg_path, sizeof(current_cfg_path)) != PATH_OK) {
        return 1;
    }

    int exit_code = 1;
    SingcliConfig cfg = config_init();
    Buffer origin_buf = buffer_new(0);
    Buffer current_buf = buffer_new(0);
    Buffer err_buf = buffer_new(0);
    Buffer singcli_buf = buffer_new(0);

    // 1. 读取并检查现有 singcli.json；若损坏则交互式确认（默认 N）是否覆盖
    bool already_confirmed = false;
    struct stat cfg_st = {0};
    if (stat(singcli_cfg_path, &cfg_st) == 0) {
        if (!S_ISREG(cfg_st.st_mode)) {
            fprintf(stderr, "Config path exists and is not a regular file: %s\n", singcli_cfg_path);
            goto cleanup;
        }

        Buffer existing_cfg_buf = buffer_new(256);
        if (existing_cfg_buf.data == nullptr) {
            fprintf(stderr, "Failed to allocate buffer for reading singcli.json.\n");
            goto cleanup;
        }

        if (fetch_local_subscription(singcli_cfg_path, &existing_cfg_buf) != FETCH_OK) {
            buffer_destroy(&existing_cfg_buf);
            goto cleanup;
        }

        const ConfigStatus load_status = config_load(&cfg, &existing_cfg_buf);
        buffer_destroy(&existing_cfg_buf);
        if (load_status != CONFIG_OK) {
            fprintf(stderr, "Corrupted singcli.json (%s): %s\n",
                    singcli_cfg_path, cli_config_status_str(load_status));
            if (!cli_confirm("Overwrite corrupted singcli.json and existing configuration?", false, stdin, stdout)) {
                goto cleanup;
            }
            already_confirmed = true;
        }
    } else if (errno != ENOENT) {
        fprintf(stderr, "Failed to access %s: %s\n", singcli_cfg_path, strerror(errno));
        goto cleanup;
    }

    // 2. 检查是否已存在 current.json / origin.json 或非空 subscription.location，默认 Y 确认覆盖
    if (!already_confirmed) {
        const bool has_existing = path_exists(current_cfg_path)
                                  || path_exists(origin_cfg_path)
                                  || (cfg.subscription.location != nullptr && cfg.subscription.location[0] != '\0');
        if (has_existing && !cli_confirm("Existing configuration detected. Overwrite?", true, stdin, stdout)) {
            goto cleanup;
        }
    }

    // 3. 拉取订阅配置到 origin_buf
    origin_buf = buffer_new(4096);
    if (origin_buf.data == nullptr) {
        fprintf(stderr, "Failed to allocate buffer for subscription.\n");
        goto cleanup;
    }

    SubscriptionType sub_type = SUB_NONE;
    char resolved_file_path[PATH_MAX];
    const char *sub_location = nullptr;

    if (args.url != nullptr) {
        if (fetch_remote_subscription(args.url, &origin_buf) != FETCH_OK) {
            goto cleanup;
        }
        sub_type = SUB_REMOTE;
        sub_location = args.url;
    } else {
        if (resolve_real_path(args.file, resolved_file_path, sizeof(resolved_file_path)) != PATH_OK) {
            goto cleanup;
        }
        if (fetch_local_subscription(resolved_file_path, &origin_buf) != FETCH_OK) {
            goto cleanup;
        }
        sub_type = SUB_LOCAL;
        sub_location = resolved_file_path;
    }

    // 4. 先对原始配置做轻量语法校验
    err_buf = buffer_new(256);
    if (sb_config_validate_syntax(&origin_buf, &err_buf) != SB_CFG_OK) {
        print_err_buffer("Invalid subscription JSON syntax", &err_buf);
        goto cleanup;
    }

    // 5. 拷贝至运行缓冲区 current_buf，重置入站并添加 127.0.0.1:<port> 的 mixed 入站
    current_buf = buffer_new(origin_buf.size > 0 ? origin_buf.size : 256);
    if (current_buf.data == nullptr
        || buffer_append(&current_buf, origin_buf.data, origin_buf.size) != BUF_OK) {
        fprintf(stderr, "Failed to copy subscription into runtime buffer.\n");
        goto cleanup;
    }

    if (sb_config_remove_all_inbounds(&current_buf, &err_buf) != SB_CFG_OK) {
        print_err_buffer("Failed to clear existing inbounds", &err_buf);
        goto cleanup;
    }

    if (sb_config_add_system_inbound(&current_buf, args.inbound_type, args.port, &err_buf) != SB_CFG_OK) {
        print_err_buffer("Failed to add system inbound", &err_buf);
        goto cleanup;
    }

    // 6. 对修改后的运行缓冲区执行完整结构与 sing-box check 校验
    if (sb_config_check(&current_buf, &err_buf) != SB_CFG_OK) {
        print_err_buffer("sing-box config check failed", &err_buf);
        goto cleanup;
    }

    // 7. 校验全部通过后，依次落盘 origin.json、current.json 与 singcli.json
    if (write_buffer_file(origin_cfg_path, &origin_buf) != 0) {
        goto cleanup;
    }

    if (write_buffer_file(current_cfg_path, &current_buf) != 0) {
        goto cleanup;
    }

    char *new_location = strdup(sub_location);
    if (new_location == nullptr) {
        fprintf(stderr, "Out of memory while saving subscription location.\n");
        goto cleanup;
    }
    free(cfg.subscription.location);
    cfg.subscription.type = sub_type;
    cfg.subscription.location = new_location;
    cfg.subscription.updated_at = (int64_t) time(nullptr);
    cfg.custom.inbound_port = args.port;
    cfg.custom.inbound_type = args.inbound_type;

    singcli_buf = buffer_new(256);
    if (singcli_buf.data == nullptr) {
        fprintf(stderr, "Failed to allocate buffer for singcli.json.\n");
        goto cleanup;
    }

    const ConfigStatus save_status = config_save(&cfg, &singcli_buf);
    if (save_status != CONFIG_OK) {
        fprintf(stderr, "Failed to serialize singcli.json: %s\n", cli_config_status_str(save_status));
        goto cleanup;
    }

    if (write_buffer_file(singcli_cfg_path, &singcli_buf) != 0) {
        goto cleanup;
    }

    printf("Pulled subscription successfully (%s inbound on 127.0.0.1:%u).\n",
           args.inbound_type_name, (unsigned) args.port);
    exit_code = 0;

cleanup:
    free(cfg.subscription.location);
    buffer_destroy(&origin_buf);
    buffer_destroy(&current_buf);
    buffer_destroy(&err_buf);
    buffer_destroy(&singcli_buf);
    return exit_code;
}