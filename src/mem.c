#include "mem.h"
#include <assert.h>
#include <string.h>

// typedef struct {
//     unsigned char *data;
//     size_t capacity;
//     size_t size;
// } Buffer;

// 创建新缓冲区
Buffer buffer_new(const size_t init_capacity) {
    // 创建结构体
    Buffer buf;
    buf.data = malloc(init_capacity);
    // 如果内存分配失败，全部初始化为空
    if (buf.data == nullptr) {
        buf.capacity = 0;
        buf.size = 0;
    } else {
        buf.capacity = init_capacity;
        buf.size = 0;
    }
    return buf;
}

// 获取缓冲区容量
size_t buffer_capacity(const Buffer *buf) {
    assert(buf != nullptr);
    return buf->capacity;
}

// 获取缓冲区占用大小
size_t buffer_size(const Buffer *buf) {
    assert(buf != nullptr);
    return buf->size;
}

// 销毁缓冲区
int buffer_destroy(Buffer *buf) {
    // 如果传入空指针返回 0
    if (buf == nullptr) {
        return 0;
    }
    free(buf->data);
    buf->data = nullptr;
    buf->capacity = 0;
    buf->size = 0;
    return 0;
}

// 自动扩容缓冲区
int buffer_extend(Buffer *buf, const size_t needed_capacity) {
    if (buf == nullptr) {
        return -1;
    }

    if (needed_capacity > BUFFER_MAX_CAPACITY) {
        return -1;
    }

    if (buf->capacity >= needed_capacity) {
        return 0;
    }

    size_t new_capacity = buf->capacity;
    if (buf->capacity == 0) {
        new_capacity = 1;
    }

    while (new_capacity < needed_capacity) {
        if (new_capacity > BUFFER_MAX_CAPACITY / 2) {
            new_capacity = needed_capacity;
            break;
        }
        new_capacity *= 2;
    }

    unsigned char *pb = realloc(buf->data, new_capacity);
    if (pb == nullptr) {
        return -1;
    }

    buf->capacity = new_capacity;
    buf->data = pb;
    return 0;
}

// 追加写入缓冲区
int buffer_append(Buffer *buf, const unsigned char *data, const size_t len) {

    if (buf == nullptr) {
        return -1;
    }

    if (len == 0) {
        return 0;
    }

    if (data == nullptr) {
        return -1;
    }

    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return -1;
    }
    const size_t needed = buf->size + len;

    if (buffer_extend(buf, needed) != 0) {
        return -1;
    }

    memcpy(buf->data + buf->size, data, len);
    buf->size += len;

    return 0;
}

// 插入写入函数
int buffer_insert(Buffer *buf, const size_t index, const unsigned char *data, const size_t len) {
    if (buf == nullptr) {
        return -1;
    }

    if (len == 0) {
        return 0;
    }

    if (data == nullptr) {
        return -1;
    }

    if (index > buf->size) {
        return -1;
    }

    if (index == buf->size) {
        if (buffer_append(buf, data, len) != 0) {
            return -1;
        } else {
            return 0;
        }
    }

    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return -1;
    }

    const size_t needed = buf->size + len;

    if (buffer_extend(buf, needed) != 0) {
        return -1;
    }

    memmove(buf->data + index + len, buf->data + index, buf->size - index);
    memcpy(buf->data + index, data, len);
    buf->size += len;
    return 0;
}

// 获取缓冲区内容
char *buffer_get(const Buffer *buf, const size_t index, const size_t len) {
    if (buf == nullptr || buf->data == nullptr) {
        return nullptr;
    }

    if (index > buf->size || len > buf->size - index) {
        return nullptr;
    }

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

// 缓冲区收缩
int buffer_shrink(Buffer *buf) {
    if (buf == nullptr) {
        return -1;
    }

    if (buf->size == buf->capacity) {
        return 0;
    }

    if (buf->size == 0) {
        free(buf->data);
        buf->data = nullptr;
        buf->capacity = 0;
        return 0;
    }

    unsigned char *temp_buf = realloc(buf->data, buf->size);
    if (temp_buf == nullptr) {
        return -1;
    }
    buf->data = temp_buf;
    buf->capacity = buf->size;
    return 0;
}