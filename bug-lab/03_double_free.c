#include <stdlib.h>
#include "ring_buffer.h"

static void buggy_destroy(RingBuffer *ring)
{
    free(ring->data);
    free(ring->data);
}

int main(void)
{
    RingBuffer ring = {0};
    if (ring_buffer_create(&ring, 8) != RING_OK) {
        return 1;
    }

    buggy_destroy(&ring);
    return 0;
}
