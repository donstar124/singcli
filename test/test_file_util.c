#include "filesystem/file_util.h"
#include "mem.h"
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/**
 * @brief 辅助函数：创建一个空的临时普通文件。
 *
 * @param path_template mkstemp 路径模板（会被原地替换为实际路径）。
 * @return 成功返回 0，失败返回 -1。
 */
static int create_empty_temp_file(char *path_template) {
    const int fd = mkstemp(path_template);
    if (fd < 0) {
        return -1;
    }
    close(fd);
    return 0;
}

/**
 * @brief 辅助函数：读取文件内容到调用方提供的缓冲区并补 '\0'。
 *
 * @param path     源文件路径。
 * @param out      输出字符数组。
 * @param out_size 输出字符数组大小（含末尾 '\0'）。
 * @return 实际读取的字节数（不含 '\0'）。
 */
static size_t read_file_text(const char *path, char *out, const size_t out_size) {
    FILE *fp = fopen(path, "rb");
    if (fp == nullptr) {
        return 0;
    }
    const size_t n = fread(out, 1, out_size - 1, fp);
    fclose(fp);
    out[n] = '\0';
    return n;
}

/**
 * @brief 测试 overwrite_file() 与 append_file() 的非法参数、缺失路径与目录拦截。
 *
 * 验证 nullptr 返回 FILE_ERR_NULL_POINTER、空路径与目录路径返回 FILE_ERR_INVALID_ARG、
 * 不存在路径返回 FILE_ERR_NOT_FOUND，以及 size > 0 且 data == nullptr 的异常缓冲区拦截。
 */
static void test_invalid_args_and_paths(void) {
    Buffer empty = buffer_new(16);

    TEST_ASSERT_EQ(overwrite_file(nullptr, &empty), FILE_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(overwrite_file("/tmp/x", nullptr), FILE_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(append_file(nullptr, &empty), FILE_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(append_file("/tmp/x", nullptr), FILE_ERR_NULL_POINTER);

    TEST_ASSERT_EQ(overwrite_file("", &empty), FILE_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(append_file("", &empty), FILE_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(overwrite_file("/tmp", &empty), FILE_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(append_file("/tmp", &empty), FILE_ERR_INVALID_ARG);

    TEST_ASSERT_EQ(overwrite_file("/tmp/definitely_missing_singcli_file_util.json", &empty), FILE_ERR_NOT_FOUND);
    TEST_ASSERT_EQ(append_file("/tmp/definitely_missing_singcli_file_util.json", &empty), FILE_ERR_NOT_FOUND);

    // 异常缓冲区：size > 0 但 data 为 nullptr
    const Buffer corrupt = {.data = nullptr, .capacity = 0, .size = 4};
    char tmp_path[] = "/tmp/singcli_file_corrupt_XXXXXX";
    TEST_ASSERT_EQ(create_empty_temp_file(tmp_path), 0);
    TEST_ASSERT_EQ(overwrite_file(tmp_path, &corrupt), FILE_ERR_INVALID_ARG);
    TEST_ASSERT_EQ(append_file(tmp_path, &corrupt), FILE_ERR_INVALID_ARG);
    unlink(tmp_path);

    buffer_destroy(&empty);
}

/**
 * @brief 测试 overwrite_file() 的正常覆盖、短内容截断覆盖与空缓冲区清空行为。
 */
static void test_overwrite_file(void) {
    char tmp_path[] = "/tmp/singcli_overwrite_XXXXXX";
    TEST_ASSERT_EQ(create_empty_temp_file(tmp_path), 0);

    Buffer b1 = buffer_new(32);
    TEST_ASSERT_EQ(buffer_append(&b1, (const unsigned char *) "first longer content", 20), BUF_OK);
    TEST_ASSERT_EQ(overwrite_file(tmp_path, &b1), FILE_OK);

    char read_buf[64];
    TEST_ASSERT_EQ(read_file_text(tmp_path, read_buf, sizeof(read_buf)), (size_t) 20);
    TEST_ASSERT_STR_EQ(read_buf, "first longer content");

    // 用更短的内容覆盖，确认旧尾部被截断
    Buffer b2 = buffer_new(16);
    TEST_ASSERT_EQ(buffer_append(&b2, (const unsigned char *) "short", 5), BUF_OK);
    TEST_ASSERT_EQ(overwrite_file(tmp_path, &b2), FILE_OK);
    TEST_ASSERT_EQ(read_file_text(tmp_path, read_buf, sizeof(read_buf)), (size_t) 5);
    TEST_ASSERT_STR_EQ(read_buf, "short");

    // 空缓冲区覆盖应清空目标文件并返回 FILE_OK
    Buffer empty = buffer_new(0);
    TEST_ASSERT_EQ(overwrite_file(tmp_path, &empty), FILE_OK);
    TEST_ASSERT_EQ(read_file_text(tmp_path, read_buf, sizeof(read_buf)), (size_t) 0);
    TEST_ASSERT_STR_EQ(read_buf, "");

    unlink(tmp_path);
    buffer_destroy(&b1);
    buffer_destroy(&b2);
}

/**
 * @brief 测试 append_file() 的多次追加写入与空缓冲区空操作行为。
 */
static void test_append_file(void) {
    char tmp_path[] = "/tmp/singcli_append_XXXXXX";
    TEST_ASSERT_EQ(create_empty_temp_file(tmp_path), 0);

    Buffer part1 = buffer_new(16);
    Buffer part2 = buffer_new(16);
    Buffer empty = buffer_new(0);
    TEST_ASSERT_EQ(buffer_append(&part1, (const unsigned char *) "hello", 5), BUF_OK);
    TEST_ASSERT_EQ(buffer_append(&part2, (const unsigned char *) " world", 6), BUF_OK);

    TEST_ASSERT_EQ(append_file(tmp_path, &part1), FILE_OK);
    TEST_ASSERT_EQ(append_file(tmp_path, &empty), FILE_OK);
    TEST_ASSERT_EQ(append_file(tmp_path, &part2), FILE_OK);

    char read_buf[64];
    TEST_ASSERT_EQ(read_file_text(tmp_path, read_buf, sizeof(read_buf)), (size_t) 11);
    TEST_ASSERT_STR_EQ(read_buf, "hello world");

    unlink(tmp_path);
    buffer_destroy(&part1);
    buffer_destroy(&part2);
}

int main(void) {
    RUN_TEST(test_invalid_args_and_paths);
    RUN_TEST(test_overwrite_file);
    RUN_TEST(test_append_file);
    TEST_SUMMARY();
}
