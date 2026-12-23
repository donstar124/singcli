#include "mem.h"
#include <string.h>

// typedef struct {
//     unsigned char *data;
//     size_t capacity;
//     size_t size;
// } Buffer;
//
// typedef enum {
//     BUF_OK = 0,
//     BUF_ERR_NULL_POINTER = -1,
//     BUF_ERR_OUT_OF_MEMORY = -2,
//     BUF_ERR_INVALID_SIZE = -3,
// } BufferStatus;

/**
 * @brief 创建新的动态缓冲区并按 init_capacity 预分配内存。
 *
 * 当 init_capacity 非法（0 或超过 BUFFER_MAX_CAPACITY）或分配失败时，返回全零空缓冲区。
 */
Buffer buffer_new(const size_t init_capacity) {
    // 先初始化为空状态，确保任意早退路径都不会返回未初始化的垃圾值
    Buffer buf = {.data = nullptr, .capacity = 0, .size = 0};

    // 拦截 0（规避 malloc(0) 的实现定义行为）和超上限请求
    if (init_capacity == 0 || init_capacity > BUFFER_MAX_CAPACITY) {
        return buf;
    }

    buf.data = malloc(init_capacity);
    if (buf.data == nullptr) {
        return buf;
    }
    buf.capacity = init_capacity;
    return buf;
}

/**
 * @brief 获取缓冲区当前已分配的容量（字节数），buf 为 nullptr 时返回 0。
 */
size_t buffer_capacity(const Buffer *buf) {
    if (buf == nullptr) {
        return 0;
    }
    return buf->capacity;
}

/**
 * @brief 获取缓冲区当前已存储的数据长度（字节数），buf 为 nullptr 时返回 0。
 */
size_t buffer_size(const Buffer *buf) {
    if (buf == nullptr) {
        return 0;
    }
    return buf->size;
}

/**
 * @brief 销毁缓冲区并释放内部堆内存，重置字段以支持幂等重复调用。
 */
BufferStatus buffer_destroy(Buffer *buf) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }
    // free(nullptr) 是安全空操作，释放后全部归零保证重复销毁不会 double free
    free(buf->data);
    buf->data = nullptr;
    buf->capacity = 0;
    buf->size = 0;
    return BUF_OK;
}

/**
 * @brief 按倍增策略扩容缓冲区，确保容量至少达到 needed_capacity 且不超过 BUFFER_MAX_CAPACITY。
 *
 * 扩容失败时保证原缓冲区数据与容量不受影响。
 */
BufferStatus buffer_extend(Buffer *buf, const size_t needed_capacity) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (needed_capacity > BUFFER_MAX_CAPACITY) {
        return BUF_ERR_INVALID_SIZE;
    }

    // 现有容量已满足需求，无需重新分配
    if (buf->capacity >= needed_capacity) {
        return BUF_OK;
    }

    // 初始容量为 0 时从 1 起步，避免后续 0 * 2 死循环
    size_t new_capacity = buf->capacity;
    if (buf->capacity == 0) {
        new_capacity = 1;
    }

    while (new_capacity < needed_capacity) {
        // 翻倍前检查是否会超过上限（同时防止乘法溢出），若会超出则直接精准扩至 needed_capacity
        if (new_capacity > BUFFER_MAX_CAPACITY / 2) {
            new_capacity = needed_capacity;
            break;
        }
        new_capacity *= 2;
    }

    // realloc 失败时原指针依然有效，必须先用临时变量接收，避免覆盖 buf->data 导致内存泄漏
    unsigned char *pb = realloc(buf->data, new_capacity);
    if (pb == nullptr) {
        return BUF_ERR_OUT_OF_MEMORY;
    }

    buf->capacity = new_capacity;
    buf->data = pb;
    return BUF_OK;
}

/**
 * @brief 将 len 字节的 data 追加写入缓冲区末尾，必要时自动扩容。
 */
BufferStatus buffer_append(Buffer *buf, const unsigned char *data, const size_t len) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    // 长度为 0 视为无操作，直接成功（不检查 data 是否为空）
    if (len == 0) {
        return BUF_OK;
    }

    if (data == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    // 用减法判断是否超过上限，防止 buf->size + len 发生 size_t 无符号溢出
    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return BUF_ERR_INVALID_SIZE;
    }
    const size_t needed = buf->size + len;

    // 先完成扩容再写入，保证扩容失败时 buf->size 与原内容不变
    const BufferStatus extend_status = buffer_extend(buf, needed);
    if (extend_status != BUF_OK) {
        return extend_status;
    }

    memcpy(buf->data + buf->size, data, len);
    buf->size += len;

    return BUF_OK;
}

/**
 * @brief 在指定偏移 index 处插入 len 字节数据，原 [index, size) 区间数据向后平移。
 */
BufferStatus buffer_insert(Buffer *buf, const size_t index, const unsigned char *data, const size_t len) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    // 长度为 0 视为无操作，直接返回成功
    if (len == 0) {
        return BUF_OK;
    }

    if (data == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (index > buf->size) {
        return BUF_ERR_INVALID_SIZE;
    }

    // 插入位置正好在末尾时等价于追加，直接复用 buffer_append
    if (index == buf->size) {
        return buffer_append(buf, data, len);
    }

    // 用减法防止 buf->size + len 无符号溢出
    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return BUF_ERR_INVALID_SIZE;
    }

    const size_t needed = buf->size + len;

    const BufferStatus extend_status = buffer_extend(buf, needed);
    if (extend_status != BUF_OK) {
        return extend_status;
    }

    // 原区间与目标区间存在内存重叠，必须用 memmove 将 [index, size) 后移
    memmove(buf->data + index + len, buf->data + index, buf->size - index);
    memcpy(buf->data + index, data, len);
    buf->size += len;
    return BUF_OK;
}

/**
 * @brief 拷贝缓冲区 [index, index + len) 区间数据并附加 '\0' 结尾，返回新分配的堆字符串。
 */
char *buffer_get(const Buffer *buf, const size_t index, const size_t len) {
    if (buf == nullptr || buf->data == nullptr) {
        return nullptr;
    }

    // 用减法检查区间越界，避免 index + len 发生无符号溢出
    if (index > buf->size || len > buf->size - index) {
        return nullptr;
    }

    // 额外分配 1 字节存放字符串终止符 '\0'
    char *out = malloc(len + 1);
    if (out == nullptr) {
        return nullptr;
    }

    if (len > 0) {
        memcpy(out, buf->data + index, len);
    }
    out[len] = '\0';
    return out;
}

/**
 * @brief 将缓冲区容量收缩至与当前实际数据长度 size 一致，释放多余内存。
 */
BufferStatus buffer_shrink(Buffer *buf) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    // 容量与实际占用已相等，无需调整
    if (buf->size == buf->capacity) {
        return BUF_OK;
    }

    // 数据为空时直接释放并置空，规避 realloc(ptr, 0) 的实现定义行为
    if (buf->size == 0) {
        free(buf->data);
        buf->data = nullptr;
        buf->capacity = 0;
        return BUF_OK;
    }

    // 用临时指针接收 realloc 结果，失败时保留原 buf->data 与 capacity 不变
    unsigned char *temp_buf = realloc(buf->data, buf->size);
    if (temp_buf == nullptr) {
        return BUF_ERR_OUT_OF_MEMORY;
    }
    buf->data = temp_buf;
    buf->capacity = buf->size;
    return BUF_OK;
}