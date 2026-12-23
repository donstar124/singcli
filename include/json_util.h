#ifndef SINGCLI_JSON_UTIL_H
#define SINGCLI_JSON_UTIL_H

#include "mem.h"

typedef enum {
    JSON_OK = 0,
    JSON_ERR_NULL_POINTER = -1,
    JSON_ERR_EMPTY = -2,
    JSON_ERR_SYNTAX = -3,
    JSON_ERR_OUT_OF_MEMORY = -4,
    JSON_ERR_EXEC = -5,
    JSON_ERR_CHECK_FAILED = -6,
} JsonStatus;

/*
 * 调用 yyjson 对缓冲区中的 JSON 内容做轻量语法检查
 *
 * 参数:
 *   config  - 待校验的配置缓冲区（只读）
 *   err_out - 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情
 *
 * 行为:
 *   - 支持标准 JSON 以及 sing-box 支持的 JSONC 特性（注释与尾随逗号）。
 *   - 与 sing-box 行为保持一致，不支持带 UTF-8 BOM 的配置（含 BOM 将返回 JSON_ERR_SYNTAX）。
 *   - 校验失败且 err_out 非空时，会将错误描述（含出错字节位置）追加写入 err_out。
 *   - 不会修改 config 中的数据。
 *
 * 调用规则:
 *   - config 不得为 nullptr；若传入非空 err_out，需由调用方预先初始化并在使用后调用 buffer_destroy()。
 *
 * 返回值:
 *   JSON_OK                - JSON 语法合法
 *   JSON_ERR_NULL_POINTER  - config 为 nullptr
 *   JSON_ERR_EMPTY         - config 数据为空（size == 0、data 为 nullptr 或仅含空白字符）
 *   JSON_ERR_SYNTAX        - JSON 语法错误
 *   JSON_ERR_OUT_OF_MEMORY - yyjson 解析过程中内存分配失败
 */
JsonStatus validate_json_syntax(const Buffer *config, Buffer *err_out);

/*
 * 调用外部 sing-box 程序（sing-box check --disable-color -c stdin），通过子进程管道做配置合法性校验
 *
 * 参数:
 *   config  - 待校验的配置缓冲区（只读）
 *   err_out - 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情
 *
 * 行为:
 *   - 通过 fork + pipe + execvp 启动 "sing-box check --disable-color -c stdin"，从管道写入 config 内容。
 *   - 同时非阻塞轮询写入 stdin 与读取子进程 stdout/stderr，避免大配置或大量输出引发管道死锁。
 *   - 校验失败且 err_out 非空时，会将 sing-box 的错误输出（或进程启动失败原因）追加写入 err_out。
 *
 * 调用规则:
 *   - 运行环境 PATH 中需要存在可执行的 sing-box 程序。
 *   - 内部会临时忽略 SIGPIPE 并在返回前恢复，非多线程并发安全。
 *   - config 不得为 nullptr；若传入非空 err_out，需由调用方预先初始化并在使用后调用 buffer_destroy()。
 *
 * 返回值:
 *   JSON_OK               - sing-box check 校验通过（退出码为 0）
 *   JSON_ERR_NULL_POINTER - config 为 nullptr
 *   JSON_ERR_EMPTY        - config 数据为空（size == 0 或 data 为 nullptr）
 *   JSON_ERR_EXEC         - 创建管道、fork、poll、waitpid 失败，或无法启动 sing-box 程序
 *   JSON_ERR_CHECK_FAILED - sing-box check 校验未通过（非 0 退出或被信号终止）
 */
JsonStatus validate_sing_box_config(const Buffer *config, Buffer *err_out);

/*
 * sing-box 程序的配置合法性检查不会检查配置文件本身是否能够运行，比如只有一对 {} 括号的 json 也能通过 sing-box check 的合法性检查，
 * 这里会实现先用 yyjson 检查特定层级特定字段是否存在，比如 inbounds 这类，然后调用 validate_sing_box_config 函数进行检查。
 */
JsonStatus check_sing_box_config(const Buffer *config, Buffer *err_out);

#endif //SINGCLI_JSON_UTIL_H
