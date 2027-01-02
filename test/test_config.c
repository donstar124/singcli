#include "config/config.h"
#include "mem.h"
#include "test_common.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief 辅助函数：根据 C 字符串内容构造 Buffer。
 *
 * @param s 以 '\0' 结尾的源字符串。
 * @return 初始化并填充完成的 Buffer（调用方负责调用 buffer_destroy()）。
 */
static Buffer make_buffer_from_str(const char *s) {
    const size_t len = strlen(s);
    Buffer buf = buffer_new(len > 0 ? len : 16);
    if (len > 0) {
        (void) buffer_append(&buf, (const unsigned char *) s, len);
    }
    return buf;
}

/**
 * @brief 测试 config_init() 的默认初始化值。
 *
 * 验证 schema_version 等于 SINGCLI_CONFIG_SCHEMA_VERSION，且 subscription 处于空初始态。
 */
static void test_config_init(void) {
    const SingcliConfig cfg = config_init();
    TEST_ASSERT_EQ(cfg.schema_version, (uint32_t) SINGCLI_CONFIG_SCHEMA_VERSION);
    TEST_ASSERT_EQ(cfg.subscription.type, (SubscriptionType) SUB_NONE);
    TEST_ASSERT(cfg.subscription.location == nullptr);
    TEST_ASSERT_EQ(cfg.subscription.updated_at, (int64_t) 0);
}

/**
 * @brief 测试 config_save() 与 config_load() 的完整往返序列化与反序列化。
 *
 * 分别验证默认空订阅（location 为 null）、本地订阅与远程订阅在 save -> load 后字段完全一致，
 * 并验证覆盖写入已有内容的缓冲区时不会拼接旧数据。
 */
static void test_config_save_and_load_roundtrip(void) {
    // 1. 默认配置（SUB_NONE + location == nullptr）往返
    const SingcliConfig def_cfg = config_init();
    Buffer buf = make_buffer_from_str("stale content that must be overwritten");
    TEST_ASSERT_EQ(config_save(&def_cfg, &buf), CONFIG_OK);

    char *json_text = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT(json_text != nullptr);
    TEST_ASSERT(strstr(json_text, "\"type\": \"none\"") != nullptr);
    TEST_ASSERT(strstr(json_text, "\"location\": null") != nullptr);
    TEST_ASSERT(strstr(json_text, "stale content") == nullptr);
    free(json_text);

    SingcliConfig loaded = config_init();
    TEST_ASSERT_EQ(config_load(&loaded, &buf), CONFIG_OK);
    TEST_ASSERT_EQ(loaded.schema_version, (uint32_t) SINGCLI_CONFIG_SCHEMA_VERSION);
    TEST_ASSERT_EQ(loaded.subscription.type, (SubscriptionType) SUB_NONE);
    TEST_ASSERT(loaded.subscription.location == nullptr);
    TEST_ASSERT_EQ(loaded.subscription.updated_at, (int64_t) 0);

    // 2. 远程订阅往返
    SingcliConfig remote_cfg = config_init();
    remote_cfg.subscription.type = SUB_REMOTE;
    remote_cfg.subscription.location = "https://example.com/sub.json?token=abc";
    remote_cfg.subscription.updated_at = 1767350000;

    TEST_ASSERT_EQ(config_save(&remote_cfg, &buf), CONFIG_OK);
    TEST_ASSERT_EQ(config_load(&loaded, &buf), CONFIG_OK);
    TEST_ASSERT_EQ(loaded.subscription.type, (SubscriptionType) SUB_REMOTE);
    TEST_ASSERT_STR_EQ(loaded.subscription.location, "https://example.com/sub.json?token=abc");
    TEST_ASSERT_EQ(loaded.subscription.updated_at, (int64_t) 1767350000);

    // 3. 本地订阅覆盖加载（自动释放上一次的 location 堆内存）
    SingcliConfig local_cfg = config_init();
    local_cfg.subscription.type = SUB_LOCAL;
    local_cfg.subscription.location = "/home/user/my.json";
    local_cfg.subscription.updated_at = 1767360000;

    TEST_ASSERT_EQ(config_save(&local_cfg, &buf), CONFIG_OK);
    TEST_ASSERT_EQ(config_load(&loaded, &buf), CONFIG_OK);
    TEST_ASSERT_EQ(loaded.subscription.type, (SubscriptionType) SUB_LOCAL);
    TEST_ASSERT_STR_EQ(loaded.subscription.location, "/home/user/my.json");
    TEST_ASSERT_EQ(loaded.subscription.updated_at, (int64_t) 1767360000);

    free(loaded.subscription.location);
    buffer_destroy(&buf);
}

/**
 * @brief 测试 config_load() 的错误校验与强异常安全保证。
 *
 * 验证空指针、空缓冲、语法错误、版本不匹配、非法结构与未知类型均返回对应错误码，且失败时不破坏原 config。
 */
static void test_config_load_errors(void) {
    SingcliConfig cfg = config_init();
    Buffer initial = make_buffer_from_str(
        "{\"schema_version\":1,\"subscription\":{\"type\":\"remote\",\"location\":\"https://keep.me\",\"updated_at\":42}}");
    TEST_ASSERT_EQ(config_load(&cfg, &initial), CONFIG_OK);
    buffer_destroy(&initial);

    // 空指针与空缓冲
    TEST_ASSERT_EQ(config_load(nullptr, nullptr), CONFIG_ERR_NULL_POINTER);
    Buffer empty = buffer_new(16);
    TEST_ASSERT_EQ(config_load(&cfg, &empty), CONFIG_ERR_EMPTY);
    buffer_destroy(&empty);

    // 语法错误
    Buffer bad_syntax = make_buffer_from_str("{invalid");
    TEST_ASSERT_EQ(config_load(&cfg, &bad_syntax), CONFIG_ERR_SYNTAX);
    buffer_destroy(&bad_syntax);

    // 不支持的 schema_version
    Buffer bad_ver = make_buffer_from_str(
        "{\"schema_version\":2,\"subscription\":{\"type\":\"none\",\"location\":null,\"updated_at\":0}}");
    TEST_ASSERT_EQ(config_load(&cfg, &bad_ver), CONFIG_ERR_UNSUPPORTED_VERSION);
    buffer_destroy(&bad_ver);

    // 各类结构错误（非对象根、缺字段、类型不对、未知订阅类型）
    const char *bad_structures[] = {
        "[]",
        "{\"schema_version\":\"1\",\"subscription\":{\"type\":\"none\",\"location\":null,\"updated_at\":0}}",
        "{\"schema_version\":1}",
        "{\"schema_version\":1,\"subscription\":{\"type\":\"ftp\",\"location\":null,\"updated_at\":0}}",
        "{\"schema_version\":1,\"subscription\":{\"type\":\"local\",\"location\":123,\"updated_at\":0}}",
        "{\"schema_version\":1,\"subscription\":{\"type\":\"local\",\"location\":null,\"updated_at\":\"now\"}}",
    };
    const size_t count = sizeof(bad_structures) / sizeof(bad_structures[0]);
    for (size_t i = 0; i < count; i++) {
        Buffer bad = make_buffer_from_str(bad_structures[i]);
        TEST_ASSERT_EQ(config_load(&cfg, &bad), CONFIG_ERR_INVALID_STRUCTURE);
        buffer_destroy(&bad);
    }

    // 所有失败路径结束后，原 cfg 内容应完好无损
    TEST_ASSERT_EQ(cfg.subscription.type, (SubscriptionType) SUB_REMOTE);
    TEST_ASSERT_STR_EQ(cfg.subscription.location, "https://keep.me");
    TEST_ASSERT_EQ(cfg.subscription.updated_at, (int64_t) 42);

    free(cfg.subscription.location);
}

/**
 * @brief 测试 config_save() 的参数校验与错误保护。
 *
 * 验证空指针、非法 schema_version、非法 SubscriptionType 返回对应错误码，且失败时不破坏原 buf。
 */
static void test_config_save_errors(void) {
    SingcliConfig cfg = config_init();
    Buffer buf = make_buffer_from_str("preserve");

    TEST_ASSERT_EQ(config_save(nullptr, &buf), CONFIG_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(config_save(&cfg, nullptr), CONFIG_ERR_NULL_POINTER);

    cfg.schema_version = 99;
    TEST_ASSERT_EQ(config_save(&cfg, &buf), CONFIG_ERR_UNSUPPORTED_VERSION);

    cfg.schema_version = SINGCLI_CONFIG_SCHEMA_VERSION;
    cfg.subscription.type = (SubscriptionType) 99;
    TEST_ASSERT_EQ(config_save(&cfg, &buf), CONFIG_ERR_INVALID_ARG);

    // 失败后原 buf 内容应保持不变
    char *text = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(text, "preserve");
    free(text);
    buffer_destroy(&buf);
}

/**
 * @brief 测试 config_check() 的语法、版本与结构校验能力。
 *
 * 验证合法配置返回 CONFIG_OK，空指针、空缓冲、纯空白、语法错误、版本不匹配及各类结构错误返回对应状态码。
 */
static void test_config_check(void) {
    TEST_ASSERT_EQ(config_check(nullptr), CONFIG_ERR_NULL_POINTER);

    Buffer empty = buffer_new(16);
    TEST_ASSERT_EQ(config_check(&empty), CONFIG_ERR_EMPTY);
    buffer_destroy(&empty);

    Buffer ws = make_buffer_from_str("  \t\n ");
    TEST_ASSERT_EQ(config_check(&ws), CONFIG_ERR_EMPTY);
    buffer_destroy(&ws);

    Buffer bad_syntax = make_buffer_from_str("{invalid");
    TEST_ASSERT_EQ(config_check(&bad_syntax), CONFIG_ERR_SYNTAX);
    buffer_destroy(&bad_syntax);

    Buffer bad_ver = make_buffer_from_str(
        "{\"schema_version\":99,\"subscription\":{\"type\":\"none\",\"location\":null,\"updated_at\":0}}");
    TEST_ASSERT_EQ(config_check(&bad_ver), CONFIG_ERR_UNSUPPORTED_VERSION);
    buffer_destroy(&bad_ver);

    Buffer bad_struct = make_buffer_from_str(
        "{\"schema_version\":1,\"subscription\":{\"type\":\"unknown\",\"location\":null,\"updated_at\":0}}");
    TEST_ASSERT_EQ(config_check(&bad_struct), CONFIG_ERR_INVALID_STRUCTURE);
    buffer_destroy(&bad_struct);

    Buffer valid = make_buffer_from_str(
        "{\"schema_version\":1,\"subscription\":{\"type\":\"remote\",\"location\":\"https://example.com\",\"updated_at\":1767350000}}");
    TEST_ASSERT_EQ(config_check(&valid), CONFIG_OK);
    buffer_destroy(&valid);
}

int main(void) {
    RUN_TEST(test_config_init);
    RUN_TEST(test_config_check);
    RUN_TEST(test_config_save_and_load_roundtrip);
    RUN_TEST(test_config_load_errors);
    RUN_TEST(test_config_save_errors);
    TEST_SUMMARY();
}
