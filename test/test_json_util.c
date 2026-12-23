#include "json_util.h"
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
 * @brief 测试 validate_json_syntax() 的空指针与空输入处理。
 *
 * 验证 nullptr 返回 JSON_ERR_NULL_POINTER，空缓冲区和纯空白内容返回 JSON_ERR_EMPTY。
 */
static void test_validate_json_syntax_invalid_and_empty(void) {
    Buffer err = buffer_new(64);
    TEST_ASSERT_EQ(validate_json_syntax(nullptr, &err), JSON_ERR_NULL_POINTER);
    TEST_ASSERT(buffer_size(&err) > 0);
    buffer_destroy(&err);

    TEST_ASSERT_EQ(validate_json_syntax(nullptr, nullptr), JSON_ERR_NULL_POINTER);

    // 未写入数据的缓冲区与未分配 data 的空缓冲区均应返回 JSON_ERR_EMPTY
    Buffer empty = buffer_new(16);
    TEST_ASSERT_EQ(validate_json_syntax(&empty, nullptr), JSON_ERR_EMPTY);
    buffer_destroy(&empty);

    Buffer zero = buffer_new(0);
    TEST_ASSERT_EQ(validate_json_syntax(&zero, nullptr), JSON_ERR_EMPTY);

    // 仅含空白字符的输入应返回 JSON_ERR_EMPTY
    Buffer ws = make_buffer_from_str("  \t\r\n  ");
    TEST_ASSERT_EQ(validate_json_syntax(&ws, nullptr), JSON_ERR_EMPTY);
    buffer_destroy(&ws);
}

/**
 * @brief 测试 validate_json_syntax() 对标准 JSON 与 JSONC 的支持。
 *
 * 验证标准对象、数组以及带单行/多行注释和尾随逗号的配置均返回 JSON_OK。
 */
static void test_validate_json_syntax_valid_and_jsonc(void) {
    Buffer plain = make_buffer_from_str("{\"log\":{\"level\":\"info\"},\"outbounds\":[{\"type\":\"direct\"}]}");
    TEST_ASSERT_EQ(validate_json_syntax(&plain, nullptr), JSON_OK);
    buffer_destroy(&plain);

    const char *jsonc =
        "// 单行注释\n"
        "{\n"
        "  /* 多行注释 */\n"
        "  \"inbounds\": [],\n"
        "  \"outbounds\": [{\"type\": \"direct\",},],\n"
        "}\n";
    Buffer with_comments = make_buffer_from_str(jsonc);
    TEST_ASSERT_EQ(validate_json_syntax(&with_comments, nullptr), JSON_OK);
    buffer_destroy(&with_comments);
}

/**
 * @brief 测试 validate_json_syntax() 对非法语法与 UTF-8 BOM 的拦截。
 *
 * 验证坏语法返回 JSON_ERR_SYNTAX 并向 err_out 写入出错位置，且带 UTF-8 BOM 的输入同样返回 JSON_ERR_SYNTAX。
 */
static void test_validate_json_syntax_errors_and_bom(void) {
    Buffer bad = make_buffer_from_str("{\"a\": [1, 2, }");
    Buffer err = buffer_new(64);
    TEST_ASSERT_EQ(validate_json_syntax(&bad, &err), JSON_ERR_SYNTAX);

    char *msg = buffer_get(&err, 0, buffer_size(&err));
    TEST_ASSERT(msg != nullptr);
    TEST_ASSERT(strstr(msg, "json syntax error at byte") != nullptr);
    free(msg);
    buffer_destroy(&err);
    buffer_destroy(&bad);

    // 与 sing-box 行为保持一致：不支持带 UTF-8 BOM 的配置
    const unsigned char bom_json[] = {0xEF, 0xBB, 0xBF, '{', '}'};
    Buffer bom = buffer_new(sizeof(bom_json));
    TEST_ASSERT_EQ(buffer_append(&bom, bom_json, sizeof(bom_json)), BUF_OK);
    TEST_ASSERT_EQ(validate_json_syntax(&bom, nullptr), JSON_ERR_SYNTAX);
    buffer_destroy(&bom);
}

/**
 * @brief 测试 validate_sing_box_config() 的空指针与空缓冲参数校验。
 *
 * 验证 nullptr 返回 JSON_ERR_NULL_POINTER，空缓冲区返回 JSON_ERR_EMPTY。
 */
static void test_validate_sing_box_config_invalid_and_empty(void) {
    TEST_ASSERT_EQ(validate_sing_box_config(nullptr, nullptr), JSON_ERR_NULL_POINTER);

    Buffer empty = buffer_new(16);
    TEST_ASSERT_EQ(validate_sing_box_config(&empty, nullptr), JSON_ERR_EMPTY);
    buffer_destroy(&empty);
}

/**
 * @brief 测试 validate_sing_box_config() 调用外部 sing-box 的校验链路。
 *
 * 验证合法配置与大配置（>64 KiB，防管道死锁）返回 JSON_OK，协议错误返回 JSON_ERR_CHECK_FAILED 并捕获 stderr。
 */
static void test_validate_sing_box_config_valid_and_invalid(void) {
    // 合法配置应返回 JSON_OK
    Buffer ok = make_buffer_from_str(
        "{\"log\":{\"level\":\"info\"},\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}");
    Buffer err = buffer_new(64);
    TEST_ASSERT_EQ(validate_sing_box_config(&ok, &err), JSON_OK);
    buffer_destroy(&err);
    buffer_destroy(&ok);

    // 语法合法但 outbound 类型无效时应返回 JSON_ERR_CHECK_FAILED，并在 err_out 中保留诊断信息
    Buffer bad = make_buffer_from_str("{\"outbounds\":[{\"type\":\"not-a-real-outbound\"}]}");
    err = buffer_new(64);
    TEST_ASSERT_EQ(validate_sing_box_config(&bad, &err), JSON_ERR_CHECK_FAILED);

    char *msg = buffer_get(&err, 0, buffer_size(&err));
    TEST_ASSERT(msg != nullptr);
    TEST_ASSERT(strstr(msg, "not-a-real-outbound") != nullptr);
    free(msg);
    buffer_destroy(&err);
    buffer_destroy(&bad);

    // 构造约 100 KiB 配置（超过 Linux 默认 64 KiB 管道缓冲区），验证非阻塞 poll 读写不会死锁
    Buffer big = buffer_new(128 * 1024);
    const char *prefix = "{\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}\n// ";
    TEST_ASSERT_EQ(buffer_append(&big, (const unsigned char *) prefix, strlen(prefix)), BUF_OK);
    unsigned char pad[1024];
    memset(pad, 'a', sizeof(pad));
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_EQ(buffer_append(&big, pad, sizeof(pad)), BUF_OK);
    }
    TEST_ASSERT_EQ(validate_sing_box_config(&big, nullptr), JSON_OK);
    buffer_destroy(&big);
}

/**
 * @brief 测试 PATH 中找不到 sing-box 时的错误区分。
 *
 * 临时清空 PATH 后调用 validate_sing_box_config()，应精确返回 JSON_ERR_EXEC 而非 JSON_ERR_CHECK_FAILED。
 */
static void test_validate_sing_box_config_missing_binary(void) {
    const char *old_path = getenv("PATH");
    char *saved_path = old_path ? strdup(old_path) : nullptr;
    setenv("PATH", "", 1);

    Buffer cfg = make_buffer_from_str("{}");
    Buffer err = buffer_new(64);
    const JsonStatus rc = validate_sing_box_config(&cfg, &err);

    // 无论断言结果如何，先恢复 PATH 避免污染后续用例
    if (saved_path != nullptr) {
        setenv("PATH", saved_path, 1);
        free(saved_path);
    } else {
        unsetenv("PATH");
    }

    TEST_ASSERT_EQ(rc, JSON_ERR_EXEC);
    char *msg = buffer_get(&err, 0, buffer_size(&err));
    TEST_ASSERT(msg != nullptr);
    TEST_ASSERT(strstr(msg, "failed to execute sing-box") != nullptr);
    free(msg);
    buffer_destroy(&err);
    buffer_destroy(&cfg);
}

/**
 * @brief 测试 check_sing_box_config() 的顶层结构检查。
 *
 * 验证空对象 {}、非对象根 []、缺失或空的 inbounds / outbounds 数组均被拦截并返回 JSON_ERR_INVALID_STRUCTURE。
 */
static void test_check_sing_box_config_structure_checks(void) {
    const char *invalid_cases[] = {
        "{}",
        "[]",
        "{\"inbounds\":[],\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}",
        "{\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}",
        "{\"inbounds\":[{\"type\":\"mixed\",\"tag\":\"mixed-in\",\"listen\":\"127.0.0.1\",\"listen_port\":7890}]}",
        "{\"inbounds\":[{\"type\":\"mixed\",\"tag\":\"mixed-in\",\"listen\":\"127.0.0.1\",\"listen_port\":7890}],\"outbounds\":[]}",
    };

    const size_t case_count = sizeof(invalid_cases) / sizeof(invalid_cases[0]);
    for (size_t i = 0; i < case_count; i++) {
        Buffer cfg = make_buffer_from_str(invalid_cases[i]);
        Buffer err = buffer_new(64);
        const JsonStatus rc = check_sing_box_config(&cfg, &err);
        TEST_ASSERT_EQ(rc, JSON_ERR_INVALID_STRUCTURE);
        TEST_ASSERT(buffer_size(&err) > 0);
        buffer_destroy(&err);
        buffer_destroy(&cfg);
    }
}

/**
 * @brief 测试 check_sing_box_config() 的完整校验流程。
 *
 * 依次验证语法错误（JSON_ERR_SYNTAX）、结构完整但协议非法（JSON_ERR_CHECK_FAILED）以及完整合法配置（JSON_OK）。
 */
static void test_check_sing_box_config_full_pipeline(void) {
    // 1. 语法错误在 yyjson 阶段即应拦截
    Buffer bad_syntax = make_buffer_from_str("{\"inbounds\": [");
    TEST_ASSERT_EQ(check_sing_box_config(&bad_syntax, nullptr), JSON_ERR_SYNTAX);
    buffer_destroy(&bad_syntax);

    // 2. 结构满足但协议非法，由 sing-box check 拦截并返回 JSON_ERR_CHECK_FAILED
    Buffer bad_schema = make_buffer_from_str(
        "{\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":7890}],"
        "\"outbounds\":[{\"type\":\"bad-outbound\"}]}");
    Buffer err = buffer_new(64);
    TEST_ASSERT_EQ(check_sing_box_config(&bad_schema, &err), JSON_ERR_CHECK_FAILED);
    char *msg = buffer_get(&err, 0, buffer_size(&err));
    TEST_ASSERT(msg != nullptr);
    TEST_ASSERT(strstr(msg, "bad-outbound") != nullptr);
    free(msg);
    buffer_destroy(&err);
    buffer_destroy(&bad_schema);

    // 3. 完整合法配置（含 JSONC 注释与尾随逗号）应全部通过并返回 JSON_OK
    const char *valid_cfg =
        "// 完整可运行配置\n"
        "{\n"
        "  \"inbounds\": [{\"type\": \"mixed\", \"tag\": \"mixed-in\", \"listen\": \"127.0.0.1\", \"listen_port\": 7890,}],\n"
        "  \"outbounds\": [{\"type\": \"direct\", \"tag\": \"direct\",}],\n"
        "}\n";
    Buffer ok = make_buffer_from_str(valid_cfg);
    TEST_ASSERT_EQ(check_sing_box_config(&ok, nullptr), JSON_OK);
    buffer_destroy(&ok);
}

/**
 * @brief 测试 remove_all_inbounds()。
 *
 * 验证清空已有 inbounds、无 inbounds 键时新增空数组 []、保留其他字段，以及非法参数/非对象根/语法错误保护。
 */
static void test_remove_all_inbounds(void) {
    // 1. 正常清空已有多个 inbounds，同时保留 outbounds 等其他字段
    Buffer cfg = make_buffer_from_str(
        "{\"log\":{\"level\":\"info\"},"
        "\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":7890},"
        "{\"type\":\"socks\",\"listen\":\"127.0.0.1\",\"listen_port\":1080}],"
        "\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}");
    TEST_ASSERT_EQ(remove_all_inbounds(&cfg, nullptr), JSON_OK);
    // 清空后仍能通过 sing-box check，但 check_sing_box_config 会因 inbounds 为空拦截
    TEST_ASSERT_EQ(validate_sing_box_config(&cfg, nullptr), JSON_OK);
    TEST_ASSERT_EQ(check_sing_box_config(&cfg, nullptr), JSON_ERR_INVALID_STRUCTURE);

    char *out_str = buffer_get(&cfg, 0, buffer_size(&cfg));
    TEST_ASSERT(out_str != nullptr);
    TEST_ASSERT(strstr(out_str, "\"inbounds\": []") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"direct\"") != nullptr);
    TEST_ASSERT(strstr(out_str, "7890") == nullptr);
    free(out_str);
    buffer_destroy(&cfg);

    // 2. 原配置不含 inbounds 键时，应新增 "inbounds": []
    Buffer no_in = make_buffer_from_str("{\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}");
    TEST_ASSERT_EQ(remove_all_inbounds(&no_in, nullptr), JSON_OK);
    out_str = buffer_get(&no_in, 0, buffer_size(&no_in));
    TEST_ASSERT(out_str != nullptr);
    TEST_ASSERT(strstr(out_str, "\"inbounds\": []") != nullptr);
    free(out_str);
    buffer_destroy(&no_in);

    // 3. 错误路径：nullptr、空缓冲、非对象根、语法错误（失败时原缓冲不变）
    TEST_ASSERT_EQ(remove_all_inbounds(nullptr, nullptr), JSON_ERR_NULL_POINTER);

    Buffer empty = buffer_new(16);
    TEST_ASSERT_EQ(remove_all_inbounds(&empty, nullptr), JSON_ERR_EMPTY);
    buffer_destroy(&empty);

    Buffer arr_root = make_buffer_from_str("[1, 2]");
    TEST_ASSERT_EQ(remove_all_inbounds(&arr_root, nullptr), JSON_ERR_INVALID_STRUCTURE);
    out_str = buffer_get(&arr_root, 0, buffer_size(&arr_root));
    TEST_ASSERT_STR_EQ(out_str, "[1, 2]");
    free(out_str);
    buffer_destroy(&arr_root);

    Buffer bad_json = make_buffer_from_str("{invalid");
    TEST_ASSERT_EQ(remove_all_inbounds(&bad_json, nullptr), JSON_ERR_SYNTAX);
    out_str = buffer_get(&bad_json, 0, buffer_size(&bad_json));
    TEST_ASSERT_STR_EQ(out_str, "{invalid");
    free(out_str);
    buffer_destroy(&bad_json);
}

/**
 * @brief 测试 add_system_inbound() 与 remove_all_inbounds() 的联动及边界校验。
 *
 * 验证在无 inbounds / 空 inbounds / 已有 inbounds 配置中追加 mixed、http、socks 本地代理，
 * 验证生成配置通过 check_sing_box_config()，并校验 port == 0、非法枚举值及非数组 inbounds 等错误路径。
 */
static void test_add_system_inbound(void) {
    // 1. 先清空再添加 mixed 与 socks 两个本地端口，最终配置应能通过完整 sing-box 校验
    Buffer cfg = make_buffer_from_str(
        "{\"inbounds\":[{\"type\":\"http\",\"listen\":\"0.0.0.0\",\"listen_port\":8080}],"
        "\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}");
    TEST_ASSERT_EQ(remove_all_inbounds(&cfg, nullptr), JSON_OK);
    TEST_ASSERT_EQ(add_system_inbound(&cfg, INBOUND_MIXED, 7890, nullptr), JSON_OK);
    TEST_ASSERT_EQ(add_system_inbound(&cfg, INBOUND_SOCKS, 1080, nullptr), JSON_OK);
    TEST_ASSERT_EQ(check_sing_box_config(&cfg, nullptr), JSON_OK);

    char *out_str = buffer_get(&cfg, 0, buffer_size(&cfg));
    TEST_ASSERT(out_str != nullptr);
    TEST_ASSERT(strstr(out_str, "\"type\": \"mixed\"") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"listen\": \"127.0.0.1\"") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"listen_port\": 7890") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"type\": \"socks\"") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"listen_port\": 1080") != nullptr);
    TEST_ASSERT(strstr(out_str, "8080") == nullptr);
    free(out_str);
    buffer_destroy(&cfg);

    // 2. 原配置不含 inbounds 键时，应自动创建数组并添加 http 入站
    Buffer no_in = make_buffer_from_str("{\"outbounds\":[{\"type\":\"direct\",\"tag\":\"direct\"}]}");
    TEST_ASSERT_EQ(add_system_inbound(&no_in, INBOUND_HTTP, 8081, nullptr), JSON_OK);
    TEST_ASSERT_EQ(check_sing_box_config(&no_in, nullptr), JSON_OK);
    out_str = buffer_get(&no_in, 0, buffer_size(&no_in));
    TEST_ASSERT(out_str != nullptr);
    TEST_ASSERT(strstr(out_str, "\"type\": \"http\"") != nullptr);
    TEST_ASSERT(strstr(out_str, "\"listen_port\": 8081") != nullptr);
    free(out_str);
    buffer_destroy(&no_in);

    // 3. 错误参数与结构保护：port == 0、非法枚举、nullptr、inbounds 非数组
    Buffer valid = make_buffer_from_str("{\"inbounds\":[],\"outbounds\":[{\"type\":\"direct\"}]}");
    TEST_ASSERT_EQ(add_system_inbound(&valid, INBOUND_MIXED, 0, nullptr), JSON_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(add_system_inbound(&valid, (InboundType) 99, 7890, nullptr), JSON_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(add_system_inbound(nullptr, INBOUND_MIXED, 7890, nullptr), JSON_ERR_NULL_POINTER);
    buffer_destroy(&valid);

    Buffer bad_in = make_buffer_from_str("{\"inbounds\":{},\"outbounds\":[{\"type\":\"direct\"}]}");
    TEST_ASSERT_EQ(add_system_inbound(&bad_in, INBOUND_MIXED, 7890, nullptr), JSON_ERR_INVALID_STRUCTURE);
    out_str = buffer_get(&bad_in, 0, buffer_size(&bad_in));
    TEST_ASSERT_STR_EQ(out_str, "{\"inbounds\":{},\"outbounds\":[{\"type\":\"direct\"}]}");
    free(out_str);
    buffer_destroy(&bad_in);
}

int main(void) {
    RUN_TEST(test_validate_json_syntax_invalid_and_empty);
    RUN_TEST(test_validate_json_syntax_valid_and_jsonc);
    RUN_TEST(test_validate_json_syntax_errors_and_bom);
    RUN_TEST(test_validate_sing_box_config_invalid_and_empty);
    RUN_TEST(test_validate_sing_box_config_valid_and_invalid);
    RUN_TEST(test_validate_sing_box_config_missing_binary);
    RUN_TEST(test_check_sing_box_config_structure_checks);
    RUN_TEST(test_check_sing_box_config_full_pipeline);
    RUN_TEST(test_remove_all_inbounds);
    RUN_TEST(test_add_system_inbound);
    TEST_SUMMARY();
}
