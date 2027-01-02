#ifndef SINGCLI_HELP_H
#define SINGCLI_HELP_H

#include <stdio.h>

/**
 * @brief 打印 singcli 全局使用说明。
 *
 * @param out 目标输出流（通常为 stdout 或 stderr）。
 */
void cli_print_global_usage(FILE *out);

/**
 * @brief 打印 init 子命令的使用说明。
 *
 * @param out 目标输出流（通常为 stdout 或 stderr）。
 */
void cli_print_init_usage(FILE *out);

/**
 * @brief 打印 pull 子命令的使用说明。
 *
 * @param out 目标输出流（通常为 stdout 或 stderr）。
 */
void cli_print_pull_usage(FILE *out);

/**
 * @brief 执行 help 子命令：打印全局或指定子命令的使用说明。
 *
 * 参数切片约定：argv[0] 为 "help"：
 * - argc == 1：打印 singcli 全局用法并返回 0。
 * - argc == 2：根据 argv[1]（如 "init" / "pull"）打印对应子命令用法并返回 0；
 *              未知子命令时报错返回 1。
 * - argc > 2：报错返回 1。
 *
 * @param argc 子命令参数个数（含 argv[0]）。
 * @param argv 子命令参数数组。
 * @retval 0 帮助信息打印成功。
 * @retval 1 未知子命令或参数过多。
 */
int cli_help(int argc, char **argv);

#endif //SINGCLI_HELP_H
