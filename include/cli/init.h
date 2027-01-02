#ifndef SINGCLI_INIT_H
#define SINGCLI_INIT_H

/**
 * @brief 执行 init 子命令：初始化或校验本机的 singcli.json 配置文件。
 *
 * 参数切片约定：argv[0] 为子命令名（如 "init"），支持 -h / --help（只要存在即只打印帮助并返回 0），
 * 不接受其他额外参数；允许以 argc == 0、argv == nullptr 调用。
 *
 * 按 XDG 规范解析 singcli.json 路径并执行以下流程：
 * - 若配置文件不存在：自动创建父目录与文件，并写入一份默认初始化配置。
 * - 若配置文件已存在但不是普通文件或无法读取：输出错误信息并直接返回 1。
 * - 若配置文件已存在且校验合法：不做修改并返回 0。
 * - 若配置文件已存在但格式/内容校验不通过：通过标准输入交互式提示是否使用默认配置覆盖（[y/N]，默认 N）；
 *   用户输入 y/Y/yes 时覆盖写入默认配置并返回 0，否则（含直接回车、输入其他内容或遇到 EOF）直接返回 1。
 *
 * @param argc 子命令参数个数（含 argv[0]）。
 * @param argv 子命令参数数组（允许为 nullptr 当且仅当 argc == 0）。
 * @retval 0 配置文件创建成功、校验通过或覆盖写入默认配置成功。
 * @retval 1 传入了多余参数、路径解析失败、文件读写失败、配置无效且用户拒绝覆盖，或发生其他内部错误。
 */
int cli_init(int argc, char **argv);

#endif //SINGCLI_INIT_H
