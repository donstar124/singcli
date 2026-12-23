#ifndef SINGCLI_MEM_H
#define SINGCLI_MEM_H

#ifndef BUFFER_MAX_CAPACITY
#define BUFFER_MAX_CAPACITY (1024 * 1024)
#endif //BUFFER_MAX_CAPACITY

#include <stdlib.h>

typedef struct {
    unsigned char *data;
    size_t capacity;
    size_t size;
} Buffer;

Buffer buffer_new(size_t init_capacity);

size_t buffer_capacity(const Buffer *buf);

size_t buffer_size(const Buffer *buf);

int buffer_destroy(Buffer *buf);

int buffer_extend(Buffer *buf, size_t needed_capacity);

int buffer_append(Buffer *buf, const unsigned char *data, size_t len);

int buffer_insert(Buffer *buf, size_t index, const unsigned char *data, size_t len);

char *buffer_get(const Buffer *buf, size_t index, size_t len);

int buffer_shrink(Buffer *buf);

#endif //SINGCLI_MEM_H