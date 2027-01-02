#ifndef SINGCLI_CLI_INTERNAL_H
#define SINGCLI_CLI_INTERNAL_H

#include "config/config.h"
#include <stdio.h>

/**
 * @brief 向终端输出交互式确认提示（[Y/n] 或 [y/N]）并读取用户输入。
 *
 * 读取一整行输入并去除首尾空白（若输入行超长会自动丢弃行尾多余字符）：
 * - 输入 "y" / "yes"（不区分大小写）返回 true；
 * - 输入 "n" / "no"（不区分大小写）返回 false；
 * - 空行（直接回车）、其他未知输入或遇到 EOF 返回 default_yes。
 *
 * @param prompt      提示文本（不含末尾 "[y/N]: " 后缀）。
 * @param default_yes 默认选项（true 显示 "[Y/n]"，false 显示 "[y/N]"）。
 * @param in          输入流（通常为 stdin）。
 * @param out         提示输出流（通常为 stdout）。
 * @return 用户确认返回 true，拒绝或默认否定返回 false。
 */
bool cli_confirm(const char *prompt, bool default_yes, FILE *in, FILE *out);

/**
 * @brief 将 ConfigStatus 状态码转换为面向用户的简短英文错误说明。
 *
 * @param status config 模块返回的状态码。
 * @return 常量描述字符串（永不为 nullptr）。
 */
const char *cli_config_status_str(ConfigStatus status);

#endif //SINGCLI_CLI_INTERNAL_H
