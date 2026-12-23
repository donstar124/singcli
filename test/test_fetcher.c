#include "fetcher.h"
#include "mem.h"
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/**
 * @brief 辅助函数：按模板创建临时文件并写入指定内容。
 *
 * @param path_template mkstemp 路径模板（会被原地替换为实际路径）。
 * @param data          待写入的数据指针。
 * @param len           待写入的字节数。
 * @return 成功返回 0，失败返回 -1。
 */
static int create_temp_file(char *path_template, const void *data, const size_t len) {
    const int fd = mkstemp(path_template);
    if (fd < 0) {
        return -1;
    }

    FILE *fp = fdopen(fd, "wb");
    if (fp == nullptr) {
        close(fd);
        unlink(path_template);
        return -1;
    }

    if (len > 0 && fwrite(data, 1, len, fp) != len) {
        fclose(fp);
        unlink(path_template);
        return -1;
    }

    fclose(fp);
    return 0;
}

/**
 * @brief 测试 fetch_local_sing_box_config() 的空指针参数校验。
 *
 * path 或 buf 为 nullptr 时应返回 FETCH_ERR_NULL_POINTER。
 */
static void test_local_invalid_args(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT_EQ(fetch_local_sing_box_config(nullptr, &buf), FETCH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(fetch_local_sing_box_config("/tmp/nonexistent.json", nullptr), FETCH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(fetch_local_sing_box_config(nullptr, nullptr), FETCH_ERR_NULL_POINTER);
    buffer_destroy(&buf);
}

/**
 * @brief 测试读取不存在的本地文件。
 *
 * 应返回 FETCH_ERR_FILE_OPEN，且目标缓冲区保持为空。
 */
static void test_local_nonexistent_file(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT_EQ(fetch_local_sing_box_config("/tmp/definitely_not_existing_singcli_test_file.json", &buf), FETCH_ERR_FILE_OPEN);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);
    buffer_destroy(&buf);
}

/**
 * @brief 测试读取本地空文件。
 *
 * 应返回 FETCH_OK，且缓冲区写入长度为 0。
 */
static void test_local_empty_file(void) {
    char tmp_path[] = "/tmp/singcli_test_empty_XXXXXX";
    TEST_ASSERT_EQ(create_temp_file(tmp_path, "", 0), 0);

    Buffer buf = buffer_new(16);
    const FetcherStatus rc = fetch_local_sing_box_config(tmp_path, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);
    buffer_destroy(&buf);
}

/**
 * @brief 测试读取标准本地 JSON 配置文件。
 *
 * 验证返回 FETCH_OK，且写入缓冲区的字节长度与内容与原文件完全一致。
 */
static void test_local_json_file(void) {
    const char *json = "{\"log\":{\"level\":\"info\"},\"outbounds\":[{\"type\":\"direct\"}]}\n";
    const size_t json_len = strlen(json);

    char tmp_path[] = "/tmp/singcli_test_json_XXXXXX";
    TEST_ASSERT_EQ(create_temp_file(tmp_path, json, json_len), 0);

    Buffer buf = buffer_new(16);
    const FetcherStatus rc = fetch_local_sing_box_config(tmp_path, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), json_len);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, json);
    free(content);
    buffer_destroy(&buf);
}

/**
 * @brief 测试读取超过单次 4 KiB 分块大小的本地大文件（10 KiB）。
 *
 * 验证多轮 fread 分块读取、Buffer 自动扩容及完整字节一致性。
 */
static void test_local_multi_chunk_file(void) {
    // 10 KB 内容，验证跨 4 KB 分块读取与自动扩容
    const size_t total_len = 10 * 1024;
    unsigned char *payload = malloc(total_len);
    TEST_ASSERT(payload != nullptr);
    for (size_t i = 0; i < total_len; i++) {
        payload[i] = (unsigned char) ('a' + (i % 26));
    }

    char tmp_path[] = "/tmp/singcli_test_large_XXXXXX";
    const int created = create_temp_file(tmp_path, payload, total_len);
    if (created != 0) {
        free(payload);
        TEST_ASSERT_EQ(created, 0);
    }

    Buffer buf = buffer_new(64);
    const FetcherStatus rc = fetch_local_sing_box_config(tmp_path, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), total_len);
    TEST_ASSERT(memcmp(buf.data, payload, total_len) == 0);

    free(payload);
    buffer_destroy(&buf);
}

/**
 * @brief 测试本地文件读取超出 BUFFER_MAX_CAPACITY 上限。
 *
 * 缓冲区接近满载时再读取文件应触发上限保护并返回 FETCH_ERR_BUFFER。
 */
static void test_local_exceeds_buffer_max_capacity(void) {
    const char *extra = "0123456789abcdef";
    char tmp_path[] = "/tmp/singcli_test_overflow_XXXXXX";
    TEST_ASSERT_EQ(create_temp_file(tmp_path, extra, strlen(extra)), 0);

    // 预填充接近上限的缓冲区，再读取本地文件应触发扩容上限保护
    Buffer buf = buffer_new(BUFFER_MAX_CAPACITY);
    TEST_ASSERT(buf.data != nullptr);
    buf.size = BUFFER_MAX_CAPACITY - 4;

    const FetcherStatus rc = fetch_local_sing_box_config(tmp_path, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_ERR_BUFFER);
    buffer_destroy(&buf);
}

/**
 * @brief 测试 fetch_remote_sing_box_config() 的空指针参数校验。
 *
 * url 或 buf 为 nullptr 时应返回 FETCH_ERR_NULL_POINTER。
 */
static void test_remote_invalid_args(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT_EQ(fetch_remote_sing_box_config(nullptr, &buf), FETCH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(fetch_remote_sing_box_config("https://example.com", nullptr), FETCH_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(fetch_remote_sing_box_config(nullptr, nullptr), FETCH_ERR_NULL_POINTER);
    buffer_destroy(&buf);
}

/**
 * @brief 测试通过 file:// URL 离线拉取配置。
 *
 * 验证 libcurl 请求、buffer_write_callback 流式写入与 Buffer 内容完整性。
 */
static void test_remote_via_file_url(void) {
    // 使用 file:// URL 离线验证 libcurl 与 buffer_write_callback 的完整链路
    const char *json = "{\"inbounds\":[],\"outbounds\":[{\"type\":\"direct\"}]}";
    const size_t json_len = strlen(json);

    char tmp_path[] = "/tmp/singcli_test_curl_XXXXXX";
    TEST_ASSERT_EQ(create_temp_file(tmp_path, json, json_len), 0);

    char file_url[256];
    snprintf(file_url, sizeof(file_url), "file://%s", tmp_path);

    Buffer buf = buffer_new(16);
    const FetcherStatus rc = fetch_remote_sing_box_config(file_url, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), json_len);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, json);
    free(content);
    buffer_destroy(&buf);
}

/**
 * @brief 测试拉取不存在的 file:// URL。
 *
 * 应返回 FETCH_ERR_NETWORK，且目标缓冲区保持为空。
 */
static void test_remote_nonexistent_file_url(void) {
    Buffer buf = buffer_new(16);
    const FetcherStatus rc = fetch_remote_sing_box_config("file:///tmp/definitely_not_existing_singcli_curl.json", &buf);
    TEST_ASSERT_EQ(rc, FETCH_ERR_NETWORK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);
    buffer_destroy(&buf);
}

/**
 * @brief 测试远程拉取写入超出 BUFFER_MAX_CAPACITY 上限。
 *
 * 验证回调返回 0 触发 CURLE_WRITE_ERROR 后，正确映射为 FETCH_ERR_BUFFER。
 */
static void test_remote_exceeds_buffer_max_capacity(void) {
    const char *extra = "0123456789abcdef";
    char tmp_path[] = "/tmp/singcli_test_curl_overflow_XXXXXX";
    TEST_ASSERT_EQ(create_temp_file(tmp_path, extra, strlen(extra)), 0);

    char file_url[256];
    snprintf(file_url, sizeof(file_url), "file://%s", tmp_path);

    Buffer buf = buffer_new(BUFFER_MAX_CAPACITY);
    TEST_ASSERT(buf.data != nullptr);
    buf.size = BUFFER_MAX_CAPACITY - 4;

    const FetcherStatus rc = fetch_remote_sing_box_config(file_url, &buf);
    unlink(tmp_path);

    TEST_ASSERT_EQ(rc, FETCH_ERR_BUFFER);
    buffer_destroy(&buf);
}

int main(void) {
    RUN_TEST(test_local_invalid_args);
    RUN_TEST(test_local_nonexistent_file);
    RUN_TEST(test_local_empty_file);
    RUN_TEST(test_local_json_file);
    RUN_TEST(test_local_multi_chunk_file);
    RUN_TEST(test_local_exceeds_buffer_max_capacity);
    RUN_TEST(test_remote_invalid_args);
    RUN_TEST(test_remote_via_file_url);
    RUN_TEST(test_remote_nonexistent_file_url);
    RUN_TEST(test_remote_exceeds_buffer_max_capacity);
    TEST_SUMMARY();
}
