#include "config.h"
#include "yyjson.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief 辅助函数：将 JSON 中的订阅类型字符串映射为 SubscriptionType 枚举。
 *
 * @param str 订阅类型字符串（"none" / "local" / "remote"）。
 * @param out 接收映射结果的输出指针。
 * @return 映射成功返回 true，未知类型或空指针返回 false。
 */
static bool subscription_type_from_str(const char *str, SubscriptionType *out) {
    if (str == nullptr || out == nullptr) {
        return false;
    }
    if (strcmp(str, "none") == 0) {
        *out = SUB_NONE;
        return true;
    }
    if (strcmp(str, "local") == 0) {
        *out = SUB_LOCAL;
        return true;
    }
    if (strcmp(str, "remote") == 0) {
        *out = SUB_REMOTE;
        return true;
    }
    return false;
}

SingcliConfig config_init(void) {
    const SingcliConfig config = {
        .schema_version = SINGCLI_CONFIG_SCHEMA_VERSION,
        .subscription = {
            .type = SUB_NONE,
            .location = nullptr,
            .updated_at = 0,
        },
    };
    return config;
}

ConfigStatus config_load(SingcliConfig *config, const Buffer *buf) {
    if (config == nullptr || buf == nullptr) {
        return CONFIG_ERR_NULL_POINTER;
    }

    if (buf->data == nullptr || buf->size == 0) {
        return CONFIG_ERR_EMPTY;
    }

    // 不开启 YYJSON_READ_INSITU，确保不修改只读 buf->data
    yyjson_read_err err = {0};
    yyjson_doc *doc = yyjson_read_opts((char *) buf->data, buf->size, 0, nullptr, &err);
    if (doc == nullptr) {
        if (err.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            return CONFIG_ERR_OUT_OF_MEMORY;
        }
        if (err.code == YYJSON_READ_ERROR_EMPTY_CONTENT) {
            return CONFIG_ERR_EMPTY;
        }
        return CONFIG_ERR_SYNTAX;
    }

    yyjson_val *root = yyjson_doc_get_root(doc);
    if (!yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    // 校验 schema_version：必须为无符号整数且等于当前支持的版本
    yyjson_val *ver_val = yyjson_obj_get(root, "schema_version");
    if (!yyjson_is_uint(ver_val)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }
    const uint64_t version = yyjson_get_uint(ver_val);
    if (version != SINGCLI_CONFIG_SCHEMA_VERSION) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_UNSUPPORTED_VERSION;
    }

    // 校验 subscription 子对象及其必填字段
    yyjson_val *sub_val = yyjson_obj_get(root, "subscription");
    if (!yyjson_is_obj(sub_val)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *type_val = yyjson_obj_get(sub_val, "type");
    SubscriptionType sub_type = SUB_NONE;
    if (!yyjson_is_str(type_val) || !subscription_type_from_str(yyjson_get_str(type_val), &sub_type)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *loc_val = yyjson_obj_get(sub_val, "location");
    if (loc_val == nullptr || (!yyjson_is_null(loc_val) && !yyjson_is_str(loc_val))) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *upd_val = yyjson_obj_get(sub_val, "updated_at");
    if (!yyjson_is_int(upd_val)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }
    // 防止超过 INT64_MAX 的无符号整数截断为负数
    if (yyjson_is_uint(upd_val) && yyjson_get_uint(upd_val) > (uint64_t) INT64_MAX) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }
    const int64_t updated_at = yyjson_get_sint(upd_val);

    // 所有校验通过后再复制 location 字符串，确保失败时不修改原 config
    char *new_location = nullptr;
    if (yyjson_is_str(loc_val)) {
        new_location = strdup(yyjson_get_str(loc_val));
        if (new_location == nullptr) {
            yyjson_doc_free(doc);
            return CONFIG_ERR_OUT_OF_MEMORY;
        }
    }

    yyjson_doc_free(doc);

    // 全部就绪后释放旧 location 并原子性替换结构体内容
    free(config->subscription.location);
    config->schema_version = (uint32_t) version;
    config->subscription.type = sub_type;
    config->subscription.location = new_location;
    config->subscription.updated_at = updated_at;
    return CONFIG_OK;
}
