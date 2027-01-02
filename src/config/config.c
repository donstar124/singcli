#include "config/config.h"
#include "vendor/yyjson.h"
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

/**
 * @brief 辅助函数：将 SubscriptionType 枚举映射为 JSON 中的订阅类型字符串。
 *
 * @param type 订阅类型枚举值。
 * @return 对应的类型字符串（"none" / "local" / "remote"）；非法枚举值返回 nullptr。
 */
static const char *subscription_type_to_str(const SubscriptionType type) {
    switch (type) {
        case SUB_NONE:
            return "none";
        case SUB_LOCAL:
            return "local";
        case SUB_REMOTE:
            return "remote";
        default:
            return nullptr;
    }
}

/**
 * @brief 辅助函数：将 JSON 中的入站类型字符串映射为 InboundType 枚举。
 *
 * @param str 入站类型字符串（"mixed" / "http" / "socks"）。
 * @param out 接收映射结果的输出指针。
 * @return 映射成功返回 true，未知类型或空指针返回 false。
 */
static bool inbound_type_from_str(const char *str, InboundType *out) {
    if (str == nullptr || out == nullptr) {
        return false;
    }
    if (strcmp(str, "mixed") == 0) {
        *out = INBOUND_MIXED;
        return true;
    }
    if (strcmp(str, "http") == 0) {
        *out = INBOUND_HTTP;
        return true;
    }
    if (strcmp(str, "socks") == 0) {
        *out = INBOUND_SOCKS;
        return true;
    }
    return false;
}

/**
 * @brief 辅助函数：将 InboundType 枚举映射为 JSON 中的入站类型字符串。
 *
 * @param type 入站类型枚举值。
 * @return 对应的类型字符串（"mixed" / "http" / "socks"）；非法枚举值返回 nullptr。
 */
static const char *inbound_type_to_str(const InboundType type) {
    switch (type) {
        case INBOUND_MIXED:
            return "mixed";
        case INBOUND_HTTP:
            return "http";
        case INBOUND_SOCKS:
            return "socks";
        default:
            return nullptr;
    }
}

SingcliConfig config_init(void) {
    const SingcliConfig config = {
        .schema_version = SINGCLI_CONFIG_SCHEMA_VERSION,
        .subscription = {
            .type = SUB_NONE,
            .location = nullptr,
            .updated_at = 0,
        },
        .custom = {
            .inbound_port = (uint16_t) SINGCLI_DEFAULT_INBOUND_PORT,
            .inbound_type = INBOUND_MIXED,
        },
    };
    return config;
}

ConfigStatus config_check(const Buffer *buf) {
    if (buf == nullptr) {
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
    if (yyjson_get_uint(ver_val) != SINGCLI_CONFIG_SCHEMA_VERSION) {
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

    // 校验 custom 子对象及其必填字段（inbound_port 为 1~65535，inbound_type 为已知类型）
    yyjson_val *custom_val = yyjson_obj_get(root, "custom");
    if (!yyjson_is_obj(custom_val)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *port_val = yyjson_obj_get(custom_val, "inbound_port");
    if (!yyjson_is_uint(port_val)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }
    const uint64_t port = yyjson_get_uint(port_val);
    if (port == 0 || port > 65535U) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_val *in_type_val = yyjson_obj_get(custom_val, "inbound_type");
    InboundType in_type = INBOUND_MIXED;
    if (!yyjson_is_str(in_type_val) || !inbound_type_from_str(yyjson_get_str(in_type_val), &in_type)) {
        yyjson_doc_free(doc);
        return CONFIG_ERR_INVALID_STRUCTURE;
    }

    yyjson_doc_free(doc);
    return CONFIG_OK;
}

ConfigStatus config_load(SingcliConfig *config, const Buffer *buf) {
    if (config == nullptr) {
        return CONFIG_ERR_NULL_POINTER;
    }

    // 先统一由 config_check 完成全部语法、版本与字段校验
    const ConfigStatus status = config_check(buf);
    if (status != CONFIG_OK) {
        return status;
    }

    yyjson_doc *doc = yyjson_read((const char *) buf->data, buf->size, 0);
    if (doc == nullptr) {
        return CONFIG_ERR_OUT_OF_MEMORY;
    }

    yyjson_val *root = yyjson_doc_get_root(doc);
    yyjson_val *sub_val = yyjson_obj_get(root, "subscription");
    yyjson_val *custom_val = yyjson_obj_get(root, "custom");

    SubscriptionType sub_type = SUB_NONE;
    (void) subscription_type_from_str(yyjson_get_str(yyjson_obj_get(sub_val, "type")), &sub_type);

    InboundType inbound_type = INBOUND_MIXED;
    (void) inbound_type_from_str(yyjson_get_str(yyjson_obj_get(custom_val, "inbound_type")), &inbound_type);

    yyjson_val *loc_val = yyjson_obj_get(sub_val, "location");
    char *new_location = nullptr;
    if (yyjson_is_str(loc_val)) {
        new_location = strdup(yyjson_get_str(loc_val));
        if (new_location == nullptr) {
            yyjson_doc_free(doc);
            return CONFIG_ERR_OUT_OF_MEMORY;
        }
    }

    const uint32_t version = (uint32_t) yyjson_get_uint(yyjson_obj_get(root, "schema_version"));
    const int64_t updated_at = yyjson_get_sint(yyjson_obj_get(sub_val, "updated_at"));
    const uint16_t inbound_port = (uint16_t) yyjson_get_uint(yyjson_obj_get(custom_val, "inbound_port"));
    yyjson_doc_free(doc);

    // 全部就绪后释放旧 location 并原子性替换结构体内容
    free(config->subscription.location);
    config->schema_version = version;
    config->subscription.type = sub_type;
    config->subscription.location = new_location;
    config->subscription.updated_at = updated_at;
    config->custom.inbound_port = inbound_port;
    config->custom.inbound_type = inbound_type;
    return CONFIG_OK;
}

ConfigStatus config_save(const SingcliConfig *config, Buffer *buf) {
    if (config == nullptr || buf == nullptr) {
        return CONFIG_ERR_NULL_POINTER;
    }

    if (config->schema_version != SINGCLI_CONFIG_SCHEMA_VERSION) {
        return CONFIG_ERR_UNSUPPORTED_VERSION;
    }

    const char *sub_type_str = subscription_type_to_str(config->subscription.type);
    const char *in_type_str = inbound_type_to_str(config->custom.inbound_type);
    if (sub_type_str == nullptr || in_type_str == nullptr || config->custom.inbound_port == 0) {
        return CONFIG_ERR_INVALID_ARG;
    }

    yyjson_mut_doc *mut_doc = yyjson_mut_doc_new(nullptr);
    if (mut_doc == nullptr) {
        return CONFIG_ERR_OUT_OF_MEMORY;
    }

    yyjson_mut_val *root = yyjson_mut_obj(mut_doc);
    yyjson_mut_val *sub = yyjson_mut_obj(mut_doc);
    yyjson_mut_val *custom = yyjson_mut_obj(mut_doc);
    if (root == nullptr || sub == nullptr || custom == nullptr) {
        yyjson_mut_doc_free(mut_doc);
        return CONFIG_ERR_OUT_OF_MEMORY;
    }
    yyjson_mut_doc_set_root(mut_doc, root);

    // location 为 nullptr 时序列化为 JSON null，否则序列化为字符串
    const bool loc_ok = (config->subscription.location != nullptr)
                        ? yyjson_mut_obj_add_str(mut_doc, sub, "location", config->subscription.location)
                        : yyjson_mut_obj_add_null(mut_doc, sub, "location");

    if (!yyjson_mut_obj_add_uint(mut_doc, root, "schema_version", config->schema_version)
        || !yyjson_mut_obj_add_str(mut_doc, sub, "type", sub_type_str)
        || !loc_ok
        || !yyjson_mut_obj_add_sint(mut_doc, sub, "updated_at", config->subscription.updated_at)
        || !yyjson_mut_obj_add_val(mut_doc, root, "subscription", sub)
        || !yyjson_mut_obj_add_uint(mut_doc, custom, "inbound_port", config->custom.inbound_port)
        || !yyjson_mut_obj_add_str(mut_doc, custom, "inbound_type", in_type_str)
        || !yyjson_mut_obj_add_val(mut_doc, root, "custom", custom)) {
        yyjson_mut_doc_free(mut_doc);
        return CONFIG_ERR_OUT_OF_MEMORY;
    }

    size_t out_len = 0;
    char *json_str = yyjson_mut_write_opts(mut_doc, YYJSON_WRITE_PRETTY_TWO_SPACES, nullptr, &out_len, nullptr);
    yyjson_mut_doc_free(mut_doc);
    if (json_str == nullptr) {
        return CONFIG_ERR_OUT_OF_MEMORY;
    }

    // 先校验长度上限并提前扩容，确保失败时原 buf 内容与 size 不变
    if (out_len > BUFFER_MAX_CAPACITY) {
        free(json_str);
        return CONFIG_ERR_BUFFER;
    }

    const BufferStatus ext_status = buffer_extend(buf, out_len);
    if (ext_status != BUF_OK) {
        free(json_str);
        return (ext_status == BUF_ERR_OUT_OF_MEMORY) ? CONFIG_ERR_OUT_OF_MEMORY : CONFIG_ERR_BUFFER;
    }

    if (out_len > 0) {
        memcpy(buf->data, json_str, out_len);
    }
    buf->size = out_len;
    free(json_str);
    return CONFIG_OK;
}
