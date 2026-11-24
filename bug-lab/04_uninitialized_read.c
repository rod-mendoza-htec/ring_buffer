#include <stdint.h>
#include <stdio.h>
#include "ring_buffer.h"

static uint8_t buggy_pop_byte(const RingBuffer *ring)
{
    return ring->data[ring->head];
}

int main(void)
{
    RingBuffer ring = {0};
    if (ring_buffer_create(&ring, 8) != RING_OK) {
        return 1;
    }

    uint8_t value = buggy_pop_byte(&ring);
    printf("Read byte: %u\n", (unsigned)value);
    ring_buffer_destroy(&ring);
    return 0;
}
