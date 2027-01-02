#ifndef SINGCLI_SB_CONFIG_H
#define SINGCLI_SB_CONFIG_H

#include "mem.h"
#include <stdint.h>

/**
 * @brief sb_config 模块操作状态码。
 */
typedef enum {
    SB_CFG_OK = 0,                     /**< 校验或修改成功 */
    SB_CFG_ERR_NULL_POINTER = -1,      /**< 传入了非法的空指针 */
    SB_CFG_ERR_EMPTY = -2,             /**< 输入配置为空或仅含空白字符 */
    SB_CFG_ERR_SYNTAX = -3,            /**< JSON 语法错误（含不支持的 UTF-8 BOM） */
    SB_CFG_ERR_OUT_OF_MEMORY = -4,     /**< 内存分配或序列化失败 */
    SB_CFG_ERR_EXEC = -5,              /**< 创建管道、子进程或启动 sing-box 失败 */
    SB_CFG_ERR_CHECK_FAILED = -6,      /**< sing-box check 校验未通过 */
    SB_CFG_ERR_INVALID_STRUCTURE = -7, /**< 配置顶层结构不满足要求 */
    SB_CFG_ERR_BUFFER = -8,            /**< 写回目标缓冲区失败或超过 BUFFER_MAX_CAPACITY */
    SB_CFG_ERR_INVALID_ARG = -9,       /**< 传入的业务参数非法（如端口号为 0 或未知入站类型） */
} SbConfigStatus;

/**
 * @brief 系统代理入站（inbound）协议类型。
 */
typedef enum {
    INBOUND_MIXED = 0, /**< 混合代理（同时支持 HTTP 与 SOCKS） */
    INBOUND_HTTP = 1,  /**< HTTP 代理 */
    INBOUND_SOCKS = 2, /**< SOCKS 代理 */
} InboundType;

/**
 * @brief 将入站协议类型字符串解析为 InboundType 枚举值。
 *
 * @param str 入站类型字符串（"mixed" / "http" / "socks"）。
 * @param out 接收解析结果的输出指针。
 * @return 解析成功返回 true；str 或 out 为 nullptr，或为未知类型字符串时返回 false。
 */
bool inbound_type_from_str(const char *str, InboundType *out);

/**
 * @brief 将 InboundType 枚举值转换为对应的 sing-box 协议类型字符串。
 *
 * @param type 入站协议类型枚举值。
 * @return 对应的常量字符串（"mixed" / "http" / "socks"）；非法枚举值返回 nullptr。
 */
const char *inbound_type_to_str(InboundType type);

/**
 * @brief 调用 yyjson 对缓冲区中的 JSON 内容做轻量语法检查。
 *
 * 支持标准 JSON 以及 sing-box 支持的 JSONC 特性（注释与尾随逗号）；
 * 与 sing-box 行为保持一致，不支持带 UTF-8 BOM 的配置（含 BOM 将返回 SB_CFG_ERR_SYNTAX）。
 * 校验失败且 err_out 非空时，会将错误描述（含出错字节位置）追加写入 err_out。
 *
 * @param buf     待校验的配置缓冲区（只读，不会被修改）。
 * @param err_out 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情。
 * @retval SB_CFG_OK                JSON 语法合法。
 * @retval SB_CFG_ERR_NULL_POINTER  buf 为 nullptr。
 * @retval SB_CFG_ERR_EMPTY         buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval SB_CFG_ERR_SYNTAX        JSON 语法错误（含不支持的 UTF-8 BOM）。
 * @retval SB_CFG_ERR_OUT_OF_MEMORY yyjson 解析过程中内存分配失败。
 * @note 若传入非空 err_out，需由调用方预先初始化并在使用后调用 buffer_destroy()。
 */
SbConfigStatus sb_config_validate_syntax(const Buffer *buf, Buffer *err_out);

/**
 * @brief 调用外部 sing-box 程序（sing-box check --disable-color -c stdin）做配置合法性校验。
 *
 * 通过 fork + pipe + execvp 启动子进程，非阻塞轮询写入 buf 并收集 stdout/stderr，
 * 避免大配置或大量输出引发管道死锁。
 *
 * @param buf     待校验的配置缓冲区（只读）。
 * @param err_out 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情。
 * @retval SB_CFG_OK               sing-box check 校验通过（退出码为 0）。
 * @retval SB_CFG_ERR_NULL_POINTER buf 为 nullptr。
 * @retval SB_CFG_ERR_EMPTY        buf 数据为空（size == 0 或 data 为 nullptr）。
 * @retval SB_CFG_ERR_EXEC         创建管道、fork、poll、waitpid 失败，或无法启动 sing-box 程序。
 * @retval SB_CFG_ERR_CHECK_FAILED sing-box check 校验未通过（非 0 退出或被信号终止）。
 * @warning 内部会临时忽略 SIGPIPE 并在返回前恢复，非多线程并发安全。
 * @note 运行环境 PATH 中需要存在可执行的 sing-box 程序。
 */
SbConfigStatus sb_config_cli_check(const Buffer *buf, Buffer *err_out);

/**
 * @brief 对 sing-box 配置执行完整检查：先校验语法与必要顶层结构，再调用 sing-box check 深度校验。
 *
 * 先使用 yyjson 解析配置并要求根节点为 JSON 对象，且必须包含非空的 "inbounds" 与 "outbounds" 数组
 * （用于拦下 "{}" 这类能通过 sing-box check 但实际不可运行的空壳配置），
 * 结构检查通过后再调用 sb_config_cli_check() 执行协议与字段合法性检查。
 *
 * @param buf     待校验的配置缓冲区（只读）。
 * @param err_out 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情。
 * @retval SB_CFG_OK                    语法、结构与 sing-box check 全部通过。
 * @retval SB_CFG_ERR_NULL_POINTER      buf 为 nullptr。
 * @retval SB_CFG_ERR_EMPTY             buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval SB_CFG_ERR_SYNTAX            JSON 语法错误（含不支持的 UTF-8 BOM）。
 * @retval SB_CFG_ERR_OUT_OF_MEMORY     yyjson 解析过程中内存分配失败。
 * @retval SB_CFG_ERR_INVALID_STRUCTURE 根节点非 JSON 对象，或缺少非空的 "inbounds" / "outbounds" 数组。
 * @retval SB_CFG_ERR_EXEC              启动或通信 sing-box 子进程失败。
 * @retval SB_CFG_ERR_CHECK_FAILED      sing-box check 校验未通过。
 * @note 运行环境 PATH 中需要存在可执行的 sing-box 程序。
 */
SbConfigStatus sb_config_check(const Buffer *buf, Buffer *err_out);

/**
 * @brief 向配置中添加一个监听 127.0.0.1 的本地系统代理 inbound。
 *
 * 解析 buf（支持注释与尾随逗号，不支持 UTF-8 BOM），要求根节点为 JSON 对象；
 * 向顶层 "inbounds" 数组追加一个包含 type、listen("127.0.0.1") 与 listen_port 的入站对象
 * （若原配置无 "inbounds" 键则自动创建数组），并以 2 空格缩进的标准 JSON 写回 buf。
 *
 * @param buf     待修改的配置缓冲区（原地更新）。
 * @param type    入站代理协议类型（INBOUND_MIXED / INBOUND_HTTP / INBOUND_SOCKS）。
 * @param port    监听端口号（有效范围为 1 ~ 65535）。
 * @param err_out 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情。
 * @retval SB_CFG_OK                    添加并写回成功。
 * @retval SB_CFG_ERR_NULL_POINTER      buf 为 nullptr。
 * @retval SB_CFG_ERR_EMPTY             buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval SB_CFG_ERR_SYNTAX            JSON 语法错误（含不支持的 UTF-8 BOM）。
 * @retval SB_CFG_ERR_INVALID_ARG       port 为 0 或 type 不是合法的 InboundType 枚举值。
 * @retval SB_CFG_ERR_INVALID_STRUCTURE 根节点非 JSON 对象，或已存在的 "inbounds" 字段不是数组。
 * @retval SB_CFG_ERR_OUT_OF_MEMORY     yyjson 解析、复制、构造节点或序列化过程中内存分配失败。
 * @retval SB_CFG_ERR_BUFFER            序列化结果超过 BUFFER_MAX_CAPACITY 或写回缓冲区失败。
 * @note 序列化后原 JSONC 中的注释不会保留。
 * @note 保证强异常安全：任意阶段失败时，原 buf 内容与 size 保持不变。
 */
SbConfigStatus sb_config_add_system_inbound(Buffer *buf, InboundType type, uint16_t port, Buffer *err_out);

/**
 * @brief 移除配置中的所有 inbounds（将顶层 "inbounds" 字段设置为空数组 []）。
 *
 * 解析 buf（支持注释与尾随逗号，不支持 UTF-8 BOM），要求根节点为 JSON 对象；
 * 将顶层 "inbounds" 字段替换为 []（原配置无该键时自动新增），并以 2 空格缩进的标准 JSON 写回 buf。
 *
 * @param buf     待修改的配置缓冲区（原地更新）。
 * @param err_out 可选的错误信息输出缓冲区；传入 nullptr 表示不收集错误详情。
 * @retval SB_CFG_OK                    修改并写回成功。
 * @retval SB_CFG_ERR_NULL_POINTER      buf 为 nullptr。
 * @retval SB_CFG_ERR_EMPTY             buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval SB_CFG_ERR_SYNTAX            JSON 语法错误（含不支持的 UTF-8 BOM）。
 * @retval SB_CFG_ERR_OUT_OF_MEMORY     yyjson 解析、复制或序列化过程中内存分配失败。
 * @retval SB_CFG_ERR_INVALID_STRUCTURE 根节点非 JSON 对象。
 * @retval SB_CFG_ERR_BUFFER            序列化结果超过 BUFFER_MAX_CAPACITY 或写回缓冲区失败。
 * @note 序列化后原 JSONC 中的注释不会保留。
 * @note 保证强异常安全：任意阶段失败时，原 buf 内容与 size 保持不变。
 */
SbConfigStatus sb_config_remove_all_inbounds(Buffer *buf, Buffer *err_out);

#endif //SINGCLI_SB_CONFIG_H
