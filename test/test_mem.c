#include "mem.h"
#include "test_common.h"
#include <stdlib.h>
#include <string.h>

static void test_buffer_new_and_destroy(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT(buf.data != nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 16);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);

    TEST_ASSERT_EQ(buffer_destroy(&buf), 0);
    TEST_ASSERT(buf.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);

    // 重复销毁和空指针销毁都应安全
    TEST_ASSERT_EQ(buffer_destroy(&buf), 0);
    TEST_ASSERT_EQ(buffer_destroy(nullptr), 0);
}

static void test_buffer_extend(void) {
    Buffer buf = buffer_new(4);
    TEST_ASSERT(buf.data != nullptr);

    // 不需要扩容时保持原容量
    TEST_ASSERT_EQ(buffer_extend(&buf, 4), 0);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 4);

    // 需要扩容时倍增至满足需求
    TEST_ASSERT_EQ(buffer_extend(&buf, 10), 0);
    TEST_ASSERT(buffer_capacity(&buf) >= 10);

    // 超过最大容量应失败，且原状态保持不变
    const size_t prev_cap = buffer_capacity(&buf);
    TEST_ASSERT_EQ(buffer_extend(&buf, BUFFER_MAX_CAPACITY + 1), -1);
    TEST_ASSERT_EQ(buffer_capacity(&buf), prev_cap);

    // 空指针应失败
    TEST_ASSERT_EQ(buffer_extend(nullptr, 8), -1);

    buffer_destroy(&buf);

    // 从空缓冲区（capacity == 0）扩容
    Buffer empty = {nullptr, 0, 0};
    TEST_ASSERT_EQ(buffer_extend(&empty, 5), 0);
    TEST_ASSERT(empty.data != nullptr);
    TEST_ASSERT(buffer_capacity(&empty) >= 5);
    buffer_destroy(&empty);
}

static void test_buffer_append(void) {
    Buffer buf = buffer_new(4);

    const unsigned char part1[] = "hello";
    const unsigned char part2[] = " world";

    TEST_ASSERT_EQ(buffer_append(&buf, part1, 5), 0);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 5);

    TEST_ASSERT_EQ(buffer_append(&buf, part2, 6), 0);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 11);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, "hello world");
    free(content);

    // 长度为 0 时应直接成功
    TEST_ASSERT_EQ(buffer_append(&buf, nullptr, 0), 0);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 11);

    // 异常参数
    TEST_ASSERT_EQ(buffer_append(nullptr, part1, 5), -1);
    TEST_ASSERT_EQ(buffer_append(&buf, nullptr, 5), -1);
    TEST_ASSERT_EQ(buffer_append(&buf, part1, BUFFER_MAX_CAPACITY), -1);

    buffer_destroy(&buf);
}

static void test_buffer_insert(void) {
    Buffer buf = buffer_new(4);

    // 尾部插入（等价于 append）
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, (const unsigned char *) "world", 5), 0);
    // 头部插入
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, (const unsigned char *) "hello ", 6), 0);
    // 中间插入
    TEST_ASSERT_EQ(buffer_insert(&buf, 5, (const unsigned char *) ",", 1), 0);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, "hello, world");
    free(content);

    // 越界与异常参数
    TEST_ASSERT_EQ(buffer_insert(&buf, buffer_size(&buf) + 1, (const unsigned char *) "!", 1), -1);
    TEST_ASSERT_EQ(buffer_insert(nullptr, 0, (const unsigned char *) "!", 1), -1);
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, nullptr, 1), -1);
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, nullptr, 0), 0);

    buffer_destroy(&buf);
}

static void test_buffer_get(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "abcdef", 6), 0);

    char *slice = buffer_get(&buf, 2, 3);
    TEST_ASSERT_STR_EQ(slice, "cde");
    free(slice);

    // 零长度切片应返回空字符串
    char *empty = buffer_get(&buf, 6, 0);
    TEST_ASSERT_STR_EQ(empty, "");
    free(empty);

    // 越界与空指针
    TEST_ASSERT(buffer_get(&buf, 7, 0) == nullptr);
    TEST_ASSERT(buffer_get(&buf, 4, 3) == nullptr);
    TEST_ASSERT(buffer_get(nullptr, 0, 1) == nullptr);

    buffer_destroy(&buf);
}

static void test_buffer_shrink(void) {
    Buffer buf = buffer_new(64);
    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "abc", 3), 0);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 64);

    // 收缩至实际占用大小
    TEST_ASSERT_EQ(buffer_shrink(&buf), 0);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 3);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 3);

    char *content = buffer_get(&buf, 0, 3);
    TEST_ASSERT_STR_EQ(content, "abc");
    free(content);

    // 再次收缩（size == capacity）应直接返回 0
    TEST_ASSERT_EQ(buffer_shrink(&buf), 0);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 3);

    buffer_destroy(&buf);

    // size == 0 时收缩应释放内存并置 nullptr
    Buffer zero_used = buffer_new(32);
    TEST_ASSERT(zero_used.data != nullptr);
    TEST_ASSERT_EQ(buffer_shrink(&zero_used), 0);
    TEST_ASSERT(zero_used.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&zero_used), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&zero_used), (size_t) 0);

    // 空指针
    TEST_ASSERT_EQ(buffer_shrink(nullptr), -1);
}

int main(void) {
    RUN_TEST(test_buffer_new_and_destroy);
    RUN_TEST(test_buffer_extend);
    RUN_TEST(test_buffer_append);
    RUN_TEST(test_buffer_insert);
    RUN_TEST(test_buffer_get);
    RUN_TEST(test_buffer_shrink);
    TEST_SUMMARY();
}
