#ifndef SINGCLI_PULL_H
#define SINGCLI_PULL_H

/** @brief cli_pull 默认设置的本地 mixed 系统代理监听端口。 */
#define CLI_PULL_DEFAULT_PORT 7897U

/**
 * @brief 执行 pull 子命令：从远程 URL 或本地文件拉取、校验并保存 sing-box 订阅配置。
 *
 * 参数切片约定：argv[0] 为子命令名（"pull"），支持以下选项：
 * - -u, --url <url>    从远程 URL 拉取订阅配置（与 -f/--file 互斥，二选一必填）。
 * - -f, --file <path>  从本地文件路径导入订阅配置（与 -u/--url 互斥，二选一必填）。
 * - -p, --port <port>  可选，指定写入 current.json 的本地代理端口（1 ~ 65535，默认 CLI_PULL_DEFAULT_PORT）。
 * - -t, --type <type>  可选，可指定本地代理端口类型为 mixed/http/socks 三种类型，不指定 -t/--type 时默认为 mixed。
 * - -h, --help         打印 pull 子命令的帮助信息，只要存在这个选项无论其他选项怎么加都会只打印帮助信息。
 *
 * 执行流程：
 * 1. 解析并校验命令行选项；若同时指定或均未指定来源、或端口非法则报错返回 1。
 * 2. 若本机已有 current.json / origin.json，或 singcli.json 中 subscription.location 非空，
 *    通过交互式提示确认是否覆盖（[Y/n]，默认 Y）；若已有 singcli.json 但校验损坏，提示 singcli.json 损坏后继续交互式确认（默认 N）是否覆盖。
 * 3. 拉取订阅内容至内存缓冲区，先调用 sb_config_validate_syntax() 做语法校验。
 * 4. 拷贝一份配置到运行缓冲区，移除全部原有 inbounds 并添加监听 127.0.0.1:<port> 的 <type> 入站，
 *    随后调用 sb_config_check() 执行对运行缓冲区进行完整结构与 sing-box check 校验。
 * 5. 全部校验通过后，未修改的缓冲区内的配置落盘为 origin.json、修改过入站后的缓冲区内的配置落盘为 current.json、
 *    更新落盘 singcli.json（本地路径存入 singcli.json 前会转换为规范绝对路径）。
 *
 * @param argc 子命令参数个数（含 argv[0]）。
 * @param argv 子命令参数数组。
 * @retval 0 拉取、校验并落盘全部成功。
 * @retval 1 参数错误、用户拒绝覆盖、拉取失败、校验未通过或写入文件失败。
 */
int cli_pull(int argc, char **argv);

#endif //SINGCLI_PULL_H
