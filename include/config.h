#ifndef SINGCLI_CONFIG_H
#define SINGCLI_CONFIG_H

#include <stdint.h>

/**
 * @brief config 模块操作状态码。
 */
typedef enum {
    CONFIG_OK = 0, /**< 操作成功 */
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
    SubscriptionType type;   /**< 订阅来源类型（本地 / 远程 / 未设置） */
    char *location;          /**< 订阅路径或远程 URL（堆分配，未设置时为 nullptr） */
    int64_t updated_at;      /**< 上次更新的 Unix 秒级时间戳（0 表示从未更新） */
} Subscription;

/**
 * @brief singcli 自身配置（singcli.json）的数据结构。
 */
typedef struct {
    uint32_t schema_version;      /**< 配置文件结构版本号，用于后续格式升级与兼容校验 */
    Subscription subscription;    /**< 当前订阅的来源与更新信息 */
} SingcliConfig;

#endif //SINGCLI_CONFIG_H