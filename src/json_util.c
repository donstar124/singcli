#include "json_util.h"
#include "yyjson.h"
#include <stdio.h>
#include <string.h>

// typedef enum {
//     JSON_OK = 0,
//     JSON_ERR_NULL_POINTER = -1,
//     JSON_ERR_EMPTY = -2,
//     JSON_ERR_SYNTAX = -3,
//     JSON_ERR_OUT_OF_MEMORY = -4,
// } JsonStatus;

/*
 * 辅助函数：若 err_out 非空，则将错误文本追加写入 err_out。
 */
static void append_error_message(Buffer *err_out, const char *msg) {
    if (err_out == nullptr || msg == nullptr) {
        return;
    }
    (void) buffer_append(err_out, (const unsigned char *) msg, strlen(msg));
}

/*
 * 使用 yyjson 对 config 缓冲区做轻量 JSON 语法校验（兼容注释、尾随逗号与 UTF-8 BOM）。
 */
JsonStatus validate_json_syntax(const Buffer *config, Buffer *err_out) {
    if (config == nullptr) {
        append_error_message(err_out, "invalid argument: config is null");
        return JSON_ERR_NULL_POINTER;
    }

    if (config->data == nullptr || config->size == 0) {
        append_error_message(err_out, "empty json input");
        return JSON_ERR_EMPTY;
    }

    // 启用 sing-box 配置常见的 JSONC 特性（不开启 YYJSON_READ_INSITU，确保不修改 config->data）
    const yyjson_read_flag flags = YYJSON_READ_ALLOW_COMMENTS
                                   | YYJSON_READ_ALLOW_TRAILING_COMMAS
                                   | YYJSON_READ_ALLOW_BOM;

    yyjson_read_err err = {0};
    // yyjson_read_opts 未设置 YYJSON_READ_INSITU 时保证只读，此处仅去除 const 以匹配其接口签名
    yyjson_doc *doc = yyjson_read_opts((char *) config->data, config->size, flags, nullptr, &err);
    if (doc == nullptr) {
        char msg_buf[256];
        const char *detail = (err.msg != nullptr) ? err.msg : "unknown error";
        const int written = snprintf(msg_buf, sizeof(msg_buf),
                                     "json syntax error at byte %zu: %s", err.pos, detail);
        if (written > 0) {
            append_error_message(err_out, msg_buf);
        }

        if (err.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            return JSON_ERR_OUT_OF_MEMORY;
        }
        if (err.code == YYJSON_READ_ERROR_EMPTY_CONTENT) {
            return JSON_ERR_EMPTY;
        }
        return JSON_ERR_SYNTAX;
    }

    // 仅做语法校验，解析成功后立即释放文档树
    yyjson_doc_free(doc);
    return JSON_OK;
}
