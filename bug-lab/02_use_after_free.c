#include <stdint.h>
#include "ring_buffer.h"

int main(void)
{
    RingBuffer ring = {0};
    if (ring_buffer_create(&ring, 8) != RING_OK) {
        return 1;
    }

    uint8_t *saved_backing = ring.data;
    saved_backing[0] = 0x5A;

    ring_buffer_destroy(&ring);

    volatile uint8_t stale_value = saved_backing[0];
    (void)stale_value;
    return 0;
}