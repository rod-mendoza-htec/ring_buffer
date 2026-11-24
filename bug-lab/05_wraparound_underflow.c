#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ring_buffer.h"

static void buggy_read(const RingBuffer *ring, uint8_t *destination,
                       size_t requested)
{
    size_t first_chunk = ring->capacity - ring->head;
    if (first_chunk > requested) {
        first_chunk = requested;
    }

    memcpy(destination, ring->data + ring->head, first_chunk);
    size_t second_chunk = ring->capacity - (ring->head + requested);
    memcpy(destination + first_chunk, ring->data, second_chunk);
}

int main(void)
{
    RingBuffer ring = {0};
    if (ring_buffer_create(&ring, 8) != RING_OK) {
        return 1;
    }

    for (uint8_t value = 0; value < 8; value++) {
        if (ring_buffer_push_byte(&ring, value) != RING_OK) {
            ring_buffer_destroy(&ring);
            return 1;
        }
    }

    uint8_t discarded;
    for (size_t i = 0; i < 7; i++) {
        if (ring_buffer_pop_byte(&ring, &discarded) != RING_OK) {
            ring_buffer_destroy(&ring);
            return 1;
        }
    }

    if (ring_buffer_push_byte(&ring, 0xAA) != RING_OK) {
        ring_buffer_destroy(&ring);
        return 1;
    }

    uint8_t output[2];
    buggy_read(&ring, output, sizeof output);
    ring_buffer_destroy(&ring);
    return 0;
}
