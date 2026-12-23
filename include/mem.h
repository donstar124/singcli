#ifndef SINGCLI_MEM_H
#define SINGCLI_MEM_H

#ifndef BUFFER_MAX_CAPACITY
#define BUFFER_MAX_CAPACITY (1024 * 1024)
#endif //BUFFER_MAX_CAPACITY

#include <stdlib.h>

/**
 * @brief 动态字节缓冲区结构体。
 */
typedef struct {
    unsigned char *data; /**< 堆上分配的数据指针（未分配或已销毁时为 nullptr） */
    size_t capacity;     /**< 当前已分配的容量（字节数） */
    size_t size;         /**< 当前已存储的数据长度（字节数） */
} Buffer;

/**
 * @brief mem 模块操作状态码。
 */
typedef enum {
    BUF_OK = 0,                 /**< 操作成功 */
    BUF_ERR_NULL_POINTER = -1,  /**< 传入了非法的空指针 */
    BUF_ERR_OUT_OF_MEMORY = -2, /**< 内存分配或扩容失败 */
    BUF_ERR_INVALID_SIZE = -3,  /**< 容量、长度或偏移量非法/超过上限 */
} BufferStatus;

/**
 * @brief 创建新的动态缓冲区。
 *
 * @param init_capacity 初始分配的容量（字节数），有效范围为 1 <= init_capacity <= BUFFER_MAX_CAPACITY。
 * @return 初始化后的 Buffer 结构体；若 init_capacity 为 0、超过 BUFFER_MAX_CAPACITY 或内存分配失败，
 *         返回 data 为 nullptr、capacity 与 size 均为 0 的空结构体。
 * @note 调用方必须在使用完毕后调用 buffer_destroy() 释放内部内存。
 */
Buffer buffer_new(size_t init_capacity);

/**
 * @brief 获取缓冲区当前已分配的容量（字节数）。
 *
 * @param buf 目标缓冲区指针。
 * @return 当前已分配容量；若 buf 为 nullptr，返回 0。
 */
size_t buffer_capacity(const Buffer *buf);

/**
 * @brief 获取缓冲区当前已存储的数据长度（字节数）。
 *
 * @param buf 目标缓冲区指针。
 * @return 当前已写入字节数；若 buf 为 nullptr，返回 0。
 */
size_t buffer_size(const Buffer *buf);

/**
 * @brief 销毁缓冲区并释放内部内存。
 *
 * 释放 buf->data，并将 data 置为 nullptr、capacity 与 size 均置为 0。
 *
 * @param buf 目标缓冲区指针。
 * @retval BUF_OK               销毁成功。
 * @retval BUF_ERR_NULL_POINTER buf 为 nullptr。
 * @note 支持对已销毁的缓冲区重复调用（幂等）。
 */
BufferStatus buffer_destroy(Buffer *buf);

/**
 * @brief 确保缓冲区容量至少达到 needed_capacity 字节。
 *
 * 若当前容量已 >= needed_capacity，不重新分配内存并直接返回 BUF_OK；
 * 否则按倍增策略扩容（初始容量为 0 时从 1 起步），并受 BUFFER_MAX_CAPACITY 上限约束。
 *
 * @param buf             目标缓冲区指针。
 * @param needed_capacity 所需的最小容量（字节数）。
 * @retval BUF_OK                扩容成功或无需扩容。
 * @retval BUF_ERR_NULL_POINTER  buf 为 nullptr。
 * @retval BUF_ERR_INVALID_SIZE  needed_capacity 超过 BUFFER_MAX_CAPACITY。
 * @retval BUF_ERR_OUT_OF_MEMORY realloc 内存分配失败。
 * @note 扩容失败时保证强异常安全：原有数据、data 指针与 capacity 保持不变。
 */
BufferStatus buffer_extend(Buffer *buf, size_t needed_capacity);

/**
 * @brief 在缓冲区末尾追加数据。
 *
 * @param buf  目标缓冲区指针。
 * @param data 待追加数据的起始指针。
 * @param len  待追加的字节数。
 * @retval BUF_OK                追加成功（len == 0 时为空操作，不检查 data）。
 * @retval BUF_ERR_NULL_POINTER  buf 为 nullptr，或 len > 0 且 data 为 nullptr。
 * @retval BUF_ERR_INVALID_SIZE  追加后总大小超过 BUFFER_MAX_CAPACITY。
 * @retval BUF_ERR_OUT_OF_MEMORY 自动扩容时内存分配失败。
 * @warning data 不得指向 buf->data 内部区域（内部使用 memcpy，且扩容可能重定位缓冲区）。
 * @note 追加失败时，原缓冲区内容与 size 保持不变。
 */
BufferStatus buffer_append(Buffer *buf, const unsigned char *data, size_t len);

/**
 * @brief 在缓冲区指定偏移处插入数据。
 *
 * @param buf   目标缓冲区指针。
 * @param index 插入位置偏移（0 <= index <= buf->size；等于 buf->size 时等价于 buffer_append()）。
 * @param data  待插入数据的起始指针。
 * @param len   待插入的字节数。
 * @retval BUF_OK                插入成功（len == 0 时为空操作，不检查 data 和 index）。
 * @retval BUF_ERR_NULL_POINTER  buf 为 nullptr，或 len > 0 且 data 为 nullptr。
 * @retval BUF_ERR_INVALID_SIZE  index > buf->size，或插入后总大小超过 BUFFER_MAX_CAPACITY。
 * @retval BUF_ERR_OUT_OF_MEMORY 自动扩容时内存分配失败。
 * @warning data 不得指向 buf->data 内部区域。
 * @note 插入失败时，原缓冲区内容与 size 保持不变。
 */
BufferStatus buffer_insert(Buffer *buf, size_t index, const unsigned char *data, size_t len);

/**
 * @brief 读取缓冲区指定区间的数据副本，并以 '\0' 结尾返回。
 *
 * @param buf   源缓冲区指针。
 * @param index 起始偏移（字节数）。
 * @param len   读取长度（字节数），要求 index + len <= buf->size。
 * @return 成功返回新分配的以 '\0' 结尾的 char * 指针；
 *         失败返回 nullptr（buf 或 buf->data 为 nullptr、区间越界或内存分配失败）。
 * @note 返回的字符串由 malloc() 分配，调用方必须负责调用 free() 释放。
 * @note 若数据区间本身包含 '\0'，返回值仍完整拷贝 len 字节并在末尾额外追加一个 '\0'。
 * @note 当 buf->data 为 nullptr（例如未分配或收缩至空）时返回 nullptr，即使 len == 0。
 */
char *buffer_get(const Buffer *buf, size_t index, size_t len);

/**
 * @brief 将缓冲区容量收缩至与当前实际数据大小（size）一致。
 *
 * 若 size == capacity，不执行任何操作；若 size == 0，释放 buf->data 并置为 nullptr，同时将 capacity 置为 0。
 *
 * @param buf 目标缓冲区指针。
 * @retval BUF_OK                收缩成功或无需收缩。
 * @retval BUF_ERR_NULL_POINTER  buf 为 nullptr。
 * @retval BUF_ERR_OUT_OF_MEMORY realloc 内存分配失败。
 * @note 收缩失败时，原缓冲区数据与容量保持不变。
 */
BufferStatus buffer_shrink(Buffer *buf);

#endif //SINGCLI_MEM_H
