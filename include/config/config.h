#ifndef SINGCLI_CONFIG_H
#define SINGCLI_CONFIG_H

#include <stdint.h>
#include "mem.h"
#include "config/sb_config.h"

/** @brief 当前支持的 singcli.json 配置结构版本号。 */
#define SINGCLI_CONFIG_SCHEMA_VERSION 1U

/** @brief 默认的本地系统代理监听端口。 */
#define SINGCLI_DEFAULT_INBOUND_PORT 7897U

/**
 * @brief config 模块操作状态码。
 */
typedef enum {
    CONFIG_OK = 0,                      /**< 操作成功 */
    CONFIG_ERR_NULL_POINTER = -1,       /**< 传入了非法的空指针 */
    CONFIG_ERR_EMPTY = -2,              /**< 输入缓冲区为空或仅含空白字符 */
    CONFIG_ERR_SYNTAX = -3,             /**< JSON 语法错误 */
    CONFIG_ERR_INVALID_STRUCTURE = -4,  /**< JSON 顶层结构或字段类型不符合预期 */
    CONFIG_ERR_UNSUPPORTED_VERSION = -5,/**< schema_version 与当前支持的版本不匹配 */
    CONFIG_ERR_INVALID_ARG = -6,        /**< 配置结构体中包含非法字段值（如未知枚举值或端口为 0） */
    CONFIG_ERR_OUT_OF_MEMORY = -7,      /**< 内存分配或序列化失败 */
    CONFIG_ERR_BUFFER = -8,             /**< 序列化结果超过 BUFFER_MAX_CAPACITY 或写入缓冲区失败 */
} ConfigStatus;

/**
 * @brief 订阅来源类型（对应 origin.json 的获取方式）。
 */
typedef enum {
    SUB_NONE = 0,   /**< 尚未导入任何订阅 */
    SUB_LOCAL = 1,  /**< 从本地文件导入 */
    SUB_REMOTE = 2, /**< 从远程 URL 拉取 */
} SubscriptionType;

/**
 * @brief 订阅来源与更新元数据（对应 origin.json）。
 */
typedef struct {
    SubscriptionType type; /**< 订阅来源类型（本地 / 远程 / 未设置） */
    char *location;        /**< 订阅路径或远程 URL（堆分配，未设置时为 nullptr） */
    int64_t updated_at;    /**< 上次更新的 Unix 秒级时间戳（0 表示从未更新） */
} Subscription;

/**
 * @brief 对 origin.json 施加的自定义本地入站配置。
 */
typedef struct {
    uint16_t inbound_port;    /**< 本地代理监听端口（有效范围 1 ~ 65535） */
    InboundType inbound_type; /**< 本地代理入站协议类型（mixed / http / socks） */
} CustomConfig;

/**
 * @brief singcli 自身配置（singcli.json）的数据结构。
 */
typedef struct {
    uint32_t schema_version;   /**< 配置文件结构版本号，用于后续格式升级与兼容校验 */
    Subscription subscription; /**< 当前订阅的来源与更新信息 */
    CustomConfig custom;       /**< 生成 current.json 时使用的自定义本地入站配置 */
} SingcliConfig;

/**
 * @brief 创建一份默认初始化的 SingcliConfig 结构体。
 *
 * 将 schema_version 设为 SINGCLI_CONFIG_SCHEMA_VERSION，
 * subscription 初始化为 type = SUB_NONE、location = nullptr、updated_at = 0，
 * custom 初始化为 inbound_port = SINGCLI_DEFAULT_INBOUND_PORT、inbound_type = INBOUND_MIXED。
 *
 * @return 默认初始化后的 SingcliConfig 结构体。
 */
SingcliConfig config_init(void);

/**
 * @brief 校验缓冲区中的 singcli.json 内容是否满足语法、版本与结构规范。
 *
 * 解析 buf 中的 JSON（要求根节点为对象，校验 schema_version、subscription 与 custom 各字段类型及取值），
 * 仅执行校验而不向调用方输出结构体，也不会修改 buf 中的数据。
 *
 * @param buf 包含 singcli.json 内容的只读缓冲区。
 * @retval CONFIG_OK                      语法、版本与结构校验全部通过。
 * @retval CONFIG_ERR_NULL_POINTER        buf 为 nullptr。
 * @retval CONFIG_ERR_EMPTY               buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval CONFIG_ERR_SYNTAX              JSON 语法错误。
 * @retval CONFIG_ERR_INVALID_STRUCTURE   根节点非对象，或缺少必填字段 / 字段类型不匹配 / 取值非法。
 * @retval CONFIG_ERR_UNSUPPORTED_VERSION schema_version 不等于 SINGCLI_CONFIG_SCHEMA_VERSION。
 * @retval CONFIG_ERR_OUT_OF_MEMORY       yyjson 解析过程中内存分配失败。
 */
ConfigStatus config_check(const Buffer *buf);

/**
 * @brief 从 JSON 缓冲区反序列化加载配置到 SingcliConfig 结构体。
 *
 * 解析 buf 中的 JSON（要求根节点为对象，校验 schema_version、subscription 与 custom 各字段类型及取值），
 * 校验全部通过后才替换 config 中的内容（并自动释放 config 原有的堆上 location 字符串）。
 *
 * @param config 接收解析结果的目标配置结构体指针（须事先通过 config_init() 初始化）。
 * @param buf    包含 singcli.json 内容的只读缓冲区。
 * @retval CONFIG_OK                      解析并加载成功。
 * @retval CONFIG_ERR_NULL_POINTER        config 或 buf 为 nullptr。
 * @retval CONFIG_ERR_EMPTY               buf 数据为空（size == 0、data 为 nullptr 或仅含空白字符）。
 * @retval CONFIG_ERR_SYNTAX              JSON 语法错误。
 * @retval CONFIG_ERR_INVALID_STRUCTURE   根节点非对象，或缺少必填字段 / 字段类型不匹配 / 取值非法。
 * @retval CONFIG_ERR_UNSUPPORTED_VERSION schema_version 不等于 SINGCLI_CONFIG_SCHEMA_VERSION。
 * @retval CONFIG_ERR_OUT_OF_MEMORY       yyjson 解析或复制字符串时内存分配失败。
 * @note 若解析后的 config->subscription.location 不为 nullptr，其内存由堆分配，调用方负责在不再使用时调用 free() 释放。
 * @note 保证强异常安全：任意阶段失败时，原有 config 内容保持不变。
 */
ConfigStatus config_load(SingcliConfig *config, const Buffer *buf);

/**
 * @brief 将 SingcliConfig 结构体序列化为 2 空格缩进的标准 JSON 并覆盖写入缓冲区。
 *
 * 先校验 config 中的字段合法性（schema_version、subscription.type、custom.inbound_port 与 custom.inbound_type），
 * 序列化并确保 buf 容量足够后再覆盖写入 buf（更新 buf->size）。
 *
 * @param config 待序列化的源配置结构体指针（只读）。
 * @param buf    接收序列化 JSON 结果的目标缓冲区（需由调用方预先初始化）。
 * @retval CONFIG_OK                      序列化并写入成功。
 * @retval CONFIG_ERR_NULL_POINTER        config 或 buf 为 nullptr。
 * @retval CONFIG_ERR_UNSUPPORTED_VERSION config->schema_version 不等于 SINGCLI_CONFIG_SCHEMA_VERSION。
 * @retval CONFIG_ERR_INVALID_ARG         config 中包含非法字段值（如未知枚举值或 inbound_port 为 0）。
 * @retval CONFIG_ERR_OUT_OF_MEMORY       yyjson 构造文档、序列化或扩容 buf 时内存分配失败。
 * @retval CONFIG_ERR_BUFFER              序列化结果超过 BUFFER_MAX_CAPACITY 或写入缓冲区失败。
 * @note 保证强异常安全：任意阶段失败时，原 buf 内容与 size 保持不变。
 */
ConfigStatus config_save(const SingcliConfig *config, Buffer *buf);

#endif //SINGCLI_CONFIG_H
