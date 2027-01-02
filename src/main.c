#include "cli/help.h"
#include "cli/init.h"
#include "cli/pull.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief CLI 子命令处理函数签名（argc/argv 为从子命令名开始的切片）。 */
typedef int (*CliCommandFn)(int argc, char **argv);

/** @brief 子命令路由表条目。 */
typedef struct {
    const char *name; /**< 子命令名称 */
    CliCommandFn fn;  /**< 对应的子命令处理函数 */
} CliCommand;

static const CliCommand COMMANDS[] = {
    {"init", cli_init},
    {"pull", cli_pull},
    {"help", cli_help},
};

int main(int argc, char **argv) {
    // 无参数启动时默认执行 init
    if (argc < 2) {
        return cli_init(0, nullptr) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    // 全局 -h / --help 仅打印总览用法，不接受后续子命令参数（子命令帮助统一用 'singcli help <cmd>'）
    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        if (argc > 2) {
            fprintf(stderr, "Unexpected argument after %s: %s (use 'singcli help %s' instead)\n\n",
                    argv[1], argv[2], argv[2]);
            cli_print_global_usage(stderr);
            return EXIT_FAILURE;
        }
        cli_print_global_usage(stdout);
        return EXIT_SUCCESS;
    }

    // 匹配子命令并将从子命令名开始的参数切片交由子命令自行解析
    constexpr size_t command_count = sizeof(COMMANDS) / sizeof(COMMANDS[0]);
    for (size_t i = 0; i < command_count; i++) {
        if (strcmp(argv[1], COMMANDS[i].name) == 0) {
            return COMMANDS[i].fn(argc - 1, argv + 1) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    }

    fprintf(stderr, "Unknown command: %s\n\n", argv[1]);
    cli_print_global_usage(stderr);
    return EXIT_FAILURE;
}
