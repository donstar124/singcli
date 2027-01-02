#include "cli/init.h"
#include "cli/pull.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief CLI 子命令处理函数签名（argc/argv 为从子命令名开始的切片）。 */
typedef int (*CliCommandFn)(int argc, char **argv);

/** @brief 子命令路由表条目。 */
typedef struct {
    const char *name; /**< 子命令名称或别名 */
    CliCommandFn fn;  /**< 对应的子命令处理函数 */
} CliCommand;

static const CliCommand COMMANDS[] = {
    {"init", cli_init},
    {"pull", cli_pull},
};

/**
 * @brief 打印 singcli 全局使用说明。
 *
 * @param out 目标输出流（通常为 stdout 或 stderr）。
 */
static void print_usage(FILE *out) {
    fprintf(out,
            "Usage: singcli [command] [options]\n"
            "\n"
            "Commands:\n"
            "  init    Initialize or validate singcli.json (default when no command is given)\n"
            "  pull    Fetch, validate, and apply a sing-box subscription config\n"
            "\n"
            "Options:\n"
            "  -h, --help    Show this help message\n");
}

int main(int argc, char **argv) {
    // 无参数启动时默认执行 init
    if (argc < 2) {
        return cli_init(0, nullptr) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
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
    print_usage(stderr);
    return EXIT_FAILURE;
}
