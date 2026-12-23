#include "mem.h"
#include <string.h>

// typedef struct {
//     unsigned char *data;
//     size_t capacity;
//     size_t size;
// } Buffer;

// typedef enum {
//     BUF_OK = 0,
//     BUF_ERR_NULL_POINTER = -1,
//     BUF_ERR_OUT_OF_MEMORY = -2,
//     BUF_ERR_INVALID_SIZE = -3,
// } BufferStatus;

// 创建新缓冲区
Buffer buffer_new(const size_t init_capacity) {
    Buffer buf = {.data = nullptr, .capacity = 0, .size = 0};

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

// 获取缓冲区容量
size_t buffer_capacity(const Buffer *buf) {
    if (buf == nullptr) {
        return 0;
    }
    return buf->capacity;
}

// 获取缓冲区占用大小
size_t buffer_size(const Buffer *buf) {
    if (buf == nullptr) {
        return 0;
    }
    return buf->size;
}

// 销毁缓冲区
BufferStatus buffer_destroy(Buffer *buf) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }
    free(buf->data);
    buf->data = nullptr;
    buf->capacity = 0;
    buf->size = 0;
    return BUF_OK;
}

// 自动扩容缓冲区
BufferStatus buffer_extend(Buffer *buf, const size_t needed_capacity) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (needed_capacity > BUFFER_MAX_CAPACITY) {
        return BUF_ERR_INVALID_SIZE;
    }

    if (buf->capacity >= needed_capacity) {
        return BUF_OK;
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
        return BUF_ERR_OUT_OF_MEMORY;
    }

    buf->capacity = new_capacity;
    buf->data = pb;
    return BUF_OK;
}

// 追加写入缓冲区
BufferStatus buffer_append(Buffer *buf, const unsigned char *data, const size_t len) {

    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (len == 0) {
        return BUF_OK;
    }

    if (data == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return BUF_ERR_INVALID_SIZE;
    }
    const size_t needed = buf->size + len;

    const BufferStatus extend_status = buffer_extend(buf, needed);
    if (extend_status != BUF_OK) {
        return extend_status;
    }

    memcpy(buf->data + buf->size, data, len);
    buf->size += len;

    return BUF_OK;
}

// 插入写入函数
BufferStatus buffer_insert(Buffer *buf, const size_t index, const unsigned char *data, const size_t len) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (len == 0) {
        return BUF_OK;
    }

    if (data == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (index > buf->size) {
        return BUF_ERR_INVALID_SIZE;
    }

    if (index == buf->size) {
        return buffer_append(buf, data, len);
    }

    if (len > BUFFER_MAX_CAPACITY || buf->size > BUFFER_MAX_CAPACITY - len) {
        return BUF_ERR_INVALID_SIZE;
    }

    const size_t needed = buf->size + len;

    const BufferStatus extend_status = buffer_extend(buf, needed);
    if (extend_status != BUF_OK) {
        return extend_status;
    }

    memmove(buf->data + index + len, buf->data + index, buf->size - index);
    memcpy(buf->data + index, data, len);
    buf->size += len;
    return BUF_OK;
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
BufferStatus buffer_shrink(Buffer *buf) {
    if (buf == nullptr) {
        return BUF_ERR_NULL_POINTER;
    }

    if (buf->size == buf->capacity) {
        return BUF_OK;
    }

    if (buf->size == 0) {
        free(buf->data);
        buf->data = nullptr;
        buf->capacity = 0;
        return BUF_OK;
    }

    unsigned char *temp_buf = realloc(buf->data, buf->size);
    if (temp_buf == nullptr) {
        return BUF_ERR_OUT_OF_MEMORY;
    }
    buf->data = temp_buf;
    buf->capacity = buf->size;
    return BUF_OK;
}