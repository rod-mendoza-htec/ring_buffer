#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stddef.h>
#include <stdint.h>
#include "int_ring.h"

typedef struct {
    uint8_t* data;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t used;
} RingBuffer;

RingResult ring_buffer_create(RingBuffer* ring, size_t capacity);
void ring_buffer_destroy(RingBuffer* ring);
RingResult ring_buffer_validate(const RingBuffer* ring);
RingResult ring_buffer_push_byte(RingBuffer* ring, uint8_t value);
RingResult ring_buffer_pop_byte(RingBuffer* ring, uint8_t* value);
RingResult ring_buffer_peek_byte(const RingBuffer* ring, uint8_t* value);

size_t ring_buffer_size(const RingBuffer* ring);
size_t ring_buffer_capacity(const RingBuffer* ring);
size_t ring_buffer_free_space(const RingBuffer* ring);

RingResult ring_buffer_write(
    RingBuffer* ring,
    const void* source,
    size_t count
);
RingResult ring_buffer_read(
    RingBuffer* ring,
    void* destination,
    size_t requested,
    size_t* bytes_read
);
RingResult ring_buffer_peek(
    const RingBuffer* ring,
    void* destination,
    size_t requested,
    size_t* bytes_read
);

RingResult ring_buffer_discard(RingBuffer* ring, size_t count);
void ring_buffer_clear(RingBuffer* ring);
#endif