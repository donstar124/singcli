#ifndef SINGCLI_CONFIG_H
#define SINGCLI_CONFIG_H

#include <stdint.h>

/**
 *
 */
typedef enum {
    CONFIG_OK = 0,
} ConfigStatus;

/**
 * @brief sing-box 原始配置（origin.json）的来源类型。
 */
typedef enum {
    SOURCE_NONE = 0,   /**< 尚未导入任何配置 */
    SOURCE_LOCAL = 1,  /**< 从本地文件导入 */
    SOURCE_REMOTE = 2, /**< 从远程 URL 拉取 */
} SbConfigOriginType;

/**
 * @brief sing-box 原始配置（origin.json）的来源与更新元数据。
 */
typedef struct {
    SbConfigOriginType type; /**< 配置来源类型（本地 / 远程 / 未设置） */
    char *location;          /**< 来源路径或远程 URL（堆分配，未设置时为 nullptr） */
    int64_t updated_at;      /**< 上次更新的 Unix 秒级时间戳（0 表示从未更新） */
} SbConfigOrigin;

/**
 * @brief singcli 自身配置（singcli.json）的数据结构。
 */
typedef struct {
    uint32_t schema_version;              /**< 配置文件结构版本号，用于后续格式升级与兼容校验 */
    SbConfigOrigin singbox_config_origin; /**< sing-box 原始配置的来源与更新信息 */
} SingcliConfig;

#endif //SINGCLI_CONFIG_H