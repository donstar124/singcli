#include "mem.h"
#include "test_common.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief 测试 buffer_new() 与 buffer_destroy()。
 *
 * 验证正常分配/释放、重复销毁幂等性、nullptr 销毁错误码，以及 0 / 超上限 / 等于上限的容量边界。
 */
static void test_buffer_new_and_destroy(void) {
    // 正常创建与销毁
    Buffer buf = buffer_new(16);
    TEST_ASSERT(buf.data != nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 16);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);

    TEST_ASSERT_EQ(buffer_destroy(&buf), BUF_OK);
    TEST_ASSERT(buf.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);

    // 重复销毁应幂等返回 BUF_OK
    TEST_ASSERT_EQ(buffer_destroy(&buf), BUF_OK);

    // 空指针销毁应返回 BUF_ERR_NULL_POINTER
    TEST_ASSERT_EQ(buffer_destroy(nullptr), BUF_ERR_NULL_POINTER);

    // init_capacity == 0 应返回空缓冲区
    Buffer zero = buffer_new(0);
    TEST_ASSERT(zero.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&zero), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&zero), (size_t) 0);
    TEST_ASSERT_EQ(buffer_destroy(&zero), BUF_OK);

    // 超过上限应返回空缓冲区
    Buffer too_large = buffer_new(BUFFER_MAX_CAPACITY + 1);
    TEST_ASSERT(too_large.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&too_large), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&too_large), (size_t) 0);

    // 刚好等于上限应能正常创建并销毁
    Buffer max_buf = buffer_new(BUFFER_MAX_CAPACITY);
    TEST_ASSERT(max_buf.data != nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&max_buf), (size_t) BUFFER_MAX_CAPACITY);
    TEST_ASSERT_EQ(buffer_destroy(&max_buf), BUF_OK);
}

/**
 * @brief 测试 buffer_capacity() 与 buffer_size()。
 *
 * 验证 nullptr 输入返回 0，以及创建和写入数据后容量与占用长度的正确性。
 */
static void test_buffer_capacity_and_size(void) {
    TEST_ASSERT_EQ(buffer_capacity(nullptr), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(nullptr), (size_t) 0);

    Buffer buf = buffer_new(8);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 8);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 0);

    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "abc", 3), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 3);

    buffer_destroy(&buf);
}

/**
 * @brief 测试 buffer_extend()。
 *
 * 验证无需扩容、倍增扩容与数据保留、超上限保护、精确扩至 BUFFER_MAX_CAPACITY、nullptr 错误及空缓冲区扩容。
 */
static void test_buffer_extend(void) {
    Buffer buf = buffer_new(4);
    TEST_ASSERT(buf.data != nullptr);
    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "hi", 2), BUF_OK);

    // 不需要扩容时保持原容量
    TEST_ASSERT_EQ(buffer_extend(&buf, 4), BUF_OK);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 4);

    // 需要扩容时倍增至满足需求，且原数据不丢失
    TEST_ASSERT_EQ(buffer_extend(&buf, 10), BUF_OK);
    TEST_ASSERT(buffer_capacity(&buf) >= 10);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 2);
    TEST_ASSERT(memcmp(buf.data, "hi", 2) == 0);

    // 超过最大容量应返回 BUF_ERR_INVALID_SIZE，且原状态保持不变
    const size_t prev_cap = buffer_capacity(&buf);
    TEST_ASSERT_EQ(buffer_extend(&buf, BUFFER_MAX_CAPACITY + 1), BUF_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(buffer_capacity(&buf), prev_cap);
    TEST_ASSERT(memcmp(buf.data, "hi", 2) == 0);

    // 精准扩容至 BUFFER_MAX_CAPACITY 上限边界
    TEST_ASSERT_EQ(buffer_extend(&buf, BUFFER_MAX_CAPACITY), BUF_OK);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) BUFFER_MAX_CAPACITY);
    TEST_ASSERT(memcmp(buf.data, "hi", 2) == 0);

    // 空指针应返回 BUF_ERR_NULL_POINTER
    TEST_ASSERT_EQ(buffer_extend(nullptr, 8), BUF_ERR_NULL_POINTER);

    buffer_destroy(&buf);

    // 从空缓冲区（capacity == 0）扩容
    Buffer empty = buffer_new(0);
    TEST_ASSERT_EQ(buffer_extend(&empty, 5), BUF_OK);
    TEST_ASSERT(empty.data != nullptr);
    TEST_ASSERT(buffer_capacity(&empty) >= 5);
    buffer_destroy(&empty);
}

/**
 * @brief 测试 buffer_append()。
 *
 * 验证连续追加与自动扩容、len == 0 空操作、空指针与超上限错误码，以及包含 '\0' 的二进制数据追加。
 */
static void test_buffer_append(void) {
    Buffer buf = buffer_new(4);

    const unsigned char part1[] = "hello";
    const unsigned char part2[] = " world";

    TEST_ASSERT_EQ(buffer_append(&buf, part1, 5), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 5);

    TEST_ASSERT_EQ(buffer_append(&buf, part2, 6), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 11);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, "hello world");
    free(content);

    // 长度为 0 时应直接返回 BUF_OK（即使 data 为 nullptr）
    TEST_ASSERT_EQ(buffer_append(&buf, nullptr, 0), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 11);

    // 异常参数
    TEST_ASSERT_EQ(buffer_append(nullptr, part1, 5), BUF_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(buffer_append(nullptr, nullptr, 0), BUF_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(buffer_append(&buf, nullptr, 5), BUF_ERR_NULL_POINTER);

    // 追加后超上限应返回 BUF_ERR_INVALID_SIZE，原数据与 size 不变
    TEST_ASSERT_EQ(buffer_append(&buf, part1, BUFFER_MAX_CAPACITY), BUF_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(buffer_append(&buf, part1, BUFFER_MAX_CAPACITY + 1), BUF_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 11);

    // 追加包含 '\0' 的二进制数据
    const unsigned char bin[] = {'A', '\0', 'B'};
    TEST_ASSERT_EQ(buffer_append(&buf, bin, sizeof(bin)), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 14);
    TEST_ASSERT(memcmp(buf.data + 11, bin, sizeof(bin)) == 0);

    buffer_destroy(&buf);
}

/**
 * @brief 测试 buffer_insert()。
 *
 * 验证空缓冲区/头部/中间/尾部插入、len == 0 空操作、空指针、index 越界及超上限保护。
 */
static void test_buffer_insert(void) {
    Buffer buf = buffer_new(4);

    // 空缓冲区尾部插入（等价于 append）
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, (const unsigned char *) "world", 5), BUF_OK);
    // 头部插入
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, (const unsigned char *) "hello ", 6), BUF_OK);
    // 中间插入
    TEST_ASSERT_EQ(buffer_insert(&buf, 5, (const unsigned char *) ",", 1), BUF_OK);
    // 尾部插入
    TEST_ASSERT_EQ(buffer_insert(&buf, buffer_size(&buf), (const unsigned char *) "!", 1), BUF_OK);

    char *content = buffer_get(&buf, 0, buffer_size(&buf));
    TEST_ASSERT_STR_EQ(content, "hello, world!");
    free(content);

    // len == 0 时为空操作，直接返回 BUF_OK
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, nullptr, 0), BUF_OK);
    TEST_ASSERT_EQ(buffer_insert(&buf, 999, nullptr, 0), BUF_OK);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 13);

    // 异常参数与越界检查
    TEST_ASSERT_EQ(buffer_insert(nullptr, 0, (const unsigned char *) "!", 1), BUF_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(buffer_insert(nullptr, 0, nullptr, 0), BUF_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(buffer_insert(&buf, 0, nullptr, 1), BUF_ERR_NULL_POINTER);
    TEST_ASSERT_EQ(buffer_insert(&buf, buffer_size(&buf) + 1, (const unsigned char *) "!", 1), BUF_ERR_INVALID_SIZE);

    // 中间与尾部插入超上限均返回 BUF_ERR_INVALID_SIZE，原数据不变
    TEST_ASSERT_EQ(buffer_insert(&buf, 1, (const unsigned char *) "x", BUFFER_MAX_CAPACITY), BUF_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(buffer_insert(&buf, buffer_size(&buf), (const unsigned char *) "x", BUFFER_MAX_CAPACITY), BUF_ERR_INVALID_SIZE);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 13);

    buffer_destroy(&buf);
}

/**
 * @brief 测试 buffer_get()。
 *
 * 验证中间切片、零长度切片、含内嵌 '\0' 的二进制切片拷贝，以及越界/整数溢出/nullptr/空数据缓冲区返回 nullptr。
 */
static void test_buffer_get(void) {
    Buffer buf = buffer_new(16);
    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "abcdef", 6), BUF_OK);

    // 正常中间切片
    char *slice = buffer_get(&buf, 2, 3);
    TEST_ASSERT_STR_EQ(slice, "cde");
    free(slice);

    // 零长度切片应返回空字符串
    char *empty = buffer_get(&buf, 6, 0);
    TEST_ASSERT_STR_EQ(empty, "");
    free(empty);

    // 包含内嵌 '\0' 的二进制切片应完整拷贝并在末尾追加 '\0'
    const unsigned char bin[] = {'x', '\0', 'y'};
    TEST_ASSERT_EQ(buffer_append(&buf, bin, sizeof(bin)), BUF_OK);
    char *bin_slice = buffer_get(&buf, 6, sizeof(bin));
    TEST_ASSERT(bin_slice != nullptr);
    TEST_ASSERT(memcmp(bin_slice, bin, sizeof(bin)) == 0);
    TEST_ASSERT_EQ(bin_slice[sizeof(bin)], '\0');
    free(bin_slice);

    // 越界与空指针
    TEST_ASSERT(buffer_get(&buf, buffer_size(&buf) + 1, 0) == nullptr);
    TEST_ASSERT(buffer_get(&buf, 7, 3) == nullptr);
    TEST_ASSERT(buffer_get(&buf, 1, SIZE_MAX) == nullptr);
    TEST_ASSERT(buffer_get(nullptr, 0, 1) == nullptr);

    buffer_destroy(&buf);

    // data 为 nullptr 时即使 len == 0 也应返回 nullptr
    TEST_ASSERT(buffer_get(&buf, 0, 0) == nullptr);
}

/**
 * @brief 测试 buffer_shrink()。
 *
 * 验证收缩至实际长度、size == capacity 无操作、size == 0 时释放置空与幂等收缩，以及 nullptr 错误码。
 */
static void test_buffer_shrink(void) {
    Buffer buf = buffer_new(64);
    TEST_ASSERT_EQ(buffer_append(&buf, (const unsigned char *) "abc", 3), BUF_OK);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 64);

    // 收缩至实际占用大小
    TEST_ASSERT_EQ(buffer_shrink(&buf), BUF_OK);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 3);
    TEST_ASSERT_EQ(buffer_size(&buf), (size_t) 3);

    char *content = buffer_get(&buf, 0, 3);
    TEST_ASSERT_STR_EQ(content, "abc");
    free(content);

    // 再次收缩（size == capacity）应直接返回 BUF_OK
    TEST_ASSERT_EQ(buffer_shrink(&buf), BUF_OK);
    TEST_ASSERT_EQ(buffer_capacity(&buf), (size_t) 3);

    buffer_destroy(&buf);

    // size == 0 时收缩应释放内存并置 nullptr
    Buffer zero_used = buffer_new(32);
    TEST_ASSERT(zero_used.data != nullptr);
    TEST_ASSERT_EQ(buffer_shrink(&zero_used), BUF_OK);
    TEST_ASSERT(zero_used.data == nullptr);
    TEST_ASSERT_EQ(buffer_capacity(&zero_used), (size_t) 0);
    TEST_ASSERT_EQ(buffer_size(&zero_used), (size_t) 0);

    // 已为空缓冲区再次收缩应返回 BUF_OK
    TEST_ASSERT_EQ(buffer_shrink(&zero_used), BUF_OK);

    // 空指针应返回 BUF_ERR_NULL_POINTER
    TEST_ASSERT_EQ(buffer_shrink(nullptr), BUF_ERR_NULL_POINTER);
}

int main(void) {
    RUN_TEST(test_buffer_new_and_destroy);
    RUN_TEST(test_buffer_capacity_and_size);
    RUN_TEST(test_buffer_extend);
    RUN_TEST(test_buffer_append);
    RUN_TEST(test_buffer_insert);
    RUN_TEST(test_buffer_get);
    RUN_TEST(test_buffer_shrink);
    TEST_SUMMARY();
}
